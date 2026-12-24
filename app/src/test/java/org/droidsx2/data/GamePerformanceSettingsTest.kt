package org.droidsx2.data

import org.junit.Assert.assertEquals
import org.junit.Test

class GamePerformanceSettingsTest {
    @Test
    fun mapsThreadChoicesToTheNativeIniContract() {
        val entries = GamePerformanceSettings(
            iopThreadChoice = GamePerformanceSettings.THREAD_ON,
            vu1ThreadChoice = GamePerformanceSettings.THREAD_OFF,
            vuAot = false
        ).toIniEntries()

        assertEquals(
            listOf(
                GamePerformanceIniEntry("EmuCore/Speedhacks", "IOPThreadChoice", "1"),
                GamePerformanceIniEntry("EmuCore/Speedhacks", "VU1ThreadChoice", "2"),
                GamePerformanceIniEntry("EmuCore/CPU/Recompiler", "EnableVUAot", "false")
            ),
            entries
        )
    }

    @Test
    fun invalidThreadChoicesFallBackToAutomatic() {
        val settings = GamePerformanceSettings(
            iopThreadChoice = -4,
            vu1ThreadChoice = 19,
            vuAot = true
        ).normalized()

        assertEquals(GamePerformanceSettings.THREAD_AUTO, settings.iopThreadChoice)
        assertEquals(GamePerformanceSettings.THREAD_AUTO, settings.vu1ThreadChoice)
    }

    @Test
    fun automaticAndAotDefaultsMatchThePinnedCore() {
        val entries = GamePerformanceSettings().toIniEntries()

        assertEquals("0", entries[0].value)
        assertEquals("0", entries[1].value)
        assertEquals("true", entries[2].value)
    }
}
