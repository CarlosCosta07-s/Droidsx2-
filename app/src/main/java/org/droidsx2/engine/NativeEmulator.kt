package org.droidsx2.engine

/** Loads the only Android runtime library: libdroids2-core.so. */
internal object NativeEmulator {
    private val cachedCoreInfo: String by lazy {
        NativeBridge.ensureLoaded()
        "droids2-core | VM Android/ARM64 PCSX2/ARMSX2 | backend único"
    }

    fun getStatus(): String = cachedCoreInfo
}
