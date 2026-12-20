package org.droidsx2.engine

import java.io.File
import java.nio.file.Files
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class NativeEmulatorTest {
    @Test
    fun reportsMissingRuntimeWithoutAttemptingToLoadIt() {
        val directory = Files.createTempDirectory("droidsx2-native-missing").toFile()
        try {
            val status = NativeEmulator.inspect(directory)
            assertFalse(status.available)
            assertTrue(status.message.contains("não encontrada"))
        } finally {
            directory.deleteRecursively()
        }
    }

    @Test
    fun reportsPackagedRuntimeAsAvailableWithoutLoadingIt() {
        val directory = Files.createTempDirectory("droidsx2-native-present").toFile()
        try {
            File(directory, System.mapLibraryName("droids2-core")).writeBytes(byteArrayOf(1, 2, 3))
            val status = NativeEmulator.inspect(directory)
            assertTrue(status.available)
            assertTrue(status.message.contains("carregamento adiado"))
        } finally {
            directory.deleteRecursively()
        }
    }

    @Test
    fun doesNotTreatAnEmptyRuntimeFileAsAvailable() {
        val directory = Files.createTempDirectory("droidsx2-native-empty").toFile()
        try {
            File(directory, System.mapLibraryName("droids2-core")).createNewFile()
            assertFalse(NativeEmulator.inspect(directory).available)
        } finally {
            directory.deleteRecursively()
        }
    }
}
