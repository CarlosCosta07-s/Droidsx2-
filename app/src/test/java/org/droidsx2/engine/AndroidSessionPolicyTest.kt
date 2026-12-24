package org.droidsx2.engine

import org.droidsx2.engine.AndroidSessionPolicy.FocusAction
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class AndroidSessionPolicyTest {
    private fun focus(
        lostTransiently: Boolean = false,
        gained: Boolean = false,
        pausedByFocus: Boolean = false,
        windowFocused: Boolean = true
    ) = AndroidSessionPolicy.onAudioFocusChange(
        lostTransiently, gained, pausedByFocus, windowFocused
    )

    @Test
    fun transientLossPauses() {
        assertEquals(FocusAction.PAUSE, focus(lostTransiently = true))
    }

    @Test
    fun permanentLossKeepsRunning() {
        assertEquals(FocusAction.NONE, focus())
    }

    @Test
    fun gainResumesOnlyAFocusPauseInForeground() {
        assertEquals(FocusAction.RESUME, focus(gained = true, pausedByFocus = true))
        assertEquals(FocusAction.NONE, focus(gained = true))
        assertEquals(
            FocusAction.NONE,
            focus(gained = true, pausedByFocus = true, windowFocused = false)
        )
    }

    @Test
    fun frameRateIsRequestedOncePerValidValue() {
        assertNull(AndroidSessionPolicy.frameRateToRequest(0f, 0f))
        assertNull(AndroidSessionPolicy.frameRateToRequest(Float.NaN, 0f))
        assertEquals(59.94f, AndroidSessionPolicy.frameRateToRequest(59.94f, 0f)!!, 0f)
        assertNull(AndroidSessionPolicy.frameRateToRequest(59.94f, 59.94f))
        assertEquals(50f, AndroidSessionPolicy.frameRateToRequest(50f, 59.94f)!!, 0f)
        assertNull(AndroidSessionPolicy.frameRateToRequest(59.95f, 59.94f))
        assertEquals(60f, AndroidSessionPolicy.frameRateToRequest(60f, 59.94f)!!, 0f)
        assertNull(AndroidSessionPolicy.frameRateToRequest(-1f, 0f))
        assertNull(AndroidSessionPolicy.frameRateToRequest(Float.POSITIVE_INFINITY, 0f))
        assertEquals(50f, AndroidSessionPolicy.frameRateToRequest(50f, Float.NaN)!!, 0f)
    }
}
