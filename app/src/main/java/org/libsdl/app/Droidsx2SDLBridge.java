package org.libsdl.app;

/**
 * Narrow Droidsx2 host hook for the SDL3 Android controller bridge.
 *
 * The SDL JNI_OnLoad registers callbacks for the upstream Java package.
 * ARMSX2's Android MainActivity calls nativeSetupJNI() and initialize()
 * after NativeApp.initialize(); keep that same ordering without importing
 * the upstream activity or frontend.
 */
public final class Droidsx2SDLBridge {
    private Droidsx2SDLBridge() {}

    public static void initializeControllerRuntime() {
        SDLControllerManager.nativeSetupJNI();
        SDLControllerManager.initialize();
    }
}
