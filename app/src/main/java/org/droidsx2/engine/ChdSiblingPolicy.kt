package org.droidsx2.engine

import java.util.Locale

/**
 * Fast, fail-closed boundary checks for the selected CHD directory.
 * Opaque providers are still verified by finding the exact document ID in
 * the selected tree's direct-child listing.
 */
object ChdSiblingPolicy {
    private const val EXTERNAL_STORAGE_AUTHORITY = "com.android.externalstorage.documents"

    @JvmStatic
    fun isDirectChild(
        authority: String,
        treeDocumentId: String,
        selectedDocumentId: String
    ): Boolean {
        if (authority != EXTERNAL_STORAGE_AUTHORITY) return true
        val volumeSeparator = selectedDocumentId.indexOf(':')
        if (volumeSeparator < 0) return false
        val slash = selectedDocumentId.lastIndexOf('/')
        val parentId = if (slash > volumeSeparator) {
            selectedDocumentId.substring(0, slash)
        } else {
            selectedDocumentId.substring(0, volumeSeparator + 1)
        }
        return parentId == treeDocumentId
    }

    @JvmStatic
    fun isChdFileName(displayName: String?): Boolean =
        displayName?.lowercase(Locale.ROOT)?.endsWith(".chd") == true
}
