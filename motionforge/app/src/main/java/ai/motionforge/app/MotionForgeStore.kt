package ai.motionforge.app

import android.content.Context
import android.net.Uri
import android.provider.OpenableColumns
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.io.IOException
import java.util.UUID

data class MotionProject(
    val id: String = UUID.randomUUID().toString(),
    val title: String,
    val imagePath: String?,
    val videoPath: String?,
    val resultPath: String?,
    val sourceUrl: String,
    val mode: String,
    val quality: String,
    val status: String,
    val updatedAt: Long = System.currentTimeMillis()
)

data class MotionTemplate(
    val id: String,
    val title: String,
    val filePath: String,
    val addedAt: Long
)

class MotionForgeStore(context: Context) {
    private val app = context.applicationContext
    private val prefs = app.getSharedPreferences("motionforge_store_v2", Context.MODE_PRIVATE)
    private val root = File(app.filesDir, "motionforge").apply { mkdirs() }
    private val imports = File(root, "imports").apply { mkdirs() }
    private val results = File(root, "results").apply { mkdirs() }

    fun importMedia(uri: Uri, prefix: String): File {
        val displayName = app.contentResolver.query(
            uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null
        )?.use { cursor ->
            if (cursor.moveToFirst()) cursor.getString(0) else null
        }.orEmpty()
        val ext = displayName.substringAfterLast('.', "").lowercase().takeIf {
            it.matches(Regex("[a-z0-9]{1,8}"))
        } ?: when (app.contentResolver.getType(uri)) {
            "image/png" -> "png"
            "image/webp" -> "webp"
            "image/bmp" -> "bmp"
            "video/quicktime" -> "mov"
            else -> if (prefix == "character" || prefix == "overlay") "jpg" else "mp4"
        }
        // Allow high-resolution source images; they are normalized locally before upload.
        // Keep finite file-size caps to avoid exhausting device storage or memory.
        val maxBytes = if (prefix == "character" || prefix == "overlay") {
            50L * 1024L * 1024L
        } else {
            200L * 1024L * 1024L
        }
        val limitMessage = if (prefix == "character" || prefix == "overlay") {
            "Image files must be smaller than 50 MB."
        } else {
            "Reference videos must be smaller than 200 MB."
        }
        val target = File(imports, UUID.randomUUID().toString() + "-" + prefix + "." + ext)
        val input = app.contentResolver.openInputStream(uri)
            ?: throw IOException("Android could not open the selected file")
        try {
            input.use { source ->
                target.outputStream().use { sink ->
                    val buffer = ByteArray(64 * 1024)
                    var copied = 0L
                    while (true) {
                        val count = source.read(buffer)
                        if (count < 0) break
                        if (copied + count >= maxBytes) throw IOException(limitMessage)
                        sink.write(buffer, 0, count)
                        copied += count
                    }
                }
            }
        } catch (e: Exception) {
            target.delete()
            throw e
        }
        if (target.length() == 0L) {
            target.delete()
            throw IOException("The selected file is empty")
        }
        return target
    }

    fun newResultFile(label: String = "generated"): File =
        File(results, System.currentTimeMillis().toString() + "-" + UUID.randomUUID().toString() + "-" + label + ".mp4")

    fun projects(): List<MotionProject> {
        val array = try { JSONArray(prefs.getString("projects", "[]")) } catch (_: Exception) { JSONArray() }
        return buildList {
            for (i in 0 until array.length()) {
                val item = array.optJSONObject(i) ?: continue
                add(
                    MotionProject(
                        id = item.optString("id"),
                        title = item.optString("title", "Motion project"),
                        imagePath = item.optString("imagePath").takeUnless { it.isBlank() || it == "null" },
                        videoPath = item.optString("videoPath").takeUnless { it.isBlank() || it == "null" },
                        resultPath = item.optString("resultPath").takeUnless { it.isBlank() || it == "null" },
                        sourceUrl = item.optString("sourceUrl"),
                        mode = item.optString("mode", "wan2.2-animate-move"),
                        quality = item.optString("quality", "wan-std"),
                        status = item.optString("status", "Draft"),
                        updatedAt = item.optLong("updatedAt", 0L)
                    )
                )
            }
        }.sortedByDescending { it.updatedAt }
    }

    fun saveProject(project: MotionProject) {
        val existing = projects().filterNot { it.id == project.id }.toMutableList()
        existing.add(0, project.copy(updatedAt = System.currentTimeMillis()))
        val array = JSONArray()
        existing.take(100).forEach { item ->
            array.put(
                JSONObject()
                    .put("id", item.id)
                    .put("title", item.title)
                    .put("imagePath", item.imagePath)
                    .put("videoPath", item.videoPath)
                    .put("resultPath", item.resultPath)
                    .put("sourceUrl", item.sourceUrl)
                    .put("mode", item.mode)
                    .put("quality", item.quality)
                    .put("status", item.status)
                    .put("updatedAt", item.updatedAt)
            )
        }
        prefs.edit().putString("projects", array.toString()).apply()
    }

    fun deleteProject(id: String) {
        val remaining = projects().filterNot { it.id == id }
        val array = JSONArray()
        remaining.forEach { item ->
            array.put(
                JSONObject()
                    .put("id", item.id).put("title", item.title)
                    .put("imagePath", item.imagePath).put("videoPath", item.videoPath)
                    .put("resultPath", item.resultPath).put("sourceUrl", item.sourceUrl)
                    .put("mode", item.mode).put("quality", item.quality)
                    .put("status", item.status).put("updatedAt", item.updatedAt)
            )
        }
        prefs.edit().putString("projects", array.toString()).apply()
    }

    fun templates(): List<MotionTemplate> {
        val array = try { JSONArray(prefs.getString("templates", "[]")) } catch (_: Exception) { JSONArray() }
        return buildList {
            for (i in 0 until array.length()) {
                val item = array.optJSONObject(i) ?: continue
                val path = item.optString("filePath")
                if (path.isNotBlank() && File(path).isFile) {
                    add(
                        MotionTemplate(
                            id = item.optString("id"),
                            title = item.optString("title", "Motion clip"),
                            filePath = path,
                            addedAt = item.optLong("addedAt")
                        )
                    )
                }
            }
        }.sortedByDescending { it.addedAt }
    }

    fun saveTemplate(title: String, file: File) {
        val items = templates().filterNot { it.filePath == file.absolutePath }.toMutableList()
        items.add(0, MotionTemplate(UUID.randomUUID().toString(), title, file.absolutePath, System.currentTimeMillis()))
        val array = JSONArray()
        items.take(50).forEach {
            array.put(
                JSONObject().put("id", it.id).put("title", it.title)
                    .put("filePath", it.filePath).put("addedAt", it.addedAt)
            )
        }
        prefs.edit().putString("templates", array.toString()).apply()
    }

    fun endpoint(): String = prefs.getString(
        "endpoint", "https://ia7cast-wan22-animate.hf.space"
    ) ?: "https://ia7cast-wan22-animate.hf.space"

    fun saveEndpoint(value: String) {
        prefs.edit().putString("endpoint", value).apply()
    }

    fun loadStudioState(projectId: String): MotionForgeStudioState =
        decodeStudioState(prefs.getString("studio_" + projectId, null))

    fun saveStudioState(projectId: String, state: MotionForgeStudioState) {
        prefs.edit().putString("studio_" + projectId, encodeStudioState(state)).apply()
    }
}
