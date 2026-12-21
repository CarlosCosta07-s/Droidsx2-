package org.droidsx2.engine;

/**
 * Native library loader. The Android VM and its JNI host are compiled into the
 * single libdroids2-core.so runtime library.
 *
 * The original Droidsx2 interpreter remains in the source tree and native host
 * tests, but is not loaded as a second runtime emulator.
 */
public final class NativeBridge {
    static {
        System.loadLibrary("droids2-core");
    }

    private NativeBridge() {}

    /** Forces class initialization so NativeApp can rely on the library being loaded. */
    public static void ensureLoaded() {}

    /** Identifies the Droidsx2-owned diagnostic core included in this library. */
    public static native String nativeGetCoreInfo();

    /** Initializes the owned EE/IOP system from a user-selected BIOS image. */
    public static native String nativeInitializeBios(String biosPath);

    /** Executes a bounded number of instructions in the diagnostic system. */
    public static native String nativeRunInstructions(int maximumInstructions);

    /** Releases all resources owned by the diagnostic system. */
    public static native void nativeShutdown();
}
