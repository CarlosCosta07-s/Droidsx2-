package org.droidsx2.engine

import java.io.ByteArrayInputStream
import java.io.ByteArrayOutputStream
import java.io.IOException
import java.nio.file.Files
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class BiosImporterTest {
    private val temporaryDirectory = Files.createTempDirectory("droidsx2-bios-test").toFile()

    @After
    fun cleanUp() {
        temporaryDirectory.deleteRecursively()
    }

    @Test
    fun importsRawBiosImage() {
        val imported = BiosImporter.importStream(
            ByteArrayInputStream(biosBytes()),
            temporaryDirectory
        )

        assertFalse(imported.extractedFromZip)
        assertTrue(imported.sourceEntryName == null)
        assertEquals(BiosImporter.MIN_BIOS_BYTES, imported.file.length())
        assertTrue(BiosImporter.isRawBiosFile(imported.file))
    }

    @Test
    fun extractsUniqueBiosFromZipAndIgnoresEntryPath() {
        val archive = zipOf(
            "manual/readme.txt" to "metadata".toByteArray(),
            "firmware/ps2-0200a-20040614-100909.bin" to biosBytes()
        )

        val imported = BiosImporter.importStream(ByteArrayInputStream(archive), temporaryDirectory)

        assertTrue(imported.extractedFromZip)
        assertEquals("ps2-0200a-20040614-100909.bin", imported.sourceEntryName)
        assertEquals(BiosImporter.MIN_BIOS_BYTES, imported.file.length())
        assertTrue(BiosImporter.isRawBiosFile(imported.file))
    }

    @Test
    fun rejectsZipWithoutBiosCandidate() {
        val archive = zipOf("readme.txt" to "not a BIOS".toByteArray())
        val failure = runCatching {
            BiosImporter.importStream(ByteArrayInputStream(archive), temporaryDirectory)
        }.exceptionOrNull()

        assertTrue(failure is IOException)
        assertTrue(failure?.message?.contains("Não encontrei uma BIOS") == true)
    }

    @Test
    fun rejectsZipWithMultipleBiosCandidates() {
        val archive = zipOf(
            "first.bin" to biosBytes(),
            "second.rom" to biosBytes()
        )
        val failure = runCatching {
            BiosImporter.importStream(ByteArrayInputStream(archive), temporaryDirectory)
        }.exceptionOrNull()

        assertTrue(failure is IOException)
        assertTrue(failure?.message?.contains("mais de uma BIOS") == true)
    }

    private fun biosBytes(): ByteArray =
        ByteArray(BiosImporter.MIN_BIOS_BYTES.toInt()).also { it[0] = 0x5A }

    private fun zipOf(vararg entries: Pair<String, ByteArray>): ByteArray {
        val bytes = ByteArrayOutputStream()
        ZipOutputStream(bytes).use { zip ->
            entries.forEach { (name, content) ->
                zip.putNextEntry(ZipEntry(name))
                zip.write(content)
                zip.closeEntry()
            }
        }
        return bytes.toByteArray()
    }
}
