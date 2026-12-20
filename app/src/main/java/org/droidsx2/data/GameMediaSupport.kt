package org.droidsx2.data

import java.util.Locale

/**
 * Formats that the current Android single-document flow can hand to the native
 * CD/DVD reader without guessing the reader from an opaque provider URI.
 */
object GameMediaSupport {
    private val flatImageExtensions = setOf("iso", "bin", "img", "mdf", "nrg")
    private val extensionSelectedReader = setOf("chd", "cso", "zso")

    fun isLaunchable(fileName: String, uri: String): Boolean {
        val extension = fileName.substringAfterLast('.', "").lowercase(Locale.ROOT)
        if (extension in flatImageExtensions) return true
        if (extension !in extensionSelectedReader) return false

        // PCSX2 chooses the compressed reader using Path::GetExtension(uri).
        // Keep these formats disabled when a SAF provider replaces the file name
        // with an opaque document ID: the native reader would treat it as a flat ISO.
        val nativePath = uri.substringBefore('#').substringBefore('?')
        return nativePath.endsWith(".$extension", ignoreCase = true)
    }
}
