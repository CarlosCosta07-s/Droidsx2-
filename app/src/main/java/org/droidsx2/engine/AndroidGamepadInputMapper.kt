package org.droidsx2.engine

import kotlin.math.abs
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
