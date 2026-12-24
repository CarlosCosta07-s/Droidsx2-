package org.droidsx2.engine

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class AndroidPerformancePolicyTest {
    private companion object {
        const val THERMAL_SEVERE = 3
    }

    @Test
    fun sustainedModeRequiresAnActiveForegroundSessionUserOptInAndDeviceSupport() {
        assertTrue(
            AndroidPerformancePolicy.shouldEnableSustainedMode(
                sessionRunning = true,
                activityResumed = true,
                userEnabled = true,
                deviceSupported = true,
                thermalStatus = 0,
                severeThermalStatus = THERMAL_SEVERE
            )
        )
        assertFalse(
            AndroidPerformancePolicy.shouldEnableSustainedMode(
                sessionRunning = false,
                activityResumed = true,
                userEnabled = true,
                deviceSupported = true,
                thermalStatus = 0,
                severeThermalStatus = THERMAL_SEVERE
            )
        )
        assertFalse(
            AndroidPerformancePolicy.shouldEnableSustainedMode(
                sessionRunning = true,
                activityResumed = false,
                userEnabled = true,
                deviceSupported = true,
                thermalStatus = 0,
                severeThermalStatus = THERMAL_SEVERE
            )
        )
        assertFalse(
            AndroidPerformancePolicy.shouldEnableSustainedMode(
                sessionRunning = true,
                activityResumed = true,
                userEnabled = false,
                deviceSupported = true,
                thermalStatus = 0,
                severeThermalStatus = THERMAL_SEVERE
            )
        )
        assertFalse(
            AndroidPerformancePolicy.shouldEnableSustainedMode(
                sessionRunning = true,
                activityResumed = true,
                userEnabled = true,
                deviceSupported = false,
                thermalStatus = 0,
                severeThermalStatus = THERMAL_SEVERE
            )
        )
    }

    @Test
    fun sustainedModeIsDisabledAtSevereThermalStatusAndAbove() {
        for (status in THERMAL_SEVERE..6) {
            assertFalse(
                AndroidPerformancePolicy.shouldEnableSustainedMode(
                    sessionRunning = true,
                    activityResumed = true,
                    userEnabled = true,
                    deviceSupported = true,
                    thermalStatus = status,
                    severeThermalStatus = THERMAL_SEVERE
                )
            )
        }
    }

    @Test
    fun sustainedModeIsDisabledWhenThermalStatusCannotBeRead() {
        assertFalse(
            AndroidPerformancePolicy.shouldEnableSustainedMode(
                sessionRunning = true,
                activityResumed = true,
                userEnabled = true,
                deviceSupported = true,
                thermalStatus = null,
                severeThermalStatus = THERMAL_SEVERE
            )
        )
    }
}
