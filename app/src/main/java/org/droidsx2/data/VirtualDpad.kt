package org.droidsx2.data

import kotlin.math.hypot

enum class VirtualDpadDirection {
    UP,
    DOWN,
    LEFT,
    RIGHT
}

/**
 * Maps a normalized touch position to active PS2 D-pad directions.
 * Diagonal combinations are supported while a finger glides across the pad.
 */
object VirtualDpadDirections {
    fun directionsAt(
        x: Float,
        y: Float,
        deadZone: Float = 0.28f
    ): Set<VirtualDpadDirection> {
        if (!x.isFinite() || !y.isFinite() || !deadZone.isFinite()) return emptySet()

        val normalizedX = x.coerceIn(-1f, 1f)
        val normalizedY = y.coerceIn(-1f, 1f)
        val threshold = deadZone.coerceIn(0.05f, 0.9f)
        if (hypot(normalizedX, normalizedY) < threshold) return emptySet()

        return buildSet {
            if (normalizedX <= -threshold) add(VirtualDpadDirection.LEFT)
            else if (normalizedX >= threshold) add(VirtualDpadDirection.RIGHT)

            if (normalizedY <= -threshold) add(VirtualDpadDirection.UP)
            else if (normalizedY >= threshold) add(VirtualDpadDirection.DOWN)
        }
    }
}
