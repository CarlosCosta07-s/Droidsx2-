package org.droidsx2.engine

import org.junit.Assert.assertEquals
import org.junit.Test

class AndroidGamepadInputMapperTest {
    @Test
    fun stickDeadzoneRejectsSmallDriftAndScalesRemainingRange() {
        assertEquals(0f, AndroidGamepadInputMapper.normalizeStickAxis(0.1f), 0.0001f)
        assertEquals(0f, AndroidGamepadInputMapper.normalizeStickAxis(-0.18f), 0.0001f)
        assertEquals(0.5f, AndroidGamepadInputMapper.normalizeStickAxis(0.59f), 0.001f)
        assertEquals(-1f, AndroidGamepadInputMapper.normalizeStickAxis(-1f), 0.0001f)
    }

    @Test
    fun nonFiniteStickValuesAreNeutral() {
        assertEquals(0f, AndroidGamepadInputMapper.normalizeStickAxis(Float.NaN), 0.0001f)
        assertEquals(0f, AndroidGamepadInputMapper.normalizeStickAxis(Float.POSITIVE_INFINITY), 0.0001f)
    }

    @Test
    fun triggerRangesNormalizeFromDeviceMinimumToMaximum() {
        assertEquals(0f, AndroidGamepadInputMapper.normalizeTrigger(-1f, -1f, 1f), 0.0001f)
        assertEquals(0.5f, AndroidGamepadInputMapper.normalizeTrigger(0f, -1f, 1f), 0.0001f)
        assertEquals(1f, AndroidGamepadInputMapper.normalizeTrigger(1f, -1f, 1f), 0.0001f)
        assertEquals(0.25f, AndroidGamepadInputMapper.normalizeTrigger(0.25f, 0f, 1f), 0.0001f)
    }

    @Test
    fun invalidTriggerRangeAndValuesBecomeNeutral() {
        assertEquals(0f, AndroidGamepadInputMapper.normalizeTrigger(0.5f, 1f, 1f), 0.0001f)
        assertEquals(0f, AndroidGamepadInputMapper.normalizeTrigger(Float.NaN, 0f, 1f), 0.0001f)
    }

    @Test
    fun pressureUsesUnsignedDualshockMagnitude() {
        assertEquals(0, AndroidGamepadInputMapper.toPressure(-0.5f))
        assertEquals(16384, AndroidGamepadInputMapper.toPressure(0.5f))
        assertEquals(32767, AndroidGamepadInputMapper.toPressure(1f))
    }
}
