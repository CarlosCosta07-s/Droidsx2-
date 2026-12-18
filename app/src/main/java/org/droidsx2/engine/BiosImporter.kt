package org.droidsx2.engine

import android.content.ContentResolver
import android.net.Uri
import java.io.BufferedInputStream
import java.io.BufferedOutputStream
import java.io.File
import java.io.FilterInputStream
import java.io.IOException
import java.io.InputStream
import java.nio.file.Files
import java.nio.file.StandardCopyOption
import java.util.Locale
import java.util.zip.ZipException
import java.util.zip.ZipInputStream

internal data class BiosImportResult(
    val file: File,
    val extractedFromZip: Boolean,
    val sourceEntryName: String?
)

private data class BiosImportSource(
    val extractedFromZip: Boolean,
    val entryName: String?
)

/** Safe importer for raw BIOS files and ZIP archives containing one BIOS image. */
internal object BiosImporter {
    const val MIN_BIOS_BYTES = 4L * 1024L * 1024L
    const val MAX_BIOS_BYTES = 8L * 1024L * 1024L

    private const val MAX_ARCHIVE_BYTES = 64L * 1024L * 1024L
    private const val MAX_ARCHIVE_EXPANDED_BYTES = 32L * 1024L * 1024L
    private const val MAX_ENTRY_EXPANDED_BYTES = 16L * 1024L * 1024L
    private const val MAX_ARCHIVE_ENTRIES = 128
    private const val BUFFER_SIZE = 32 * 1024

    fun importFromUri(
        resolver: ContentResolver,
        uri: Uri,
        biosDirectory: File
    ): BiosImportResult {
        val input = resolver.openInputStream(uri)
            ?: throw IOException("O seletor de arquivos não conseguiu abrir o documento.")
        return importStream(input, biosDirectory)
    }

    /** Visible to local JVM tests so ZIP handling can be tested without an Android device. */
    fun importStream(source: InputStream, biosDirectory: File): BiosImportResult {
        if (!biosDirectory.exists() && !biosDirectory.mkdirs()) {
            source.close()
            throw IOException("Não foi possível criar a pasta privada da BIOS.")
        }

        val stagedFile = File(biosDirectory, ".bios.bin.importing")
        val candidateFile = File(biosDirectory, ".bios.candidate.importing")
        val targetFile = File(biosDirectory, "bios.bin")
        stagedFile.delete()
        candidateFile.delete()

        try {
            val sourceInfo = BufferedInputStream(source).use { input ->
                input.mark(4)
                val signature = ByteArray(4)
                var signatureBytes = 0
                while (signatureBytes < signature.size) {
                    val count = input.read(signature, signatureBytes, signature.size - signatureBytes)
                    if (count < 0) break
                    signatureBytes += count
                }
                input.reset()

                if (isZipSignature(signature, signatureBytes)) {
                    BiosImportSource(
                        extractedFromZip = true,
                        entryName = extractSingleBiosEntry(input, stagedFile, candidateFile)
                    )
                } else {
                    copyRawBios(input, stagedFile)
                    BiosImportSource(extractedFromZip = false, entryName = null)
                }
            }

            try {
                Files.move(
                    stagedFile.toPath(),
                    targetFile.toPath(),
                    StandardCopyOption.REPLACE_EXISTING
                )
            } catch (error: IOException) {
                throw IOException("Não foi possível finalizar a cópia da BIOS.", error)
            }

            return BiosImportResult(targetFile, sourceInfo.extractedFromZip, sourceInfo.entryName)
        } finally {
            stagedFile.delete()
            candidateFile.delete()
        }
    }

    /** Rejects ZIP files accidentally copied as bios.bin by older app builds. */
    fun isRawBiosFile(file: File): Boolean {
        if (!file.isFile || file.length() !in MIN_BIOS_BYTES..MAX_BIOS_BYTES) return false
        return runCatching {
            BufferedInputStream(file.inputStream()).use { input ->
                val signature = ByteArray(4)
                var count = 0
                while (count < signature.size) {
                    val read = input.read(signature, count, signature.size - count)
                    if (read < 0) break
                    count += read
                }
                !isZipSignature(signature, count)
            }
        }.getOrDefault(false)
    }

    private fun copyRawBios(input: InputStream, destination: File) {
        var copiedBytes = 0L
        BufferedOutputStream(destination.outputStream()).use { output ->
            val buffer = ByteArray(BUFFER_SIZE)
            while (true) {
                val count = input.read(buffer)
                if (count < 0) break
                if (count == 0) continue
                copiedBytes += count
                if (copiedBytes > MAX_BIOS_BYTES) {
                    throw IOException("A imagem binária excede o limite de 8 MiB.")
                }
                output.write(buffer, 0, count)
            }
        }

        if (copiedBytes !in MIN_BIOS_BYTES..MAX_BIOS_BYTES) {
            throw IOException(
                "BIOS inválida: a imagem binária precisa ter entre 4 MiB e 8 MiB. " +
                    "Também é possível selecionar o ZIP original."
            )
        }
    }

    private fun extractSingleBiosEntry(
        input: InputStream,
        stagedFile: File,
        candidateFile: File
    ): String {
        var entryCount = 0
        var totalExpandedBytes = 0L
        var matchingCandidates = 0
        var selectedEntryName: String? = null

        try {
            ZipInputStream(BoundedInputStream(input, MAX_ARCHIVE_BYTES)).use { zip ->
                while (true) {
                    val entry = zip.nextEntry ?: break
                    entryCount += 1
                    if (entryCount > MAX_ARCHIVE_ENTRIES) {
                        throw IOException("O ZIP contém entradas demais para importar uma BIOS.")
                    }
                    if (entry.isDirectory) {
                        zip.closeEntry()
                        continue
                    }
                    if (entry.size > MAX_ENTRY_EXPANDED_BYTES) {
                        throw IOException("O ZIP contém um arquivo interno grande demais.")
                    }

                    val isBiosCandidate = hasBiosExtension(entry.name)
                    candidateFile.delete()
                    var entryExpandedBytes = 0L
                    val candidateOutput = if (isBiosCandidate) {
                        BufferedOutputStream(candidateFile.outputStream())
                    } else {
                        null
                    }

                    try {
                        val buffer = ByteArray(BUFFER_SIZE)
                        while (true) {
                            val count = zip.read(buffer)
                            if (count < 0) break
                            if (count == 0) continue

                            entryExpandedBytes += count
                            totalExpandedBytes += count
                            if (entryExpandedBytes > MAX_ENTRY_EXPANDED_BYTES ||
                                totalExpandedBytes > MAX_ARCHIVE_EXPANDED_BYTES
                            ) {
                                throw IOException(
                                    "O conteúdo descompactado do ZIP excede o limite seguro."
                                )
                            }

                            if (candidateOutput != null && entryExpandedBytes <= MAX_BIOS_BYTES) {
                                candidateOutput.write(buffer, 0, count)
                            }
                        }
                    } finally {
                        candidateOutput?.close()
                    }

                    zip.closeEntry()

                    if (isBiosCandidate &&
                        entryExpandedBytes in MIN_BIOS_BYTES..MAX_BIOS_BYTES
                    ) {
                        matchingCandidates += 1
                        if (matchingCandidates > 1) {
                            throw IOException(
                                "O ZIP contém mais de uma BIOS possível. " +
                                    "Mantenha apenas uma imagem .bin, .rom ou .bios."
                            )
                        }
                        Files.copy(
                            candidateFile.toPath(),
                            stagedFile.toPath(),
                            StandardCopyOption.REPLACE_EXISTING
                        )
                        selectedEntryName = entry.name
                            .substringAfterLast('/')
                            .filterNot { it.isISOControl() }
                            .take(80)
                    }

                    candidateFile.delete()
                }
            }
        } catch (error: ZipException) {
            throw IOException("O arquivo ZIP está inválido ou danificado.", error)
        }

        if (entryCount == 0) {
            throw IOException("O ZIP está vazio ou não contém arquivos reconhecíveis.")
        }

        return selectedEntryName ?: throw IOException(
            "Não encontrei uma BIOS no ZIP. Ele precisa conter um único arquivo " +
                ".bin, .rom ou .bios com tamanho entre 4 MiB e 8 MiB."
        )
    }

    private fun hasBiosExtension(entryName: String): Boolean {
        val name = entryName.substringAfterLast('/').lowercase(Locale.ROOT)
        return name.endsWith(".bin") || name.endsWith(".rom") || name.endsWith(".bios")
    }

    private fun isZipSignature(signature: ByteArray, length: Int): Boolean {
        if (length < 4 || signature[0] != 'P'.code.toByte() ||
            signature[1] != 'K'.code.toByte()
        ) return false

        return (signature[2] == 3.toByte() && signature[3] == 4.toByte()) ||
            (signature[2] == 5.toByte() && signature[3] == 6.toByte()) ||
            (signature[2] == 7.toByte() && signature[3] == 8.toByte())
    }

    private class BoundedInputStream(
        input: InputStream,
        private val maximumBytes: Long
    ) : FilterInputStream(input) {
        private var bytesRead = 0L

        override fun read(): Int {
            val value = super.read()
            if (value >= 0) account(1)
            return value
        }

        override fun read(buffer: ByteArray, offset: Int, length: Int): Int {
            val count = super.read(buffer, offset, length)
            if (count > 0) account(count)
            return count
        }

        private fun account(count: Int) {
            if (bytesRead > maximumBytes - count) {
                throw IOException("O arquivo ZIP compactado excede o limite seguro de 64 MiB.")
            }
            bytesRead += count
        }
    }
}
