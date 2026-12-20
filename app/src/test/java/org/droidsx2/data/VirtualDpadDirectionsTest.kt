package org.droidsx2.data

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class VirtualDpadDirectionsTest {
    @Test
    fun mapsCardinalTouchPositions() {
        assertEquals(setOf(VirtualDpadDirection.UP), VirtualDpadDirections.directionsAt(0f, -1f))
        assertEquals(setOf(VirtualDpadDirection.DOWN), VirtualDpadDirections.directionsAt(0f, 1f))
        assertEquals(setOf(VirtualDpadDirection.LEFT), VirtualDpadDirections.directionsAt(-1f, 0f))
        assertEquals(setOf(VirtualDpadDirection.RIGHT), VirtualDpadDirections.directionsAt(1f, 0f))
    }

    @Test
    fun supportsDiagonalDirections() {
        assertEquals(
            setOf(VirtualDpadDirection.UP, VirtualDpadDirection.RIGHT),
            VirtualDpadDirections.directionsAt(0.8f, -0.8f)
        )
    }

    @Test
    fun ignoresTouchesInsideDeadZoneAndInvalidCoordinates() {
        assertTrue(VirtualDpadDirections.directionsAt(0.05f, -0.05f).isEmpty())
        assertTrue(VirtualDpadDirections.directionsAt(Float.NaN, 0f).isEmpty())
    }
}
