package org.droidsx2.engine

/** Policies for Android performance requests that must never override device support. */
internal object AndroidPerformancePolicy {
    /**
     * Sustained mode is opt-in and only requested for an active foreground session.
     * It is suspended at severe thermal status or when Android cannot provide a
     * reliable thermal status reading.
     */
    fun shouldEnableSustainedMode(
        sessionRunning: Boolean,
        activityResumed: Boolean,
        userEnabled: Boolean,
        deviceSupported: Boolean,
        thermalStatus: Int?,
        severeThermalStatus: Int
    ): Boolean =
        sessionRunning &&
            activityResumed &&
            userEnabled &&
            deviceSupported &&
            thermalStatus != null &&
            thermalStatus < severeThermalStatus
}
