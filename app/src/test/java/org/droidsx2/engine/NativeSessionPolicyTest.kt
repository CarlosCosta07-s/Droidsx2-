package org.droidsx2.engine

import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class NativeSessionPolicyTest {
    @Test
    fun successfulPreparationWithStopRequestCompletesWithoutLaunchingVm() {
        assertTrue(
            NativeSessionPolicy.shouldFinishCancelledStartup(
                preparationSucceeded = true,
                stopRequested = true
            )
        )
    }

    @Test
    fun successfulPreparationWithoutStopRequestContinuesToVm() {
        assertFalse(
            NativeSessionPolicy.shouldFinishCancelledStartup(
                preparationSucceeded = true,
                stopRequested = false
            )
        )
    }

    @Test
    fun failedPreparationUsesFailurePathInsteadOfCancellationPath() {
        assertFalse(
            NativeSessionPolicy.shouldFinishCancelledStartup(
                preparationSucceeded = false,
                stopRequested = true
            )
        )
    }

    @Test
    fun explicitStartupCancellationIsNotReportedAsAnInitializationFailure() {
        assertTrue(NativeSessionPolicy.isStartupCancellation(NativeStartupCancelledException()))
    }

    @Test
    fun realStartupFailuresAreNotMisclassifiedAsCancellation() {
        assertFalse(NativeSessionPolicy.isStartupCancellation(IllegalStateException("surface failed")))
    }
}
