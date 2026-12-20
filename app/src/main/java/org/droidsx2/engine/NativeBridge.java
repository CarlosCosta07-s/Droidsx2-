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
}
