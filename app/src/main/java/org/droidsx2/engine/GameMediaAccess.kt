package org.droidsx2.engine

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.system.Os
import android.system.OsConstants
import java.io.IOException

/**
 * Keeps PS2 media readable after the picker activity and process have gone away.
 *
 * The VM opens Android content URIs through a file-descriptor bridge and performs
 * random reads while seeking through an ISO/CHD. A temporary stream grant or a
 * non-seekable provider pipe is therefore not sufficient for a library entry.
 */
object GameMediaAccess {
    fun retainReadPermissionAndVerify(context: Context, uri: Uri) {
        requireContentUri(uri)
        val resolver = context.contentResolver
        if (!hasPersistedReadPermission(uri.toString(), persistedReadUris(resolver))) {
            try {
                resolver.takePersistableUriPermission(
                    uri,
                    Intent.FLAG_GRANT_READ_URI_PERMISSION
                )
            } catch (error: SecurityException) {
                throw IOException(
                    "O Android não concedeu permissão permanente de leitura para esta imagem.",
                    error
                )
            }
        }

        if (!hasPersistedReadPermission(uri.toString(), persistedReadUris(resolver))) {
            throw IOException(
                "A permissão permanente de leitura não foi mantida. Adicione a imagem novamente."
            )
        }
        verifySeekableReadAccess(context, uri)
    }

    fun requirePersistedReadAccess(context: Context, uriString: String) {
        val uri = runCatching { Uri.parse(uriString) }.getOrElse {
            throw IOException("O endereço da imagem salva na biblioteca é inválido.", it)
        }
        requireContentUri(uri)
        if (!hasPersistedReadPermission(uriString, persistedReadUris(context))) {
            throw IOException(
                "O acesso à imagem expirou. Remova o item da biblioteca e adicione-o novamente."
            )
        }
        verifySeekableReadAccess(context, uri)
    }

    internal fun hasPersistedReadPermission(
        uri: String,
        persistedReadUris: Set<String>
    ): Boolean = uri in persistedReadUris

    private fun persistedReadUris(context: Context): Set<String> =
        persistedReadUris(context.contentResolver)

    private fun persistedReadUris(
        resolver: android.content.ContentResolver
    ): Set<String> = resolver.persistedUriPermissions
        .asSequence()
        .filter { it.isReadPermission }
        .map { it.uri.toString() }
        .toSet()

    private fun requireContentUri(uri: Uri) {
        if (!uri.scheme.equals("content", ignoreCase = true)) {
            throw IOException("A imagem precisa ser selecionada pelo seletor de arquivos do Android.")
        }
    }

    private fun verifySeekableReadAccess(context: Context, uri: Uri) {
        val descriptor = try {
            context.contentResolver.openFileDescriptor(uri, "r")
        } catch (error: SecurityException) {
            throw IOException("O Android negou acesso de leitura à imagem selecionada.", error)
        } ?: throw IOException("O provedor de arquivos não conseguiu abrir a imagem selecionada.")

        descriptor.use { file ->
            if (file.statSize == 0L) {
                throw IOException("A imagem selecionada está vazia.")
            }
            try {
                // The PS2 disc reader seeks to arbitrary sectors; streaming-only
                // providers cannot be used as a mounted disc image.
                Os.lseek(file.fileDescriptor, 0L, OsConstants.SEEK_SET)
            } catch (error: Exception) {
                throw IOException(
                    "Este provedor não oferece acesso aleatório. Salve a imagem em um local " +
                        "com suporte a leitura e busca e adicione-a novamente.",
                    error
                )
            }
        }
    }
}
