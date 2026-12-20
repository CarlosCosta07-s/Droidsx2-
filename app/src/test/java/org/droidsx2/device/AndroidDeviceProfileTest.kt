package org.droidsx2.device

import org.junit.Assert.assertTrue
import org.junit.Test

class AndroidDeviceProfileTest {
    @Test
    fun summaryIncludesAvailableHardwareFacts() {
        val profile = AndroidDeviceProfile(
            socOrHardware = "SM8550",
            processorCount = 8,
            totalMemoryBytes = 8_000_000_000L,
            lowRamDevice = false,
            apiLevel = 35
        )

        val summary = profile.summary()

        assertTrue(summary.contains("SM8550"))
        assertTrue(summary.contains("8 núcleos"))
        assertTrue(summary.contains("8.0 GB RAM"))
        assertTrue(summary.contains("RAM padrão"))
        assertTrue(summary.contains("Android API 35"))
    }

    @Test
    fun summaryMarksUnavailableValuesInsteadOfGuessing() {
        val profile = AndroidDeviceProfile(
            socOrHardware = "",
            processorCount = 0,
            totalMemoryBytes = null,
            lowRamDevice = null,
            apiLevel = 0
        )

        val summary = profile.summary()

        assertTrue(summary.contains("desconhecido"))
        assertTrue(summary.contains("1 núcleos"))
        assertTrue(summary.contains("RAM indisponível"))
        assertTrue(summary.contains("classe de RAM desconhecida"))
    }

    @Test
    fun summaryClampsUnexpectedProcessorCounts() {
        val profile = AndroidDeviceProfile(
            socOrHardware = "test-soc",
            processorCount = 128,
            totalMemoryBytes = 4_000_000_000L,
            lowRamDevice = true,
            apiLevel = 34
        )

        assertTrue(profile.summary().contains("64 núcleos"))
        assertTrue(profile.summary().contains("Android sinaliza pouca RAM"))
    }
}
