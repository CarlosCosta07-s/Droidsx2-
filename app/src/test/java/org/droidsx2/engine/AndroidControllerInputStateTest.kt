package org.droidsx2.engine

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class AndroidControllerInputStateTest {
    @Test
    fun disconnectingOneDeviceDoesNotReleaseAnotherDevicesHeldButton() {
        val state = AndroidControllerInputState()

        assertEquals(AndroidControllerInputState.Change(96, 32767), state.setDigital(10, 96, true))
        assertNull(state.setDigital(11, 96, true))
        assertEquals(emptyList<AndroidControllerInputState.Change>(), state.removeDevice(10))
        assertEquals(
            listOf(AndroidControllerInputState.Change(96, 0)),
            state.removeDevice(11)
        )
    }

    @Test
    fun disconnectRestoresTheRemainingDevicesAnalogPressure() {
        val state = AndroidControllerInputState()

        assertEquals(AndroidControllerInputState.Change(110, 6000), state.setAnalog(10, 110, 6000))
        assertEquals(AndroidControllerInputState.Change(110, 12000), state.setAnalog(11, 110, 12000))
        assertEquals(
            listOf(AndroidControllerInputState.Change(110, 6000)),
            state.removeDevice(11)
        )
        assertEquals(
            listOf(AndroidControllerInputState.Change(110, 0)),
            state.removeDevice(10)
        )
    }

    @Test
    fun digitalPressOverridesAnalogPressureAndDisconnectRestoresAnalogInput() {
        val state = AndroidControllerInputState()

        assertEquals(AndroidControllerInputState.Change(104, 8000), state.setAnalog(10, 104, 8000))
        assertEquals(AndroidControllerInputState.Change(104, 32767), state.setDigital(11, 104, true))
        assertEquals(
            listOf(AndroidControllerInputState.Change(104, 8000)),
            state.removeDevice(11)
        )
    }

    @Test
    fun clearReleasesEveryReportedInput() {
        val state = AndroidControllerInputState()
        state.setDigital(10, 96, true)
        state.setAnalog(11, 110, 9000)

        assertEquals(
            setOf(
                AndroidControllerInputState.Change(96, 0),
                AndroidControllerInputState.Change(110, 0)
            ),
            state.clear().toSet()
        )
        assertEquals(emptyList<AndroidControllerInputState.Change>(), state.clear())
    }

    @Test
    fun repeatedUpdatesDoNotEmitDuplicateNativeChanges() {
        val state = AndroidControllerInputState()

        assertEquals(AndroidControllerInputState.Change(121, 14000), state.setAnalog(10, 121, 14000))
        assertNull(state.setAnalog(10, 121, 14000))
        assertEquals(AndroidControllerInputState.Change(121, 0), state.setAnalog(10, 121, 0))
        assertNull(state.setAnalog(10, 121, 0))
    }
}
