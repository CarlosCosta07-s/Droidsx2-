package kr.co.iefriends.pcsx2;

import android.content.ContentResolver;
import android.content.Context;
import android.net.Uri;
import android.os.Build;
import android.view.Surface;

import org.droidsx2.engine.NativeBridge;

import java.io.File;
import java.util.concurrent.atomic.AtomicReference;

/**
 * Minimal Android host contract for the upstream PS2 VM, kept behind the Droidsx2 UI.
 *
 * This class deliberately exposes only the lifecycle, surface and filesystem callbacks
 * required by the first BIOS-only boot. Optional frontend services remain no-op until
 * they are connected to Droidsx2 settings and input.
 */
public final class NativeApp {
    private static volatile Context context;

    static {
        // NativeBridge is the one owner of System.loadLibrary("droids2-core").
        NativeBridge.nativeGetCoreInfo();
    }

    private NativeApp() {}

    public static void initializeForDroidsx2(
            Context appContext,
            String dataPath,
            String biosFolder
    ) {
        context = appContext.getApplicationContext();
        initialize(dataPath, biosFolder, Build.VERSION.SDK_INT);
    }

    /** Initializes PCSX2/ARMSX2 host folders, settings layers and JNI callbacks. */
    public static native void initialize(String path, String biosFolder, int apiVer);

    /** Runs the BIOS/no-disc VM loop on the caller's dedicated worker thread. */
    public static native boolean runVMThread(String path);

    public static native void pause();
    public static native void resume();
    public static native void shutdown();
    public static native boolean hasActiveVM();
    public static native String getLastBootError();
    public static native int getLastBootResult();

    public static native void onNativeSurfaceCreated();
    public static native void onNativeSurfaceChanged(Surface surface, int width, int height);
    public static native void onNativeSurfaceDestroyed();
    public static native void setDisplayRefreshRate(float hz);

    /** Called by native code from the VM thread. */
    public static void vmSetPaused(boolean paused) {
        // NativeSession owns Compose state and updates it when the user requests pause/resume.
    }

    /** Called by native IOP audio/input callbacks; haptics are connected in a later pass. */
    public static void onPadRumble(int pad, int largeMotor, int smallMotor) {}

    /** Optional achievements notification sound. */
    public static void playSound(String path) {}

    public static void onAutoTuneCommitted(
            String serial, String section, String key, String value
    ) {}

    public static void onAutoTuneDisplayScale(int value) {}

    public static void onEyeToyCameraWanted() {}

    /** Android Storage Access Framework fallback used by upstream FileSystem code. */
    public static int openContentUri(String uriString) {
        Context app = context;
        if (app == null || uriString == null || uriString.isEmpty()) return -1;
        try {
            ContentResolver resolver = app.getContentResolver();
            android.os.ParcelFileDescriptor descriptor =
                    resolver.openFileDescriptor(Uri.parse(uriString), "r");
            return descriptor != null ? descriptor.detachFd() : -1;
        } catch (Throwable ignored) {
            return -1;
        }
    }

    public static boolean createDirectoryPath(String path) {
        if (path == null || path.isEmpty()) return false;
        try {
            File directory = new File(path);
            return directory.isDirectory() || (directory.mkdirs() && directory.isDirectory());
        } catch (Throwable ignored) {
            return false;
        }
    }

    public static boolean createFilePath(String path) {
        if (path == null || path.isEmpty()) return false;
        try {
            File file = new File(path);
            if (file.isFile()) return true;
            File parent = file.getParentFile();
            if (parent != null && !parent.isDirectory() && !parent.mkdirs()) return false;
            return file.createNewFile() || file.isFile();
        } catch (Throwable ignored) {
            return false;
        }
    }

    /** Multi-file CHD discovery is not needed by the initial BIOS-only boot. */
    public static String[] findSiblingChds(String uriString) {
        return new String[0];
    }
}
