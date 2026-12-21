package org.droidsx2.engine

import java.io.File
import java.util.zip.ZipFile

/**
 * Locates the packaged runtime without loading it.
 *
 * Android may keep native libraries directly inside an APK instead of
 * extracting them into ApplicationInfo.nativeLibraryDir. Therefore checking
 * only that directory can incorrectly report a valid installation as "core off".
 */
internal data class NativeEngineStatus(
    val message: String,
    val available: Boolean
)

internal object NativeEmulator {
    private const val LIBRARY_BASE_NAME = "droids2-core"

    fun inspect(
        nativeLibraryDirectory: File,
        apkFiles: List<File>,
        supportedAbis: List<String>
    ): NativeEngineStatus {
        val libraryName = System.mapLibraryName(LIBRARY_BASE_NAME)
        val extractedLibrary = File(nativeLibraryDirectory, libraryName)

        if (extractedLibrary.isFile && extractedLibrary.length() > 0L) {
            return NativeEngineStatus(
                message = "Biblioteca nativa droids2-core encontrada no diretório de bibliotecas.",
                available = true
            )
        }

        val abiEntries = supportedAbis.distinct().map { abi ->
            "lib/$abi/$libraryName" to abi
        }

        for (apkFile in apkFiles.distinct()) {
            if (!apkFile.isFile) continue

            val packagedAbi = runCatching {
                ZipFile(apkFile).use { apk ->
                    abiEntries.firstOrNull { (entryName, _) ->
                        val entry = apk.getEntry(entryName)
                        entry != null && entry.size > 0L
                    }?.second
                }
            }.getOrNull()

            if (packagedAbi != null) {
                return NativeEngineStatus(
                    message = "Biblioteca nativa droids2-core encontrada no APK para $packagedAbi; carregamento adiado até iniciar uma sessão.",
                    available = true
                )
            }
        }

        return NativeEngineStatus(
            message = "Biblioteca nativa droids2-core não encontrada nos APKs instalados nem no diretório de bibliotecas.",
            available = false
        )
    }
}
