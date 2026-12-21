package org.droidsx2.engine

/**
 * Small, platform-independent decisions used by the Android VM session.
 */
internal object NativeSessionPolicy {
    /**
     * A successful preparation followed by a stop request means the VM must not
     * be launched, but the prepared session must still complete its lifecycle.
     */
    fun shouldFinishCancelledStartup(
        preparationSucceeded: Boolean,
        stopRequested: Boolean
    ): Boolean = preparationSucceeded && stopRequested
}
