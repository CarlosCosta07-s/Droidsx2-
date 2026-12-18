package org.droidsx2.engine

/** Loads and reports the native library implemented inside the Droidsx2 repository. */
internal object NativeEmulator {
    private val cachedCoreInfo: String by lazy { NativeBridge.nativeGetCoreInfo() }

    fun getStatus(): String = cachedCoreInfo
}
