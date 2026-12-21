package org.droidsx2.data

import java.nio.charset.StandardCharsets
import java.util.Base64
import java.util.Locale

/**
 * Formats that the Android single-document flow can pass to the native CD/DVD
 * reader. Compressed images use a bridge URI when a SAF provider hides the
 * original extension behind an opaque document ID.
 */
object GameMediaSupport {
    private val flatImageExtensions = setOf("iso", "bin", "img", "mdf", "nrg")
    private val extensionSelectedReader = setOf("chd", "cso", "zso")

    fun isLaunchable(fileName: String, uri: String): Boolean {
        val extension = fileName.substringAfterLast('.', "").lowercase(Locale.ROOT)
        if (uri.isBlank()) return false
        return extension in flatImageExtensions || extension in extensionSelectedReader
    }

    /**
     * PCSX2 selects CHD/CSO/ZSO readers from the path extension. Some Android
     * document providers expose only opaque IDs, so preserve the source URI in
     * a URL-safe token and put the real extension at the end of the native path.
     * NativeApp resolves this private bridge URI back to the original SAF URI.
     */
    fun nativeLaunchUri(fileName: String, sourceUri: String): String {
        val extension = fileName.substringAfterLast('.', "").lowercase(Locale.ROOT)
        if (extension !in extensionSelectedReader) return sourceUri

        // A query or fragment after the extension is still part of the path
        // passed to PCSX2 and can change its reader selection; bridge those URIs too.
        if (sourceUri.endsWith(".$extension", ignoreCase = true)) return sourceUri

        val token = Base64.getUrlEncoder()
            .withoutPadding()
            .encodeToString(sourceUri.toByteArray(StandardCharsets.UTF_8))
        return "content://media.droidsx2/$token/disc.$extension"
    }
}
