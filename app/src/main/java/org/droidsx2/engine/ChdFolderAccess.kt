package org.droidsx2.engine

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.provider.DocumentsContract
import android.provider.DocumentsContract.Document
import android.provider.OpenableColumns
import java.io.IOException

data class ChdFolderSelection(
    val uri: String,
    val displayName: String
)

/** Persisted SAF access to one user-selected folder containing CHD parent files. */
object ChdFolderAccess {
    private const val PREFS_NAME = "droidsx2"
    private const val KEY_TREE_URI = "chd_tree_uri"
    private const val KEY_TREE_LABEL = "chd_tree_label"

    fun savedLabel(context: Context): String? =
        context.applicationContext.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
            .getString(KEY_TREE_LABEL, null)

    fun retainAndStore(context: Context, treeUri: Uri): ChdFolderSelection {
        if (!treeUri.scheme.equals("content", ignoreCase = true) ||
            !DocumentsContract.isTreeUri(treeUri)
        ) {
            throw IOException("O seletor não retornou uma pasta SAF válida.")
        }

        val app = context.applicationContext
        val resolver = app.contentResolver
        try {
            resolver.takePersistableUriPermission(
                treeUri,
                Intent.FLAG_GRANT_READ_URI_PERMISSION
            )
        } catch (error: SecurityException) {
            throw IOException("O Android não concedeu acesso permanente à pasta.", error)
        }

        val persisted = resolver.persistedUriPermissions.any {
            it.uri == treeUri && it.isReadPermission
        }
        if (!persisted) {
            throw IOException("A permissão permanente de leitura da pasta não foi mantida.")
        }

        val treeId = runCatching { DocumentsContract.getTreeDocumentId(treeUri) }
            .getOrElse { throw IOException("Não foi possível identificar a pasta selecionada.", it) }
        if (treeId.isBlank()) {
            throw IOException("A pasta selecionada não possui um identificador válido.")
        }

        val childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, treeId)
        val cursor = try {
            resolver.query(childrenUri, arrayOf(Document.COLUMN_DOCUMENT_ID), null, null, null)
        } catch (error: SecurityException) {
            throw IOException("O provedor negou a leitura da pasta selecionada.", error)
        } ?: throw IOException("O provedor não permite listar o conteúdo dessa pasta.")
        cursor.use { /* Opening the cursor verifies that listing is supported. */ }

        val rootDocument = DocumentsContract.buildDocumentUriUsingTree(treeUri, treeId)
        val label = runCatching {
            resolver.query(rootDocument, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)
                ?.use { c -> if (c.moveToFirst()) c.getString(0) else null }
        }.getOrNull()?.takeIf { it.isNotBlank() }
            ?: treeId.substringAfterLast('/').substringAfter(':').ifBlank { "Pasta selecionada" }

        val preferences = app.getSharedPreferences(PREFS_NAME, Context.MODE_PRIVATE)
        val saved = preferences.edit()
            .putString(KEY_TREE_URI, treeUri.toString())
            .putString(KEY_TREE_LABEL, label)
            .commit()
        if (!saved) {
            throw IOException("Não foi possível salvar a permissão da pasta.")
        }

        return ChdFolderSelection(treeUri.toString(), label)
    }
}
