package org.droidsx2.engine

import android.content.Context
import android.hardware.display.DisplayManager
import android.os.Handler
import android.os.Looper
import android.view.SurfaceHolder
import android.view.SurfaceView
import kr.co.iefriends.pcsx2.NativeApp

/** Android-owned presentation surface passed directly to the GS renderer. */
class NativeEmulationSurface(context: Context) : SurfaceView(context), SurfaceHolder.Callback {
    private val displayManager =
        context.getSystemService(Context.DISPLAY_SERVICE) as DisplayManager
    private val mainHandler = Handler(Looper.getMainLooper())
    private var displayListenerRegistered = false

    private val displayListener = object : DisplayManager.DisplayListener {
        override fun onDisplayAdded(displayId: Int) = Unit

        override fun onDisplayRemoved(displayId: Int) = Unit

        override fun onDisplayChanged(displayId: Int) {
            if (display?.displayId == displayId) {
                reportDisplayRefreshRate()
            }
        }
    }

    init {
        holder.addCallback(this)
        isFocusable = true
        isFocusableInTouchMode = true
        keepScreenOn = true
    }

    override fun onAttachedToWindow() {
        super.onAttachedToWindow()
        if (!displayListenerRegistered) {
            displayManager.registerDisplayListener(displayListener, mainHandler)
            displayListenerRegistered = true
        }
        reportDisplayRefreshRate()
    }

    override fun onDetachedFromWindow() {
        if (displayListenerRegistered) {
            displayManager.unregisterDisplayListener(displayListener)
            displayListenerRegistered = false
        }
        NativeApp.setDisplayRefreshRate(0f)
        super.onDetachedFromWindow()
    }

    private fun reportDisplayRefreshRate() {
        val refreshRate = display?.refreshRate ?: 0f
        NativeApp.setDisplayRefreshRate(
            if (refreshRate.isFinite() && refreshRate > 1f) refreshRate else 0f
        )
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        reportDisplayRefreshRate()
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
            reportDisplayRefreshRate()
            NativeApp.onNativeSurfaceChanged(holder.surface, width, height)
            NativeSession.onNativeSurfaceReady()
        }
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        NativeApp.setDisplayRefreshRate(0f)
        NativeApp.onNativeSurfaceDestroyed()
        NativeSession.onNativeSurfaceUnavailable()
    }
}
