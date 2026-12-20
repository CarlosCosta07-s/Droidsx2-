package org.droidsx2.engine

import java.io.File

/**
 * Checks that the packaged runtime exists without loading it.
 *
 * Loading libdroids2-core.so can execute native static initializers. That work
 * is intentionally deferred until NativeSession starts on its worker thread so
 * a native loader/startup failure cannot prevent the library UI from opening.
 */
internal data class NativeEngineStatus(
    val message: String,
    val available: Boolean
)

internal object NativeEmulator {
    private const val LIBRARY_BASE_NAME = "droids2-core"

    fun inspect(nativeLibraryDirectory: File): NativeEngineStatus {
        val library = File(nativeLibraryDirectory, System.mapLibraryName(LIBRARY_BASE_NAME))
        val available = library.isFile && library.length() > 0L

        return if (available) {
            NativeEngineStatus(
                message = "Biblioteca nativa ARM64 encontrada; carregamento adiado até iniciar uma sessão.",
                available = true
            )
        } else {
            NativeEngineStatus(
                message = "Biblioteca nativa droids2-core não encontrada nesta instalação.",
                available = false
            )
        }
    }
}
