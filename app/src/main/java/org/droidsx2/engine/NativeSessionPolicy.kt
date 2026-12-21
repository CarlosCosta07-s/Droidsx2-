package org.droidsx2.engine

import java.io.IOException

/**
 * Small, platform-independent decisions used by the Android VM session.
 */
internal class NativeStartupCancelledException : IOException("Inicialização cancelada.")

internal object NativeSessionPolicy {
    fun isStartupCancellation(error: Throwable): Boolean =
        error is NativeStartupCancelledException

    /**
     * A successful preparation followed by a stop request means the VM must not
     * be launched, but the prepared session must still complete its lifecycle.
     */
    fun shouldFinishCancelledStartup(
        preparationSucceeded: Boolean,
        stopRequested: Boolean
    ): Boolean = preparationSucceeded && stopRequested
}
