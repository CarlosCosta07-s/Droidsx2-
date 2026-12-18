package org.droidsx2.engine

import android.content.Context
import android.view.SurfaceHolder
import android.view.SurfaceView

/** Android-owned surface. The GS renderer will attach here when its backend is implemented. */
class NativeEmulationSurface(context: Context) : SurfaceView(context), SurfaceHolder.Callback {
    init {
        holder.addCallback(this)
        isFocusable = true
        isFocusableInTouchMode = true
        keepScreenOn = true
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        NativeSession.onNativeSurfaceUnavailable()
    }

    override fun surfaceChanged(
        holder: SurfaceHolder,
        format: Int,
        width: Int,
        height: Int
    ) {
        if (width > 0 && height > 0 && holder.surface.isValid) {
            NativeSession.onNativeSurfaceReady()
        }
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        NativeSession.onNativeSurfaceUnavailable()
    }
}
