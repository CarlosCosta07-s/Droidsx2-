package org.droidsx2.engine

import android.content.Context
import android.hardware.display.DisplayManager
import android.os.Handler
import android.os.Looper
import android.view.InputDevice
import android.view.KeyEvent
import android.view.MotionEvent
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
    private val mainHandler = Handler(Looper.getMainLooper())
    private var displayListenerRegistered = false

    // NativeApp maps these stable Android key codes to DualShock 2 inputs.
    private val digitalInputs = mutableSetOf<Int>()
    private val analogPressures = mutableMapOf<Int, Int>()
    private val reportedInputs = mutableMapOf<Int, Int>()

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
        reportDisplayRefreshRate()
        requestFocus()
    }

    override fun onDetachedFromWindow() {
        releaseAllControllerInputs()
        AndroidRumbleFeedback.clearControllerInput()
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
            KeyEvent.ACTION_DOWN -> setDigitalInput(nativeKey, true)
            KeyEvent.ACTION_UP -> setDigitalInput(nativeKey, false)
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
        updateAxisPair(PAD_L_LEFT, PAD_L_RIGHT, leftStick.x)
        updateAxisPair(PAD_L_UP, PAD_L_DOWN, leftStick.y)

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
        updateAxisPair(PAD_R_LEFT, PAD_R_RIGHT, rightStick.x)
        updateAxisPair(PAD_R_UP, PAD_R_DOWN, rightStick.y)

        updateTrigger(event, MotionEvent.AXIS_LTRIGGER, KeyEvent.KEYCODE_BUTTON_L2)
        updateTrigger(event, MotionEvent.AXIS_RTRIGGER, KeyEvent.KEYCODE_BUTTON_R2)
        return true
    }

    private fun updateAxisPair(negativeKey: Int, positiveKey: Int, normalizedValue: Float) {
        val value = normalizedValue.takeIf { it.isFinite() }?.coerceIn(-1f, 1f) ?: 0f
        if (value < 0f) {
            setAnalogInput(negativeKey, AndroidGamepadInputMapper.toPressure(-value))
            setAnalogInput(positiveKey, 0)
        } else {
            setAnalogInput(negativeKey, 0)
            setAnalogInput(positiveKey, AndroidGamepadInputMapper.toPressure(value))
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
        setAnalogInput(nativeKey, pressure)
    }

    private fun setDigitalInput(nativeKey: Int, pressed: Boolean) {
        if (pressed) digitalInputs.add(nativeKey) else digitalInputs.remove(nativeKey)
        publishInput(nativeKey)
    }

    private fun setAnalogInput(nativeKey: Int, pressure: Int) {
        if (pressure > 0) {
            analogPressures[nativeKey] = pressure.coerceIn(1, MAX_PRESSURE)
        } else {
            analogPressures.remove(nativeKey)
        }
        publishInput(nativeKey)
    }

    /** Combines digital and analog sources so a trigger cannot be released by only one source. */
    private fun publishInput(nativeKey: Int) {
        val pressure = if (nativeKey in digitalInputs) {
            MAX_PRESSURE
        } else {
            analogPressures[nativeKey] ?: 0
        }
        val previouslyReported = reportedInputs[nativeKey]
        if (pressure == 0) {
            if (previouslyReported != null) {
                NativeApp.setPadButton(nativeKey, 0, false)
                reportedInputs.remove(nativeKey)
            }
        } else if (previouslyReported != pressure) {
            NativeApp.setPadButton(nativeKey, pressure, true)
            reportedInputs[nativeKey] = pressure
        }
    }

    private fun releaseAllControllerInputs() {
        reportedInputs.keys.toList().forEach { key ->
            NativeApp.setPadButton(key, 0, false)
        }
        reportedInputs.clear()
        digitalInputs.clear()
        analogPressures.clear()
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
        const val MAX_PRESSURE = 32767
        const val TRIGGER_DEADZONE = 1024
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
            reportDisplayRefreshRate()
            NativeApp.onNativeSurfaceChanged(holder.surface, width, height)
            NativeSession.onNativeSurfaceReady()
        }
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        releaseAllControllerInputs()
        AndroidRumbleFeedback.clearControllerInput()
        NativeApp.setDisplayRefreshRate(0f)
        NativeApp.onNativeSurfaceDestroyed()
        NativeSession.onNativeSurfaceUnavailable()
    }
}
