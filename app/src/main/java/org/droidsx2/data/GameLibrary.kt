package org.droidsx2.data

import android.content.Context
import android.net.Uri
import android.provider.OpenableColumns
import org.json.JSONArray
import org.json.JSONObject

/** Um jogo da biblioteca. A imagem continua no local escolhido pelo usuário. */
data class GameEntry(val uri: String, val title: String, val fileName: String)

/**
 * Biblioteca simples persistida em SharedPreferences (JSON). Guarda apenas o URI
 * persistente da imagem e um título derivado do nome do arquivo.
 */
class GameLibrary(context: Context) {
    private val prefs = context.applicationContext
        .getSharedPreferences("droidsx2", Context.MODE_PRIVATE)

    fun load(): List<GameEntry> {
        val raw = prefs.getString(KEY, null) ?: return emptyList()
        return runCatching {
            val array = JSONArray(raw)
            List(array.length()) { i ->
                val o = array.getJSONObject(i)
                GameEntry(
                    uri = o.getString("uri"),
                    title = o.getString("title"),
                    fileName = o.optString("fileName", "")
                )
            }
        }.getOrDefault(emptyList())
    }

    fun save(games: List<GameEntry>) {
        val array = JSONArray()
        games.forEach {
            array.put(
                JSONObject()
                    .put("uri", it.uri)
                    .put("title", it.title)
                    .put("fileName", it.fileName)
            )
        }
        prefs.edit().putString(KEY, array.toString()).apply()
    }

    companion object {
        private const val KEY = "game_library"
        private val knownExtensions = setOf("iso", "bin", "chd", "cso", "zso", "gz", "img", "mdf", "nrg", "cue", "zip")

        fun displayName(context: Context, uri: Uri): String {
            val fromProvider = runCatching {
                context.contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)
                    ?.use { c -> if (c.moveToFirst()) c.getString(0) else null }
            }.getOrNull()
            return fromProvider ?: uri.lastPathSegment?.substringAfterLast('/') ?: "jogo"
        }

        /** "Final_Fantasy_X.iso" -> "Final Fantasy X". */
        fun titleFrom(fileName: String): String {
            val ext = fileName.substringAfterLast('.', "").lowercase()
            val base = if (ext in knownExtensions) fileName.substringBeforeLast('.') else fileName
            return base.replace('_', ' ').replace(Regex("\\s+"), " ").trim().ifEmpty { "Jogo sem nome" }
        }

        fun extensionLabel(fileName: String): String {
            val ext = fileName.substringAfterLast('.', "")
            return if (ext.isBlank()) "IMAGEM" else ext.uppercase()
        }
    }
}
