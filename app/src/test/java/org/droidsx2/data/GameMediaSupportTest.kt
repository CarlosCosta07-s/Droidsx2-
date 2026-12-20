package org.droidsx2.data

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class GameMediaSupportTest {
    @Test
    fun flatDiscImagesDoNotDependOnUriFilename() {
        listOf("game.iso", "game.bin", "game.img", "game.mdf", "game.nrg").forEach { name ->
            assertTrue(GameMediaSupport.isLaunchable(name, "content://provider/document/opaque-id"))
        }
    }

    @Test
    fun compressedImagesRequireTheirExtensionInNativeUri() {
        listOf("chd", "cso", "zso").forEach { extension ->
            assertTrue(
                GameMediaSupport.isLaunchable(
                    "game.$extension",
                    "content://provider/document/primary%3Agames%2Fgame.$extension"
                )
            )
            assertFalse(
                GameMediaSupport.isLaunchable(
                    "game.$extension",
                    "content://provider/document/opaque-id"
                )
            )
        }
    }

    @Test
    fun unsupportedContainersAndCueSheetsStayDisabled() {
        listOf("zip", "cue", "7z", "rar", "gz", "unknown").forEach { extension ->
            assertFalse(
                GameMediaSupport.isLaunchable(
                    "game.$extension",
                    "content://provider/document/game.$extension"
                )
            )
        }
    }

    @Test
    fun extensionMatchingIsCaseInsensitive() {
        assertTrue(
            GameMediaSupport.isLaunchable(
                "GAME.CHD",
                "content://provider/document/primary%3AGAMES%2FGAME.CHD"
            )
        )
    }
}
