package org.droidsx2.engine

import org.droidsx2.data.AnalogStickSettings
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
    fun radialDeadzoneAndSensitivityAreAppliedToTheWholeStick() {
        val defaults = AnalogStickSettings()
        val insideDeadzone = AndroidGamepadInputMapper.normalizeStick(0.1f, 0.1f, defaults)
        assertEquals(0f, insideDeadzone.x, 0.0001f)
        assertEquals(0f, insideDeadzone.y, 0.0001f)

        val normal = AndroidGamepadInputMapper.normalizeStick(0.59f, 0f, defaults)
        assertEquals(0.5f, normal.x, 0.001f)

        val boosted = AndroidGamepadInputMapper.normalizeStick(
            0.59f,
            0f,
            defaults.copy(sensitivity = 1.5f)
        )
        assertEquals(0.75f, boosted.x, 0.001f)
    }

    @Test
    fun virtualStickIgnoresPhysicalCenterCalibration() {
        val inputX = 0.40f
        val inputY = -0.15f
        val defaultSettings = AnalogStickSettings()
        val physicallyCalibrated = defaultSettings.copy(centerX = 0.20f, centerY = -0.10f)

        val baseline = AndroidGamepadInputMapper.normalizeVirtualStick(
            inputX, inputY, defaultSettings
        )
        val calibrated = AndroidGamepadInputMapper.normalizeVirtualStick(
            inputX, inputY, physicallyCalibrated
        )

        assertEquals(baseline.x, calibrated.x, 0.0001f)
        assertEquals(baseline.y, calibrated.y, 0.0001f)
    }

    @Test
    fun centerCorrectionCanCalibrateDriftingStickAxes() {
        val calibrated = AndroidGamepadInputMapper.normalizeStick(
            0.10f,
            -0.08f,
            AnalogStickSettings(centerX = 0.10f, centerY = -0.08f)
        )
        assertEquals(0f, calibrated.x, 0.0001f)
        assertEquals(0f, calibrated.y, 0.0001f)
    }

    @Test
    fun diagonalInputIsCappedToTheCircularRange() {
        val vector = AndroidGamepadInputMapper.normalizeStick(1f, 1f, AnalogStickSettings())
        val magnitude = kotlin.math.hypot(vector.x, vector.y)
        assertEquals(1f, magnitude, 0.001f)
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
