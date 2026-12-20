package org.droidsx2.engine

import org.junit.Assert.assertEquals
import org.junit.Test

class AndroidRumbleLevelsTest {
    @Test
    fun usesTheStrongerMotorAsTheSingleActuatorLevel() {
        assertEquals(0, AndroidRumbleLevels.amplitude(0, 0))
        assertEquals(180, AndroidRumbleLevels.amplitude(180, 72))
        assertEquals(220, AndroidRumbleLevels.amplitude(40, 220))
    }

    @Test
    fun clampsNativeMotorValuesToTheSupportedByteRange() {
        assertEquals(0, AndroidRumbleLevels.amplitude(-10, -1))
        assertEquals(255, AndroidRumbleLevels.amplitude(999, 12))
        assertEquals(255, AndroidRumbleLevels.amplitude(20, 500))
    }
}
