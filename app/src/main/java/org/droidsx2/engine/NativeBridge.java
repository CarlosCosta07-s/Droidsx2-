package org.droidsx2.engine;

/** Stable Droidsx2-owned JNI boundary inside the unified droids2-core library. */
public final class NativeBridge {
    static {
        System.loadLibrary("droids2-core");
    }

    private NativeBridge() {}

    public static native String nativeGetCoreInfo();

    public static native String nativeInitializeBios(String biosPath);

    /**
     * Runs a bounded diagnostic batch on the caller's worker thread.
     * The native side rejects zero and limits above one million instructions.
     */
    public static native String nativeRunInstructions(int maximumInstructions);

    public static native void nativeShutdown();
}
