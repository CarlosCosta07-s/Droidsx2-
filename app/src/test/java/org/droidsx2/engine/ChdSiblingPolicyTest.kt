package org.droidsx2.engine

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class ChdSiblingPolicyTest {
    @Test
    fun externalStorageAllowsOnlyDirectChildrenOfSelectedFolder() {
        assertTrue(
            ChdSiblingPolicy.isDirectChild(
                "com.android.externalstorage.documents",
                "primary:PS2/Games",
                "primary:PS2/Games/parent.chd"
            )
        )
        assertFalse(
            ChdSiblingPolicy.isDirectChild(
                "com.android.externalstorage.documents",
                "primary:PS2/Games",
                "primary:PS2/Other/parent.chd"
            )
        )
        assertFalse(
            ChdSiblingPolicy.isDirectChild(
                "com.android.externalstorage.documents",
                "primary:PS2/Games",
                "primary:PS2/Games/Nested/parent.chd"
            )
        )
    }

    @Test
    fun opaqueProviderIdsAreValidatedByTheDocumentQuery() {
        assertTrue(
            ChdSiblingPolicy.isDirectChild(
                "opaque.documents",
                "folder-root",
                "opaque-child-id"
            )
        )
    }

    @Test
    fun recognizesChdNamesWithoutCaseSensitivity() {
        assertTrue(ChdSiblingPolicy.isChdFileName("Parent.CHD"))
        assertFalse(ChdSiblingPolicy.isChdFileName("Parent.iso"))
        assertFalse(ChdSiblingPolicy.isChdFileName(null))
    }
}
