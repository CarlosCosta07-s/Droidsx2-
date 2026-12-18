package org.droidsx2.engine

/**
 * JNI boundary between the Android application and the native emulation runtime.
 *
 * The current native library is only a bootstrap stub. Do not expose game-session
 * operations here until the corresponding PCSX2 host services are implemented.
 */
internal object NativeEmulator {
    init {
        System.loadLibrary("droidsx2_android")
    }

    external fun getStatus(): String
}
