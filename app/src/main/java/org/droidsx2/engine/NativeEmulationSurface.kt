package org.droidsx2.engine

import android.content.Context
import android.view.SurfaceHolder
import android.view.SurfaceView
import kr.co.iefriends.pcsx2.NativeApp

/** Android surface bridge used by the ARMSX2 GS renderer. */
class NativeEmulationSurface(context: Context) : SurfaceView(context), SurfaceHolder.Callback {
    init {
        holder.addCallback(this)
        isFocusable = true
        isFocusableInTouchMode = true
        keepScreenOn = true
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        NativeApp.onNativeSurfaceCreated()
    }

    override fun surfaceChanged(
        holder: SurfaceHolder,
        format: Int,
        width: Int,
        height: Int
    ) {
        if (width <= 0 || height <= 0 || !holder.surface.isValid) return
        val refreshRate = display?.refreshRate?.takeIf { it > 1f } ?: 60f
        NativeApp.setDisplayRefreshRate(refreshRate)
        NativeApp.onNativeSurfaceChanged(holder.surface, width, height)
        NativeSession.onNativeSurfaceReady()
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        NativeApp.onNativeSurfaceDestroyed()
        NativeSession.onNativeSurfaceUnavailable()
    }
}
