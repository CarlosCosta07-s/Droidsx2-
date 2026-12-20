package org.droidsx2.engine

import android.content.Context
import android.view.SurfaceHolder
import android.view.SurfaceView
import kr.co.iefriends.pcsx2.NativeApp

/** Android-owned presentation surface passed directly to the GS renderer. */
class NativeEmulationSurface(context: Context) : SurfaceView(context), SurfaceHolder.Callback {
    init {
        holder.addCallback(this)
        isFocusable = true
        isFocusableInTouchMode = true
        keepScreenOn = true
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        NativeApp.onNativeSurfaceCreated()
        NativeSession.onNativeSurfaceUnavailable()
    }

    override fun surfaceChanged(
        holder: SurfaceHolder,
        format: Int,
        width: Int,
        height: Int
    ) {
        if (width > 0 && height > 0 && holder.surface.isValid) {
            NativeApp.onNativeSurfaceChanged(holder.surface, width, height)
            NativeSession.onNativeSurfaceReady()
        }
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        NativeApp.onNativeSurfaceDestroyed()
        NativeSession.onNativeSurfaceUnavailable()
    }
}
