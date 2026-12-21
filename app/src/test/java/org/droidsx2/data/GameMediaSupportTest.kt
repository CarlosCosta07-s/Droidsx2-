package org.droidsx2.data

import java.nio.charset.StandardCharsets
import java.util.Base64
import org.junit.Assert.assertEquals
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
    fun compressedImagesCanUseOpaqueSafUris() {
        listOf("chd", "cso", "zso").forEach { extension ->
            assertTrue(
                GameMediaSupport.isLaunchable(
                    "game.$extension",
                    "content://provider/document/opaque-id"
                )
            )
        }
    }

    @Test
    fun compressedBridgeUriPreservesOriginalUriAndReaderExtension() {
        val original = "content://provider/document/primary%3Agames%2Fgame.CHD"
        val bridge = GameMediaSupport.nativeLaunchUri("game.CHD", original)
        val segments = bridge.removePrefix("content://media.droidsx2/").split('/')

        assertEquals(2, segments.size)
        assertEquals("disc.chd", segments[1])
        assertEquals(
            original,
            String(Base64.getUrlDecoder().decode(segments[0]), StandardCharsets.UTF_8)
        )
    }

    @Test
    fun compressedUrisWithVisibleExtensionDoNotNeedBridge() {
        val original = "content://provider/document/primary%3Agames%2Fgame.chd"
        assertEquals(original, GameMediaSupport.nativeLaunchUri("game.chd", original))
    }

    @Test
    fun compressedUriWithQueryUsesBridgeAndKeepsOriginalQuery() {
        val original = "content://provider/document/game.chd?token=read"
        val bridge = GameMediaSupport.nativeLaunchUri("game.chd", original)
        val token = bridge.removePrefix("content://media.droidsx2/").substringBefore('/')

        assertEquals(
            original,
            String(Base64.getUrlDecoder().decode(token), StandardCharsets.UTF_8)
        )
        assertTrue(bridge.endsWith("/disc.chd"))
    }

    @Test
    fun flatImagesKeepTheirOriginalUri() {
        val original = "content://provider/document/opaque-id"
        assertEquals(original, GameMediaSupport.nativeLaunchUri("game.iso", original))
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
}
