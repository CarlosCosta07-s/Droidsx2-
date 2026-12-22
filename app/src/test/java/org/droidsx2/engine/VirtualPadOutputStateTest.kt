package org.droidsx2.engine

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class VirtualPadOutputStateTest {
    @Test
    fun neutralAndUnchangedPressuresDoNotNeedNativeDispatch() {
        val state = VirtualPadOutputState()

        assertFalse(state.shouldDispatch(1, 0))
        assertTrue(state.shouldDispatch(1, 12_000))
        assertFalse(state.shouldDispatch(1, 12_000))
        assertTrue(state.shouldDispatch(1, 12_001))
    }

    @Test
    fun axisDirectionChangesReleaseTheOldSideAndPressTheNewSide() {
        val state = VirtualPadOutputState()

        // Positive X: the right-side virtual key is pressed.
        assertTrue(state.shouldDispatch(111, 16_000))
        assertFalse(state.shouldDispatch(113, 0))

        // Cross through center, release the old side, then press the new side.
        assertTrue(state.shouldDispatch(111, 0))
        assertTrue(state.shouldDispatch(113, 16_000))
        assertFalse(state.shouldDispatch(113, 16_000))
    }

    @Test
    fun releaseReturnsOnlyPressedKeysAndClearsTheCache() {
        val state = VirtualPadOutputState()
        state.shouldDispatch(1, 32_767)
        state.shouldDispatch(2, 0)
        state.shouldDispatch(3, 12_000)

        assertEquals(setOf(1, 3), state.releasePressedKeys().toSet())
        assertTrue(state.releasePressedKeys().isEmpty())
        assertFalse(state.shouldDispatch(1, 0))
        assertTrue(state.shouldDispatch(1, 32_767))
    }

    @Test
    fun pressureIsClampedBeforeComparison() {
        val state = VirtualPadOutputState()

        assertTrue(state.shouldDispatch(4, 40_000))
        assertFalse(state.shouldDispatch(4, 32_767))
        assertTrue(state.shouldDispatch(4, -10))
        assertFalse(state.shouldDispatch(4, 0))
    }
}
