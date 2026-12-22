package org.droidsx2.data

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class VirtualControlsDefaultsTest {
    @Test
    fun classicLayoutDefinesEveryPs2ControlGroup() {
        val settings = VirtualControlsDefaults.create(VirtualControlsProfile.CLASSIC)

        assertEquals(VirtualControlGroup.entries.size, settings.placements.size)
        VirtualControlGroup.entries.forEach { group ->
            val placement = settings.placements.getValue(group)
            assertTrue(placement.x in 0.04f..0.96f)
            assertTrue(placement.y in 0.08f..0.94f)
            assertTrue(placement.scale in 0.65f..1.35f)
            assertTrue(placement.opacity in 0.20f..1f)
            assertTrue(placement.visible)
        }
    }

    @Test
    fun classicLayoutKeepsBothSticksAndDpadOnTheirIntendedSides() {
        val settings = VirtualControlsDefaults.create(VirtualControlsProfile.CLASSIC)
        val dpad = settings.placements.getValue(VirtualControlGroup.DPAD)
        val leftStick = settings.placements.getValue(VirtualControlGroup.LEFT_STICK)
        val rightStick = settings.placements.getValue(VirtualControlGroup.RIGHT_STICK)
        val faceButtons = settings.placements.getValue(VirtualControlGroup.FACE_BUTTONS)

        assertEquals(0.16f, dpad.x, 0.0001f)
        assertEquals(0.16f, leftStick.x, 0.0001f)
        assertTrue(dpad.y < leftStick.y)
        assertTrue(rightStick.x < faceButtons.x)
        assertTrue(faceButtons.x > 0.85f)
    }

    @Test
    fun compactProfileUsesSmallerAndMoreTransparentControls() {
        val classic = VirtualControlsDefaults.create(VirtualControlsProfile.CLASSIC)
        val compact = VirtualControlsDefaults.create(VirtualControlsProfile.COMPACT)

        assertEquals(VirtualControlsProfile.COMPACT, compact.profile)
        assertTrue(
            compact.placements.getValue(VirtualControlGroup.DPAD).scale <
                classic.placements.getValue(VirtualControlGroup.DPAD).scale
        )
        assertTrue(
            compact.placements.getValue(VirtualControlGroup.DPAD).opacity <
                classic.placements.getValue(VirtualControlGroup.DPAD).opacity
        )
    }

    @Test
    fun changingOnePlacementSwitchesProfileToCustom() {
        val original = VirtualControlsDefaults.create()
        val updated = VirtualControlsDefaults.updatePlacement(
            original,
            VirtualControlGroup.FACE_BUTTONS,
            original.placements.getValue(VirtualControlGroup.FACE_BUTTONS).copy(x = 0.72f)
        )

        assertEquals(VirtualControlsProfile.CUSTOM, updated.profile)
        assertEquals(0.72f, updated.placements.getValue(VirtualControlGroup.FACE_BUTTONS).x, 0.0001f)
    }

    @Test
    fun dpadGlideDefaultsToEnabledAndIsPreservedAcrossProfiles() {
        assertEquals(true, VirtualControlsDefaults.create().dpadGlideEnabled)
        val original = VirtualControlsDefaults.create().copy(dpadGlideEnabled = false)
        val compact = VirtualControlsDefaults.withProfile(original, VirtualControlsProfile.COMPACT)

        assertEquals(false, compact.dpadGlideEnabled)
    }

    @Test
    fun analogSettingsAreClampedAndPreservedAcrossProfiles() {
        val tuned = VirtualControlsDefaults.create().copy(
            leftStick = AnalogStickSettings(
                deadzone = 0.9f,
                sensitivity = 4f,
                centerX = -1f,
                centerY = Float.NaN
            )
        )
        val compact = VirtualControlsDefaults.withProfile(tuned, VirtualControlsProfile.COMPACT)
        val left = compact.leftStick

        assertEquals(0.45f, left.deadzone, 0.0001f)
        assertEquals(2f, left.sensitivity, 0.0001f)
        assertEquals(-0.20f, left.centerX, 0.0001f)
        assertEquals(0f, left.centerY, 0.0001f)
    }

    @Test
    fun autoHideDelayCanBeDisabledAndIsClampedToSupportedRange() {
        assertEquals(0, VirtualControlsDefaults.sanitizeAutoHideDelaySeconds(0))
        assertEquals(0, VirtualControlsDefaults.sanitizeAutoHideDelaySeconds(-5))
        assertEquals(3, VirtualControlsDefaults.sanitizeAutoHideDelaySeconds(1))
        assertEquals(12, VirtualControlsDefaults.sanitizeAutoHideDelaySeconds(12))
        assertEquals(30, VirtualControlsDefaults.sanitizeAutoHideDelaySeconds(90))
    }

    @Test
    fun autoHideDelayIsPreservedWhenChangingLayoutProfile() {
        val tuned = VirtualControlsDefaults.create().copy(autoHideDelaySeconds = 14)
        val compact = VirtualControlsDefaults.withProfile(tuned, VirtualControlsProfile.COMPACT)

        assertEquals(14, compact.autoHideDelaySeconds)
    }

    @Test
    fun rumbleFeedbackIsOptInAndPreservedAcrossProfiles() {
        val defaults = VirtualControlsDefaults.create()
        assertFalse(defaults.rumbleEnabled)

        val enabled = defaults.copy(rumbleEnabled = true)
        val compact = VirtualControlsDefaults.withProfile(enabled, VirtualControlsProfile.COMPACT)
        assertEquals(true, compact.rumbleEnabled)
    }

    @Test
    fun invalidPlacementValuesAreClampedToSafeLayoutBounds() {
        val sanitized = VirtualControlsDefaults.sanitize(
            VirtualControlPlacement(
                x = Float.NaN,
                y = 2f,
                scale = 9f,
                opacity = -2f
            )
        )

        assertEquals(0.5f, sanitized.x, 0.0001f)
        assertEquals(0.94f, sanitized.y, 0.0001f)
        assertEquals(1.35f, sanitized.scale, 0.0001f)
        assertEquals(0.20f, sanitized.opacity, 0.0001f)
    }
}
