package org.droidsx2.engine;

/** Stable, Droidsx2-owned JNI boundary. No upstream emulator JNI contract is exposed here. */
public final class NativeBridge {
    static {
        System.loadLibrary("droidsx2_core");
    }

    private NativeBridge() {}

    public static native String nativeGetCoreInfo();

    public static native String nativeInitializeBios(String biosPath);

    public static native void nativeShutdown();
}
