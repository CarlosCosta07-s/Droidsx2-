package org.droidsx2.engine

/**
 * Tracks the last pressure sent for each virtual PS2 pad key.
 *
 * Analog touch events can arrive much faster than the emulation frame rate.
 * Avoid crossing JNI again when the quantized pressure has not changed.
 */
internal class VirtualPadOutputState {
    private val pressureByKey = HashMap<Int, Int>()

    fun shouldDispatch(key: Int, pressure: Int): Boolean {
        val safePressure = pressure.coerceIn(0, MAX_PRESSURE)
        val previousPressure = pressureByKey[key] ?: 0
        if (previousPressure == safePressure) return false

        pressureByKey[key] = safePressure
        return true
    }

    /**
     * Returns keys that are still pressed, then resets the cache.
     * Neutral keys need no native release because their state is already zero.
     */
    fun releasePressedKeys(): List<Int> {
        val pressedKeys = pressureByKey
            .filterValues { it > 0 }
            .keys
            .toList()
        pressureByKey.clear()
        return pressedKeys
    }

    private companion object {
        const val MAX_PRESSURE = 32767
    }
}
