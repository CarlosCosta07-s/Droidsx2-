package org.droidsx2.engine

import android.content.Context
import android.hardware.display.DisplayManager
import android.hardware.input.InputManager
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.util.Log
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import org.droidsx2.data.AnalogStickSettings
import kr.co.iefriends.pcsx2.NativeApp

/** Android-owned presentation surface passed directly to the GS renderer. */
class NativeEmulationSurface(
    context: Context,
    private val leftStickSettings: AnalogStickSettings = AnalogStickSettings(),
    private val rightStickSettings: AnalogStickSettings = AnalogStickSettings()
) : SurfaceView(context), SurfaceHolder.Callback {
    private val displayManager =
        context.getSystemService(Context.DISPLAY_SERVICE) as DisplayManager
    private val inputManager = context.getSystemService(InputManager::class.java)
    private val mainHandler = Handler(Looper.getMainLooper())
    private val logTag = "Droidsx2Surface"
    private var displayListenerRegistered = false
    private var inputDeviceListenerRegistered = false
    private val controllerInputState = AndroidControllerInputState()
    private val audioFocus = AndroidAudioFocus(context) { hasWindowFocus() }
    private var sessionActive = false
    private var requestedFrameRate = 0f

    // A cadência do jogo só existe depois que a VM sobe e muda entre NTSC e PAL.
    private val frameRateMonitor = object : Runnable {
        override fun run() {
            if (!sessionActive) return
            applyFrameRate()
            mainHandler.postDelayed(this, FRAME_RATE_POLL_MS)
        }
    }

    /** Liga ou desliga o que só faz sentido com um jogo rodando nesta superfície. */
    fun setSessionActive(active: Boolean) {
        if (sessionActive == active) return
        sessionActive = active
        keepScreenOn = active
        mainHandler.removeCallbacks(frameRateMonitor)
        if (active) {
            audioFocus.acquire()
            mainHandler.post(frameRateMonitor)
        } else {
            audioFocus.release()
            clearFrameRate()
        }
    }

    override fun onWindowFocusChanged(hasWindowFocus: Boolean) {
        super.onWindowFocusChanged(hasWindowFocus)
        if (hasWindowFocus && sessionActive) audioFocus.acquire()
    }

    private fun applyFrameRate() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R || !holder.surface.isValid) return
        val rate = AndroidSessionPolicy.frameRateToRequest(
            NativeApp.getNominalFrameRate(),
            requestedFrameRate
        ) ?: return
        runCatching {
            // This is game content, not a fixed-rate video stream. DEFAULT lets Android
            // select a compatible display mode without applying video-specific semantics.
            holder.surface.setFrameRate(rate, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT)
        }.onSuccess { requestedFrameRate = rate }
    }

    private fun clearFrameRate() {
        if (requestedFrameRate == 0f) return
        requestedFrameRate = 0f
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && holder.surface.isValid) {
            runCatching {
                holder.surface.setFrameRate(0f, Surface.FRAME_RATE_COMPATIBILITY_DEFAULT)
            }
        }
    }

    private val inputDeviceListener = object : InputManager.InputDeviceListener {
        override fun onInputDeviceAdded(deviceId: Int) = Unit

        override fun onInputDeviceRemoved(deviceId: Int) {
            publishInputChanges(controllerInputState.removeDevice(deviceId))
            AndroidRumbleFeedback.onControllerDisconnected(deviceId)
        }

        override fun onInputDeviceChanged(deviceId: Int) = Unit
    }

    private val displayListener = object : DisplayManager.DisplayListener {
        override fun onDisplayAdded(displayId: Int) = Unit

        override fun onDisplayRemoved(displayId: Int) = Unit

        override fun onDisplayChanged(displayId: Int) {
            if (display?.displayId == displayId) {
                reportDisplayRefreshRate()
            }
        }
    }

    init {
        holder.addCallback(this)
        isFocusable = true
        isFocusableInTouchMode = true
        keepScreenOn = true
    }

    override fun onAttachedToWindow() {
        super.onAttachedToWindow()
        if (!displayListenerRegistered) {
            displayManager.registerDisplayListener(displayListener, mainHandler)
            displayListenerRegistered = true
        }
        if (!inputDeviceListenerRegistered) {
            inputManager?.registerInputDeviceListener(inputDeviceListener, mainHandler)
            inputDeviceListenerRegistered = inputManager != null
        }
        reportDisplayRefreshRate()
        requestFocus()
        // Entrega o analógico sem esperar o próximo quadro da interface.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            requestUnbufferedDispatch(InputDevice.SOURCE_CLASS_JOYSTICK)
        }
    }

    override fun onDetachedFromWindow() {
        setSessionActive(false)
        releaseAllControllerInputs()
        AndroidRumbleFeedback.clearControllerInput()
        if (inputDeviceListenerRegistered) {
            inputManager?.unregisterInputDeviceListener(inputDeviceListener)
            inputDeviceListenerRegistered = false
        }
        if (displayListenerRegistered) {
            displayManager.unregisterDisplayListener(displayListener)
            displayListenerRegistered = false
        }
        NativeApp.setDisplayRefreshRate(0f)
        super.onDetachedFromWindow()
    }

    private fun reportDisplayRefreshRate() {
        val refreshRate = display?.refreshRate ?: 0f
        NativeApp.setDisplayRefreshRate(
            if (refreshRate.isFinite() && refreshRate > 1f) refreshRate else 0f
        )
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        val controllerSource =
            event.isFromSource(InputDevice.SOURCE_GAMEPAD) ||
                event.isFromSource(InputDevice.SOURCE_DPAD)
        if (!controllerSource) return super.dispatchKeyEvent(event)

        val nativeKey = nativeButtonCode(event.keyCode) ?: return super.dispatchKeyEvent(event)
        AndroidRumbleFeedback.noteControllerInput(event.deviceId)
        when (event.action) {
            KeyEvent.ACTION_DOWN -> setDigitalInput(event.deviceId, nativeKey, true)
            KeyEvent.ACTION_UP -> setDigitalInput(event.deviceId, nativeKey, false)
            else -> return super.dispatchKeyEvent(event)
        }
        return true
    }

    override fun dispatchGenericMotionEvent(event: MotionEvent): Boolean {
        val joystickSource =
            event.isFromSource(InputDevice.SOURCE_JOYSTICK) ||
                event.isFromSource(InputDevice.SOURCE_GAMEPAD)
        if (!joystickSource || event.action != MotionEvent.ACTION_MOVE) {
            return super.dispatchGenericMotionEvent(event)
        }
        AndroidRumbleFeedback.noteControllerInput(event.deviceId)

        // Standard Android mapping: X/Y are the left stick, Z/RZ are the right
        // stick. RX/RY are accepted as a fallback for controllers that expose them.
        val leftStick = AndroidGamepadInputMapper.normalizeStick(
            event.getAxisValue(MotionEvent.AXIS_X),
            event.getAxisValue(MotionEvent.AXIS_Y),
            leftStickSettings
        )
        updateAxisPair(event.deviceId, PAD_L_LEFT, PAD_L_RIGHT, leftStick.x)
        updateAxisPair(event.deviceId, PAD_L_UP, PAD_L_DOWN, leftStick.y)

        val rightX = strongerAxis(
            event.getAxisValue(MotionEvent.AXIS_Z),
            event.getAxisValue(MotionEvent.AXIS_RX)
        )
        val rightY = strongerAxis(
            event.getAxisValue(MotionEvent.AXIS_RZ),
            event.getAxisValue(MotionEvent.AXIS_RY)
        )
        val rightStick = AndroidGamepadInputMapper.normalizeStick(
            rightX,
            rightY,
            rightStickSettings
        )
        updateAxisPair(event.deviceId, PAD_R_LEFT, PAD_R_RIGHT, rightStick.x)
        updateAxisPair(event.deviceId, PAD_R_UP, PAD_R_DOWN, rightStick.y)

        updateTrigger(event, MotionEvent.AXIS_LTRIGGER, KeyEvent.KEYCODE_BUTTON_L2)
        updateTrigger(event, MotionEvent.AXIS_RTRIGGER, KeyEvent.KEYCODE_BUTTON_R2)
        return true
    }

    private fun updateAxisPair(
        deviceId: Int,
        negativeKey: Int,
        positiveKey: Int,
        normalizedValue: Float
    ) {
        val value = normalizedValue.takeIf { it.isFinite() }?.coerceIn(-1f, 1f) ?: 0f
        if (value < 0f) {
            setAnalogInput(deviceId, negativeKey, AndroidGamepadInputMapper.toPressure(-value))
            setAnalogInput(deviceId, positiveKey, 0)
        } else {
            setAnalogInput(deviceId, negativeKey, 0)
            setAnalogInput(deviceId, positiveKey, AndroidGamepadInputMapper.toPressure(value))
        }
    }

    private fun updateTrigger(event: MotionEvent, axis: Int, nativeKey: Int) {
        val rawValue = event.getAxisValue(axis)
        val range = event.device?.getMotionRange(axis, event.source)
        val normalized = if (range != null) {
            AndroidGamepadInputMapper.normalizeTrigger(rawValue, range.min, range.max)
        } else {
            rawValue.coerceIn(0f, 1f)
        }
        val pressure = AndroidGamepadInputMapper.toPressure(normalized)
            .takeIf { it >= TRIGGER_DEADZONE }
            ?: 0
        setAnalogInput(event.deviceId, nativeKey, pressure)
    }

    private fun setDigitalInput(deviceId: Int, nativeKey: Int, pressed: Boolean) {
        publishInputChange(controllerInputState.setDigital(deviceId, nativeKey, pressed))
    }

    private fun setAnalogInput(deviceId: Int, nativeKey: Int, pressure: Int) {
        publishInputChange(controllerInputState.setAnalog(deviceId, nativeKey, pressure))
    }

    private fun publishInputChanges(changes: List<AndroidControllerInputState.Change>) {
        changes.forEach(::publishInputChange)
    }

    private fun publishInputChange(change: AndroidControllerInputState.Change?) {
        if (change == null) return
        NativeApp.setPadButton(change.key, change.pressure, change.pressure > 0)
    }

    private fun releaseAllControllerInputs() {
        publishInputChanges(controllerInputState.clear())
    }

    private fun nativeButtonCode(androidKeyCode: Int): Int? = when (androidKeyCode) {
        KeyEvent.KEYCODE_DPAD_UP,
        KeyEvent.KEYCODE_DPAD_RIGHT,
        KeyEvent.KEYCODE_DPAD_DOWN,
        KeyEvent.KEYCODE_DPAD_LEFT,
        KeyEvent.KEYCODE_BUTTON_A,
        KeyEvent.KEYCODE_BUTTON_B,
        KeyEvent.KEYCODE_BUTTON_X,
        KeyEvent.KEYCODE_BUTTON_Y,
        KeyEvent.KEYCODE_BUTTON_L1,
        KeyEvent.KEYCODE_BUTTON_L2,
        KeyEvent.KEYCODE_BUTTON_R1,
        KeyEvent.KEYCODE_BUTTON_R2,
        KeyEvent.KEYCODE_BUTTON_SELECT,
        KeyEvent.KEYCODE_BUTTON_START,
        KeyEvent.KEYCODE_BUTTON_THUMBL,
        KeyEvent.KEYCODE_BUTTON_THUMBR -> androidKeyCode

        // BUTTON_MODE's Android key code collides with the native left-stick-up
        // alias (110), so route it to the dedicated DualShock 2 analog toggle (200).
        KeyEvent.KEYCODE_BUTTON_MODE -> PAD_ANALOG

        else -> null
    }

    private fun strongerAxis(primary: Float, fallback: Float): Float =
        if (kotlin.math.abs(primary) >= kotlin.math.abs(fallback)) primary else fallback

    private companion object {
        const val TRIGGER_DEADZONE = 1024
        const val FRAME_RATE_POLL_MS = 2000L
        const val PAD_L_UP = 110
        const val PAD_L_RIGHT = 111
        const val PAD_L_DOWN = 112
        const val PAD_L_LEFT = 113
        const val PAD_R_UP = 120
        const val PAD_R_RIGHT = 121
        const val PAD_R_DOWN = 122
        const val PAD_R_LEFT = 123
        const val PAD_ANALOG = 200
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        Log.i(logTag, "surfaceCreated")
        reportDisplayRefreshRate()
        requestFocus()
        NativeApp.onNativeSurfaceCreated()
        NativeSession.onNativeSurfaceUnavailable()
    }

    override fun surfaceChanged(
        holder: SurfaceHolder,
        format: Int,
        width: Int,
        height: Int
    ) {
        if (width > 0 && height > 0 && holder.surface.isValid) {
            Log.i(logTag, "surfaceChanged: ${width}x${height}; superfície válida.")
            reportDisplayRefreshRate()
            NativeApp.onNativeSurfaceChanged(holder.surface, width, height)
            NativeSession.onNativeSurfaceReady()
        }
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        Log.w(logTag, "surfaceDestroyed")
        releaseAllControllerInputs()
        AndroidRumbleFeedback.clearControllerInput()
        // Uma superfície nova não herda o pedido feito à anterior.
        requestedFrameRate = 0f
        NativeApp.setDisplayRefreshRate(0f)
        NativeApp.onNativeSurfaceDestroyed()
        NativeSession.onNativeSurfaceUnavailable()
    }
}
