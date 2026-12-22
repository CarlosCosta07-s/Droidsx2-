package org.droidsx2.engine

/** Policies for Android performance requests that must never override device support. */
internal object AndroidPerformancePolicy {
    fun shouldEnableSustainedMode(
        sessionRunning: Boolean,
        userEnabled: Boolean,
        deviceSupported: Boolean
    ): Boolean = sessionRunning && userEnabled && deviceSupported
}
