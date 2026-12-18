package org.droidsx2.engine

import org.droidsx2.BuildConfig
import kr.co.iefriends.pcsx2.NativeApp

/**
 * Selects either the diagnostic JNI library or the pinned ARMSX2 native library.
 *
 * ARMSX2 mode only loads the native core at this stage. It does not yet initialize
 * a PS2 VM or start a game; that requires the runtime/session adapter.
 */
internal object NativeEmulator {
    private val status: String

    init {
        if (BuildConfig.ARMSX2_CORE_ENABLED) {
            NativeApp.loadCoreLibrary()
            status = "Biblioteca nativa ARMSX2 carregada; VM ainda não inicializada."
        } else {
            System.loadLibrary("droidsx2_android")
            status = getDiagnosticStatus()
        }
    }

    fun getStatus(): String = status

    private external fun getDiagnosticStatus(): String
}
