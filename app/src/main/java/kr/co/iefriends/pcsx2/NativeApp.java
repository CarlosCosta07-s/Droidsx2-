package kr.co.iefriends.pcsx2;

import android.content.ContentResolver;
import android.content.Context;
import android.net.Uri;
import android.os.Build;
import android.os.ParcelFileDescriptor;
import android.content.res.AssetManager;
import android.view.Surface;

import org.droidsx2.engine.AndroidRumbleFeedback;
import org.droidsx2.engine.NativeBridge;
import org.droidsx2.engine.NativeSession;
import org.libsdl.app.Droidsx2SDLBridge;

import java.io.File;
import java.io.FileOutputStream;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.Base64;
import java.util.List;

/**
 * Minimal Android host contract for the upstream PS2 VM, kept behind the Droidsx2 UI.
 *
 * This class deliberately exposes only the lifecycle, surface and filesystem callbacks
 * required by the first BIOS-only boot. Optional frontend services remain no-op until
 * they are connected to Droidsx2 settings and input.
 */
public final class NativeApp {
    private static volatile Context context;
    private static volatile boolean initialized;

    static {
        // NativeBridge is the one owner of System.loadLibrary("droids2-core").
        NativeBridge.ensureLoaded();
    }

    private NativeApp() {}

    public static synchronized void initializeForDroidsx2(
            Context appContext,
            String dataPath,
            String biosFolder
    ) {
        context = appContext.getApplicationContext();
        if (initialized) return;
        File root = new File(dataPath);
        if (!root.isDirectory() && !root.mkdirs() && !root.isDirectory()) {
            throw new IllegalStateException("Não foi possível criar a pasta de dados do núcleo.");
        }
        try {
            copyAssetTree(context.getAssets(), "resources", root);
            File resources = new File(root, "resources");
            if (resources.isDirectory()) {
                File noMedia = new File(resources, ".nomedia");
                if (!noMedia.exists()) noMedia.createNewFile();
            }
        } catch (IOException error) {
            throw new IllegalStateException("Não foi possível preparar os recursos Android do núcleo.", error);
        }
        initialize(dataPath, biosFolder, Build.VERSION.SDK_INT);
        boolean adpfEnabled = context.getSharedPreferences("droidsx2", Context.MODE_PRIVATE)
                .getBoolean("adpf_enabled", false);
        setAdpfEnabled(adpfEnabled);

        // Match the working ARMSX2 Android host: after NativeApp.initialize(),
        // bind SDL3's Java controller callbacks and create its Android handlers.
        Droidsx2SDLBridge.initializeControllerRuntime();
        initialized = true;
    }


    /**
     * Copies the upstream APK resources into the same DataRoot passed to the
     * native VM. Existing files are kept so user-installed patches and custom
     * resources are not overwritten during app updates.
     */
    private static void copyAssetTree(AssetManager assets, String assetPath, File root)
            throws IOException {
        String[] children = assets.list(assetPath);
        File destination = new File(root, assetPath);
        if (children != null && children.length > 0) {
            if (!destination.isDirectory() && !destination.mkdirs() && !destination.isDirectory()) {
                throw new IOException("Não foi possível criar " + destination);
            }
            for (String child : children) {
                copyAssetTree(assets, assetPath + File.separator + child, root);
            }
            return;
        }

        if (destination.isFile()) return;
        File parent = destination.getParentFile();
        if (parent != null && !parent.isDirectory() && !parent.mkdirs() && !parent.isDirectory()) {
            throw new IOException("Não foi possível criar " + parent);
        }

        InputStream assetStream;
        try {
            assetStream = assets.open(assetPath);
        } catch (FileNotFoundException missingAsset) {
            // AssetManager.list() also returns an empty array for an empty directory.
            if (children != null && !destination.exists()) {
                if (destination.mkdirs() || destination.isDirectory()) return;
            }
            throw missingAsset;
        }

        try (InputStream input = assetStream;
             FileOutputStream output = new FileOutputStream(destination)) {
            byte[] buffer = new byte[64 * 1024];
            int count;
            while ((count = input.read(buffer)) != -1) {
                if (count > 0) output.write(buffer, 0, count);
            }
            output.getFD().sync();
        }
    }

    /** Initializes PCSX2/ARMSX2 host folders, settings layers and JNI callbacks. */
    public static native void initialize(String path, String biosFolder, int apiVer);

    /** Runs the BIOS/no-disc VM loop on the caller's dedicated worker thread. */
    public static native boolean runVMThread(String path);

    public static native void pause();
    public static native void resume();
    public static native void setAppBackgrounded(boolean backgrounded);
    public static native void shutdown();
    public static native boolean hasActiveVM();
    public static native String getLastBootError();
    public static native int getLastBootResult();

    /** Actual rendered frames per second reported by the native performance monitor. */
    public static native float getFPS();
    /** Nominal emulated PS2 frame cadence in Hz, not the Android panel refresh rate. */
    public static native float getNominalFrameRate();
    /** Coherent CPU/GS/VU/GPU and frame-time sample from the native performance monitor. */
    public static native String getPerfSnapshot();
    /** On-demand CPU/GPU clocks, thermal zones and native thread-placement snapshot. */
    public static native String getPowerSnapshot();

    /** Game identity probes used by the Droidsx2 per-game settings bridge. */
    public static native String getGameSerial();
    private static native String getGameSerialFromFd(int fd);

    /** Merge-only staged INI writer: preserves all settings this frontend does not own. */
    public static native boolean gameIniBeginMergeStage(String serial);
    public static native void gameIniClearStage();
    public static native void gameIniPut(String section, String key, String value);
    public static native boolean gameIniCommitWrite();

    /** Optional Android PerformanceHintManager CPU scheduling hint (API 33+). */
    public static native void setAdpfEnabled(boolean enabled);

    public static native void onNativeSurfaceCreated();
    public static native void onNativeSurfaceChanged(Surface surface, int width, int height);
    public static native void onNativeSurfaceDestroyed();
    public static native void setDisplayRefreshRate(float hz);

    /** Forwards Android gamepad buttons and analog pressures to PS2 pad 1. */
    public static native void setPadButton(int index, int range, boolean isKeyPressed);

    /** Called by native code from the VM thread. */
    public static void vmSetPaused(boolean paused) {
        // Reflect only the state confirmed by VMManager, not the user's request.
        NativeSession.INSTANCE.onNativePausedChanged(paused);
    }

    /** Called by native IOP rumble callbacks; the Android router handles thread affinity. */
    public static void onPadRumble(int pad, int largeMotor, int smallMotor) {
        Context app = context;
        if (app != null) {
            AndroidRumbleFeedback.onPadRumble(app, pad, largeMotor, smallMotor);
        }
    }

    /** Optional achievements notification sound. */
    public static void playSound(String path) {}

    public static void onAutoTuneCommitted(
            String serial, String section, String key, String value
    ) {}

    public static void onAutoTuneDisplayScale(int value) {}

    public static void onEyeToyCameraWanted() {}

    /**
     * Resolves the private extension bridge used when Android SAF hides a compressed
     * image's filename. The encoded source URI is never sent to a different provider.
     */
    private static Uri resolveNativeMediaUri(String uriString) {
        Uri requested = Uri.parse(uriString);
        if (!"media.droidsx2".equals(requested.getAuthority())) return requested;

        List<String> segments = requested.getPathSegments();
        if (segments.size() != 2 ||
                !segments.get(1).matches("disc\\.(chd|cso|zso)")) {
            return null;
        }

        try {
            byte[] decoded = Base64.getUrlDecoder().decode(segments.get(0));
            Uri source = Uri.parse(new String(decoded, StandardCharsets.UTF_8));
            if (!"content".equalsIgnoreCase(source.getScheme()) ||
                    "media.droidsx2".equals(source.getAuthority())) {
                return null;
            }
            return source;
        } catch (IllegalArgumentException error) {
            return null;
        }
    }

    /**
     * Reads the PS2 serial from the user's selected media without copying the image.
     * The native probe takes ownership of the detached descriptor and closes it.
     */
    public static String getGameSerialFromUri(String uriString) {
        Context app = context;
        if (app == null || uriString == null || uriString.isEmpty()) return "";
        Uri source = resolveNativeMediaUri(uriString);
        if (source == null) return "";
        try (ParcelFileDescriptor descriptor =
                     app.getContentResolver().openFileDescriptor(source, "r")) {
            if (descriptor == null) return "";
            final int detachedFd = descriptor.detachFd();
            final String serial = getGameSerialFromFd(detachedFd);
            return serial == null ? "" : serial.trim();
        } catch (Exception error) {
            android.util.Log.w("Droidsx2GameSettings", "Não foi possível identificar o serial da imagem.", error);
            return "";
        }
    }

    /** Android Storage Access Framework fallback used by upstream FileSystem code. */
    public static int openContentUri(String uriString) {
        Context app = context;
        if (app == null || uriString == null || uriString.isEmpty()) return -1;
        try {
            Uri source = resolveNativeMediaUri(uriString);
            if (source == null) return -1;
            ContentResolver resolver = app.getContentResolver();
            android.os.ParcelFileDescriptor descriptor =
                    resolver.openFileDescriptor(source, "r");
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

    /**
     * Finds CHD parents only inside the folder explicitly granted by the user.
     * The native CHD reader calls this while opening a parent-dependent image.
     */
    public static String[] findSiblingChds(String uriString) {
        Context app = context;
        if (app == null || uriString == null || uriString.isEmpty()) {
            return new String[0];
        }
        String treeUri = app.getSharedPreferences("droidsx2", Context.MODE_PRIVATE)
                .getString("chd_tree_uri", null);
        if (treeUri == null || treeUri.isEmpty()) {
            return new String[0];
        }
        try {
            Uri sourceUri = resolveNativeMediaUri(uriString);
            if (sourceUri == null) return new String[0];
            return ContentChdFiles.findSiblings(
                    app.getContentResolver(),
                    Uri.parse(treeUri),
                    sourceUri
            );
        } catch (RuntimeException error) {
            android.util.Log.w("Droidsx2Media", "Não foi possível localizar CHDs irmãos.", error);
            return new String[0];
        }
    }
}
