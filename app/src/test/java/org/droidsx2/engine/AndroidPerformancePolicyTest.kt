package org.droidsx2.engine

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class AndroidPerformancePolicyTest {
    @Test
    fun sustainedModeRequiresAnActiveSessionUserOptInAndDeviceSupport() {
        assertTrue(
            AndroidPerformancePolicy.shouldEnableSustainedMode(
                sessionRunning = true,
                userEnabled = true,
                deviceSupported = true
            )
        )
        assertFalse(
            AndroidPerformancePolicy.shouldEnableSustainedMode(
                sessionRunning = false,
                userEnabled = true,
                deviceSupported = true
            )
        )
        assertFalse(
            AndroidPerformancePolicy.shouldEnableSustainedMode(
                sessionRunning = true,
                userEnabled = false,
                deviceSupported = true
            )
        )
        assertFalse(
            AndroidPerformancePolicy.shouldEnableSustainedMode(
                sessionRunning = true,
                userEnabled = true,
                deviceSupported = false
            )
        )
    }
}
