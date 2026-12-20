package org.droidsx2.engine

/** Maps the two PS2 motor levels onto the single Android vibrator amplitude. */
internal object AndroidRumbleLevels {
    fun amplitude(largeMotor: Int, smallMotor: Int): Int =
        maxOf(largeMotor.coerceIn(0, 255), smallMotor.coerceIn(0, 255))
}
