package org.droidsx2.engine

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class GameMediaAccessTest {
    @Test
    fun acceptsOnlyTheExactPersistedDocumentUri() {
        val selected = "content://provider/document/ps2.iso"
        val persisted = setOf(selected)

        assertTrue(GameMediaAccess.hasPersistedReadPermission(selected, persisted))
        assertFalse(
            GameMediaAccess.hasPersistedReadPermission(
                "content://provider/document/other.iso",
                persisted
            )
        )
    }

    @Test
    fun rejectsAnEmptyPersistedGrantSet() {
        assertFalse(
            GameMediaAccess.hasPersistedReadPermission(
                "content://provider/document/ps2.iso",
                emptySet()
            )
        )
    }
}
