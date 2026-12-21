package org.droidsx2.engine

import java.io.File
import java.nio.file.Files
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class NativeEmulatorTest {
    @Test
    fun reportsMissingRuntimeWhenNoInstalledLocationContainsIt() {
        val directory = Files.createTempDirectory("droidsx2-native-missing").toFile()
        try {
            val status = NativeEmulator.inspect(
                nativeLibraryDirectory = directory,
                apkFiles = emptyList(),
                supportedAbis = listOf("arm64-v8a")
            )
            assertFalse(status.available)
            assertTrue(status.message.contains("não encontrada"))
        } finally {
            directory.deleteRecursively()
        }
    }

    @Test
    fun detectsRuntimeExtractedIntoNativeLibraryDirectory() {
        val directory = Files.createTempDirectory("droidsx2-native-extracted").toFile()
        try {
            File(directory, System.mapLibraryName("droids2-core")).writeBytes(byteArrayOf(1, 2, 3))
            val status = NativeEmulator.inspect(
                nativeLibraryDirectory = directory,
                apkFiles = emptyList(),
                supportedAbis = listOf("arm64-v8a")
            )
            assertTrue(status.available)
        } finally {
            directory.deleteRecursively()
        }
    }

    @Test
    fun detectsRuntimePackagedInsideApkWhenItIsNotExtracted() {
        val directory = Files.createTempDirectory("droidsx2-native-apk").toFile()
        try {
            val apk = File(directory, "base.apk")
            ZipOutputStream(apk.outputStream()).use { zip ->
                zip.putNextEntry(ZipEntry("lib/arm64-v8a/${System.mapLibraryName("droids2-core")}"))
                zip.write(byteArrayOf(1, 2, 3))
                zip.closeEntry()
            }

            val status = NativeEmulator.inspect(
                nativeLibraryDirectory = File(directory, "lib"),
                apkFiles = listOf(apk),
                supportedAbis = listOf("arm64-v8a")
            )
            assertTrue(status.available)
            assertTrue(status.message.contains("arm64-v8a"))
        } finally {
            directory.deleteRecursively()
        }
    }

    @Test
    fun ignoresApkLibrariesForUnsupportedAbis() {
        val directory = Files.createTempDirectory("droidsx2-native-abi").toFile()
        try {
            val apk = File(directory, "base.apk")
            ZipOutputStream(apk.outputStream()).use { zip ->
                zip.putNextEntry(ZipEntry("lib/arm64-v8a/${System.mapLibraryName("droids2-core")}"))
                zip.write(byteArrayOf(1, 2, 3))
                zip.closeEntry()
            }

            val status = NativeEmulator.inspect(
                nativeLibraryDirectory = File(directory, "lib"),
                apkFiles = listOf(apk),
                supportedAbis = listOf("armeabi-v7a")
            )
            assertFalse(status.available)
        } finally {
            directory.deleteRecursively()
        }
    }
}
