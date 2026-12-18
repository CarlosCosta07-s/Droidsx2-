package kr.co.iefriends.pcsx2;

import android.content.Context;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.util.Log;
import android.view.Surface;

import java.io.File;
import java.io.IOException;
import java.util.concurrent.atomic.AtomicReference;
import java.util.function.Consumer;

/**
 * Minimal JNI compatibility surface for the pinned ARMSX2 native core.
 *
 * This class deliberately does not load emucore automatically. The current
 * Droidsx2 CMake target is still the diagnostic stub; call loadCoreLibrary()
 * only after the Gradle/CMake integration produces libemucore.so.
 *
 * UI callbacks are optional and may be registered by the Android runtime.
 * Native callbacks can arrive from emulation threads, so listeners must
 * dispatch UI mutations to the main thread themselves.
 */
public final class NativeApp {
    private static final String TAG = "Droidsx2Native";
    private static volatile Context appContext;
    private static final AtomicReference<Consumer<Boolean>> pauseListener =
            new AtomicReference<>();
    private static final AtomicReference<PadRumbleListener> rumbleListener =
            new AtomicReference<>();
    private static final AtomicReference<Consumer<String>> soundListener =
            new AtomicReference<>();
    private static final AtomicReference<Runnable> eyeToyPermissionListener =
            new AtomicReference<>();

    private NativeApp() {
    }

    public interface PadRumbleListener {
        void onRumble(int pad, int largeMotor, int smallMotor);
    }

    public static void attachContext(Context context) {
        appContext = context == null ? null : context.getApplicationContext();
    }

    public static void setPauseListener(Consumer<Boolean> listener) {
        pauseListener.set(listener);
    }

    public static void setPadRumbleListener(PadRumbleListener listener) {
        rumbleListener.set(listener);
    }

    public static void setSoundListener(Consumer<String> listener) {
        soundListener.set(listener);
    }

    public static void setEyeToyPermissionListener(Runnable listener) {
        eyeToyPermissionListener.set(listener);
    }

    /** Load only after the Android CMake target packages libemucore.so. */
    public static void loadCoreLibrary() {
        System.loadLibrary("emucore");
    }

    // ---- Required ARMSX2-to-host callbacks ---------------------------------

    public static void vmSetPaused(boolean paused) {
        Consumer<Boolean> listener = pauseListener.get();
        if (listener != null) {
            listener.accept(paused);
        }
    }

    public static void onPadRumble(int pad, int largeMotor, int smallMotor) {
        PadRumbleListener listener = rumbleListener.get();
        if (listener != null) {
            listener.onRumble(pad, largeMotor, smallMotor);
        }
    }

    public static void playSound(String path) {
        Consumer<String> listener = soundListener.get();
        if (listener != null && path != null) {
            listener.accept(path);
        }
    }

    /** Auto-tune UI integration is intentionally inactive in the first boot path. */
    public static void onAutoTuneCommitted(
            String serial, String section, String key, String value) {
        Log.d(TAG, "Auto-tune callback ignored until per-game settings are implemented.");
    }

    /** Auto-tune UI integration is intentionally inactive in the first boot path. */
    public static void onAutoTuneDisplayScale(int value) {
        Log.d(TAG, "Auto-tune display-scale callback ignored until display scaling is implemented.");
    }

    public static void onEyeToyCameraWanted() {
        Runnable listener = eyeToyPermissionListener.get();
        if (listener != null) {
            listener.run();
        }
    }

    // ---- File helpers called from the native filesystem layer --------------

    public static int openContentUri(String uriString) {
        Context context = appContext;
        if (context == null || uriString == null || uriString.isEmpty()) {
            return -1;
        }

        try {
            ParcelFileDescriptor descriptor = context.getContentResolver()
                    .openFileDescriptor(Uri.parse(uriString), "r");
            if (descriptor == null) {
                return -1;
            }
            try {
                return descriptor.detachFd();
            } finally {
                descriptor.close();
            }
        } catch (Exception error) {
            Log.w(TAG, "Unable to open document URI for native access.", error);
            return -1;
        }
    }

    public static boolean createDirectoryPath(String path) {
        if (path == null || path.isEmpty()) {
            return false;
        }
        try {
            File directory = new File(path);
            return directory.isDirectory() || (directory.mkdirs() && directory.isDirectory());
        } catch (SecurityException error) {
            Log.w(TAG, "Unable to create native directory.", error);
            return false;
        }
    }

    public static boolean createFilePath(String path) {
        if (path == null || path.isEmpty()) {
            return false;
        }
        try {
            File file = new File(path);
            if (file.isFile()) {
                return true;
            }
            File parent = file.getParentFile();
            if (parent != null && !parent.isDirectory() && !parent.mkdirs() && !parent.isDirectory()) {
                return false;
            }
            return file.createNewFile() || file.isFile();
        } catch (IOException | SecurityException error) {
            Log.w(TAG, "Unable to create native file.", error);
            return false;
        }
    }

    /** Multi-part CHD lookup is not part of the initial Android boot milestone. */
    public static String[] findSiblingChds(String uriString) {
        return new String[0];
    }

    // ---- Minimal native entry points needed by the first boot milestone ----

    public static native void initialize(String dataDirectory, String biosDirectory, int apiLevel);
    public static native void setSetting(String section, String key, String type, String value);
    public static native void commitSettings();
    public static native boolean runVMThread(String bootPath);
    public static native void pause();
    public static native void resume();
    public static native void shutdown();
    public static native boolean hasActiveVM();

    public static native void onNativeSurfaceCreated();
    public static native void onNativeSurfaceChanged(Surface surface, int width, int height);
    public static native void onNativeSurfaceDestroyed();
    public static native void setDisplayRefreshRate(float refreshRateHz);
    public static native void setAppBackgrounded(boolean backgrounded);

    public static native void setPadButton(int button, int range, boolean pressed);
    public static native void resetKeyStatus();

    public static native float getFPS();
    public static native float getEmuSpeedPercent();
    public static native String getLastBootError();
}
