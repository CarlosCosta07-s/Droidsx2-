package org.droidsx2.engine

import org.droidsx2.data.AnalogStickSettings
import kotlin.math.abs
import kotlin.math.hypot
import kotlin.math.roundToInt

/** Small, deterministic transforms for Android physical gamepad axes. */
internal object AndroidGamepadInputMapper {
    const val STICK_DEADZONE = 0.18f

    fun normalizeStickAxis(value: Float, deadzone: Float = STICK_DEADZONE): Float {
        if (!value.isFinite()) return 0f
        val safeDeadzone = deadzone.takeIf { it.isFinite() }?.coerceIn(0f, 0.95f) ?: STICK_DEADZONE
        val clamped = value.coerceIn(-1f, 1f)
        val magnitude = abs(clamped)
        if (magnitude <= safeDeadzone) return 0f
        val scaled = (magnitude - safeDeadzone) / (1f - safeDeadzone)
        return if (clamped < 0f) -scaled else scaled
    }

    data class StickVector(val x: Float, val y: Float)

    fun normalizeStick(
        x: Float,
        y: Float,
        settings: AnalogStickSettings
    ): StickVector {
        if (!x.isFinite() || !y.isFinite()) return StickVector(0f, 0f)

        val deadzone = settings.deadzone.takeIf { it.isFinite() }?.coerceIn(0.05f, 0.45f)
            ?: STICK_DEADZONE
        val sensitivity = settings.sensitivity.takeIf { it.isFinite() }?.coerceIn(0.5f, 2f)
            ?: 1f
        val centerX = settings.centerX.takeIf { it.isFinite() }?.coerceIn(-0.20f, 0.20f) ?: 0f
        val centerY = settings.centerY.takeIf { it.isFinite() }?.coerceIn(-0.20f, 0.20f) ?: 0f

        val adjustedX = x.coerceIn(-1f, 1f) - centerX
        val adjustedY = y.coerceIn(-1f, 1f) - centerY
        val magnitude = hypot(adjustedX, adjustedY)
        if (magnitude <= deadzone || magnitude <= 0f) return StickVector(0f, 0f)

        val outputMagnitude = (
            (magnitude.coerceAtMost(1f) - deadzone) / (1f - deadzone) * sensitivity
        ).coerceIn(0f, 1f)
        val directionScale = outputMagnitude / magnitude
        return StickVector(
            x = (adjustedX * directionScale).coerceIn(-1f, 1f),
            y = (adjustedY * directionScale).coerceIn(-1f, 1f)
        )
    }

    /**
     * Touch sticks already have a virtual center defined by their hit area.
     * Keep physical center-offset calibration out of the touchscreen path.
     */
    fun normalizeVirtualStick(
        x: Float,
        y: Float,
        settings: AnalogStickSettings
    ): StickVector = normalizeStick(
        x,
        y,
        settings.copy(centerX = 0f, centerY = 0f)
    )

    fun normalizeTrigger(value: Float, minimum: Float, maximum: Float): Float {
        if (!value.isFinite() || !minimum.isFinite() || !maximum.isFinite() || maximum <= minimum) {
            return 0f
        }
        return ((value - minimum) / (maximum - minimum)).coerceIn(0f, 1f)
    }

    fun toPressure(value: Float): Int {
        if (!value.isFinite()) return 0
        return (value.coerceIn(0f, 1f) * MAX_PRESSURE).roundToInt()
    }

    private const val MAX_PRESSURE = 32767
}
