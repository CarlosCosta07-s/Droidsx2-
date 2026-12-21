package org.droidsx2.engine

import android.content.Context
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.os.VibrationEffect
import android.os.Vibrator
import android.view.InputDevice

/**
 * Routes PS2 port-one rumble to the last active physical controller when Android
 * exposes a vibrator for it, otherwise to the handheld's vibrator.
 *
 * Native callbacks may arrive on the IOP thread. All Android vibrator calls are
 * marshalled to the main looper, and a zero motor level or session shutdown stops
 * the repeating effect.
 */
object AndroidRumbleFeedback {
    private const val PLAYER_ONE = 0
    private const val NO_DEVICE = -1
    private const val SYSTEM_VIBRATOR = -2
    private const val WAVEFORM_PERIOD_MS = 700L

    private val lock = Any()
    private val mainHandler = Handler(Looper.getMainLooper())

    private var appContext: Context? = null
    private var enabled = false
    private var activeInputDeviceId = NO_DEVICE
    private var requestedAmplitude = 0

    // These fields are read and written only by applyLatest() on the main looper.
    private var activeVibrator: Vibrator? = null
    private var activeSource = NO_DEVICE
    private var activeAmplitude = 0

    @JvmStatic
    fun setEnabled(context: Context, value: Boolean) {
        synchronized(lock) {
            appContext = context.applicationContext
            enabled = value
            if (!value) requestedAmplitude = 0
        }
        mainHandler.post(::applyLatest)
    }

    fun noteControllerInput(deviceId: Int) {
        if (deviceId < 0) return
        synchronized(lock) {
            activeInputDeviceId = deviceId
        }
    }

    @JvmStatic
    fun onPadRumble(context: Context, pad: Int, largeMotor: Int, smallMotor: Int) {
        // Droidsx2 currently forwards input to PS2 port 1 only.
        if (pad != PLAYER_ONE) return
        synchronized(lock) {
            appContext = context.applicationContext
            requestedAmplitude = if (enabled) {
                AndroidRumbleLevels.amplitude(largeMotor, smallMotor)
            } else {
                0
            }
        }
        mainHandler.post(::applyLatest)
    }

    @JvmStatic
    fun stop() {
        synchronized(lock) {
            requestedAmplitude = 0
        }
        mainHandler.post(::applyLatest)
    }

    fun clearControllerInput() {
        synchronized(lock) {
            activeInputDeviceId = NO_DEVICE
            requestedAmplitude = 0
        }
        mainHandler.post(::applyLatest)
    }

    fun onControllerDisconnected(deviceId: Int) {
        val shouldRefresh = synchronized(lock) {
            if (activeInputDeviceId == deviceId) {
                activeInputDeviceId = NO_DEVICE
                requestedAmplitude = 0
                true
            } else {
                false
            }
        }
        if (shouldRefresh) mainHandler.post(::applyLatest)
    }

    private data class PendingState(
        val context: Context?,
        val enabled: Boolean,
        val inputDeviceId: Int,
        val amplitude: Int
    )

    private fun applyLatest() {
        val state = synchronized(lock) {
            PendingState(appContext, enabled, activeInputDeviceId, requestedAmplitude)
        }
        if (!state.enabled || state.amplitude <= 0 || state.context == null) {
            cancelActiveVibration()
            return
        }

        val device = if (state.inputDeviceId != NO_DEVICE) {
            runCatching { InputDevice.getDevice(state.inputDeviceId) }.getOrNull()
        } else {
            null
        }
        val controllerVibrator = device?.let(::vibratorForDevice)
            ?.takeIf { runCatching { it.hasVibrator() }.getOrDefault(false) }
        val systemVibrator = runCatching {
            state.context.getSystemService(Vibrator::class.java)
        }.getOrNull()

        val candidates = buildList {
            if (controllerVibrator != null) add(state.inputDeviceId to controllerVibrator)
            if (systemVibrator != null) add(SYSTEM_VIBRATOR to systemVibrator)
        }

        for ((source, vibrator) in candidates) {
            if (!runCatching { vibrator.hasVibrator() }.getOrDefault(false)) continue
            if (
                activeSource == source &&
                activeAmplitude == state.amplitude &&
                activeVibrator === vibrator
            ) {
                return
            }

            val amplitude = if (runCatching { vibrator.hasAmplitudeControl() }.getOrDefault(false)) {
                state.amplitude
            } else {
                VibrationEffect.DEFAULT_AMPLITUDE
            }
            val effect = VibrationEffect.createWaveform(
                longArrayOf(0L, WAVEFORM_PERIOD_MS),
                intArrayOf(amplitude, amplitude),
                0
            )
            val started = runCatching {
                vibrator.vibrate(effect)
                true
            }.getOrDefault(false)
            if (started) {
                if (activeVibrator != null && activeVibrator !== vibrator) {
                    runCatching { activeVibrator?.cancel() }
                }
                activeVibrator = vibrator
                activeSource = source
                activeAmplitude = state.amplitude
                return
            }
        }

        cancelActiveVibration()
    }

    private fun vibratorForDevice(device: InputDevice): Vibrator? = runCatching {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            device.vibratorManager.defaultVibrator
        } else {
            @Suppress("DEPRECATION")
            device.vibrator
        }
    }.getOrNull()

    private fun cancelActiveVibration() {
        runCatching { activeVibrator?.cancel() }
        activeVibrator = null
        activeSource = NO_DEVICE
        activeAmplitude = 0
    }
}
