package ai.motionforge.app

import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.provider.OpenableColumns
import android.widget.VideoView
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.core.content.FileProvider
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import okhttp3.*
import okhttp3.MediaType.Companion.toMediaType
import okhttp3.RequestBody.Companion.toRequestBody
import okhttp3.RequestBody.Companion.asRequestBody
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.io.IOException
import java.util.concurrent.TimeUnit

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { MotionForgeScreen() }
    }
}

private val Ink = Color(0xFF0B0D12)
private val Panel = Color(0xFF171B24)
private val Accent = Color(0xFF9B8CFF)

@Composable
private fun MotionForgeScreen() {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    var imageUri by remember { mutableStateOf<Uri?>(null) }
    var videoUri by remember { mutableStateOf<Uri?>(null) }
    var mode by remember { mutableStateOf("wan2.2-animate-move") }
    var quality by remember { mutableStateOf("wan-std") }
    var busy by remember { mutableStateOf(false) }
    var status by remember { mutableStateOf("Ready · free community demo") }
    var output by remember { mutableStateOf<Uri?>(null) }
    val imagePicker = rememberLauncherForActivityResult(ActivityResultContracts.GetContent()) { imageUri = it; output = null }
    val videoPicker = rememberLauncherForActivityResult(ActivityResultContracts.GetContent()) { videoUri = it; output = null }

    MaterialTheme(colorScheme = darkColorScheme(background = Ink, surface = Panel, primary = Accent, onBackground = Color.White, onSurface = Color.White)) {
        Column(Modifier.fillMaxSize().background(Ink).verticalScroll(rememberScrollState()).padding(20.dp)) {
            Text("MOTIONFORGE", color = Accent, fontSize = 13.sp)
            Text("Make a still move.", color = Color.White, fontSize = 30.sp)
            Text("Wan 2.2 Animate · community-hosted cloud inference", color = Color.LightGray, fontSize = 13.sp)
            Spacer(Modifier.height(22.dp))
            MediaCard("CHARACTER IMAGE", imageUri?.let { displayName(context, it) } ?: "Choose a JPG / PNG image") { imagePicker.launch("image/*") }
            Spacer(Modifier.height(12.dp))
            MediaCard("MOTION VIDEO", videoUri?.let { displayName(context, it) } ?: "Choose an MP4 / MOV / AVI video") { videoPicker.launch("video/*") }
            Spacer(Modifier.height(20.dp))
            Text("GENERATION MODE", color = Color.LightGray, fontSize = 12.sp)
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                FilterChip(selected = mode.endsWith("move"), onClick = { mode = "wan2.2-animate-move" }, label = { Text("Move") })
                FilterChip(selected = mode.endsWith("mix"), onClick = { mode = "wan2.2-animate-mix" }, label = { Text("Mix") })
            }
            Spacer(Modifier.height(12.dp))
            Text("QUALITY", color = Color.LightGray, fontSize = 12.sp)
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                FilterChip(selected = quality == "wan-std", onClick = { quality = "wan-std" }, label = { Text("Standard · 15 fps") })
                FilterChip(selected = quality == "wan-pro", onClick = { quality = "wan-pro" }, label = { Text("Pro · 25 fps") })
            }
            Spacer(Modifier.height(18.dp))
            Button(enabled = !busy && imageUri != null && videoUri != null, onClick = {
                busy = true; output = null; status = "Preparing media…"
                val selectedImage = imageUri!!
                val selectedVideo = videoUri!!
                scope.launch {
                    try {
                        output = withContext(Dispatchers.IO) {
                            WanSpaceClient(context).generate(selectedImage, selectedVideo, mode, quality) { message -> status = message }
                        }
                        status = "Generation complete · MP4 ready"
                    } catch (e: Exception) {
                        status = "Generation failed: ${e.message ?: "unknown error"}. Try the browser demo."
                    } finally { busy = false }
                }
            }, modifier = Modifier.fillMaxWidth().height(54.dp), shape = RoundedCornerShape(14.dp)) {
                Text(if (busy) "GENERATING…" else "GENERATE VIDEO")
            }
            Spacer(Modifier.height(12.dp))
            Text(status, color = if (status.startsWith("Generation failed")) Color(0xFFFF9B9B) else Color.LightGray, fontSize = 13.sp)
            if (busy) { Spacer(Modifier.height(8.dp)); LinearProgressIndicator(Modifier.fillMaxWidth()) }
            output?.let { uri ->
                Spacer(Modifier.height(18.dp))
                Text("YOUR RESULT", color = Accent)
                Spacer(Modifier.height(8.dp))
                AndroidView(factory = { VideoView(it).apply { setVideoURI(uri); setOnPreparedListener { player -> player.isLooping = true; start() } } }, modifier = Modifier.fillMaxWidth().height(230.dp))
                OutlinedButton(onClick = {
                    val shareUri = uri
                    val share = Intent(Intent.ACTION_SEND).apply { type = "video/mp4"; putExtra(Intent.EXTRA_STREAM, shareUri); addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION) }
                    context.startActivity(Intent.createChooser(share, "Share generated video"))
                }) { Text("Share MP4") }
            }
            Spacer(Modifier.height(20.dp))
            Text("FREE-TIER NOTES", color = Accent, fontSize = 12.sp)
            Text("This is a public community Space. Queue, uptime and capacity are controlled by its operator; free access is not guaranteed. No paid API, billing or paid fallback is included. Your media is uploaded to a third party. Only upload media you have permission to use.", color = Color.LightGray, fontSize = 12.sp)
            TextButton(onClick = { context.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse("https://huggingface.co/spaces/IA7Cast/Wan2.2-Animate"))) }) { Text("Open provider demo") }
        }
    }
}

@Composable
private fun MediaCard(title: String, subtitle: String, onClick: () -> Unit) {
    Card(onClick = onClick, colors = CardDefaults.cardColors(containerColor = Panel), shape = RoundedCornerShape(16.dp), modifier = Modifier.fillMaxWidth()) {
        Column(Modifier.padding(18.dp)) {
            Text(title, color = Accent, fontSize = 11.sp)
            Spacer(Modifier.height(8.dp))
            Text(subtitle, color = Color.White, fontSize = 15.sp)
            Text("TAP TO SELECT", color = Color.Gray, fontSize = 10.sp)
        }
    }
}

private fun displayName(context: Context, uri: Uri): String =
    context.contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use {
        if (it.moveToFirst()) it.getString(0) else "Selected file"
    } ?: "Selected file"

private class WanSpaceClient(private val context: Context) {
    private val host = "https://ia7cast-wan22-animate.hf.space"
    private val client = OkHttpClient.Builder().connectTimeout(60, TimeUnit.SECONDS)
        .readTimeout(25, TimeUnit.MINUTES).callTimeout(30, TimeUnit.MINUTES).build()

    fun generate(image: Uri, video: Uri, mode: String, quality: String, onStatus: (String) -> Unit): Uri {
        val imageFile = copyToCache(image, "character", ".img")
        val videoFile = copyToCache(video, "motion", ".video")
        try {
            onStatus("Uploading character image…")
            val imagePath = upload(imageFile, "image/*")
            onStatus("Uploading reference video…")
            val videoPath = upload(videoFile, "video/*")
            onStatus("Submitting to free cloud queue…")
            val payload = JSONObject().put("data", JSONArray().put(fileData(imagePath)).put(fileData(videoPath)).put(mode).put(quality))
            val submit = Request.Builder().url("$host/gradio_api/call/predict")
                .post(payload.toString().toRequestBody("application/json".toMediaType())).build()
            val eventId = JSONObject(execute(submit)).optString("event_id")
            if (eventId.isBlank()) throw IOException("Provider returned no queue event ID")
            onStatus("Queued · waiting for cloud inference…")
            val stream = client.newCall(Request.Builder().url("$host/gradio_api/call/predict/$eventId").build()).execute()
            if (!stream.isSuccessful) { stream.close(); throw IOException("Queue HTTP ${stream.code}") }
            var resultJson: String? = null
            stream.use { response ->
                val reader = response.body?.charStream()?.buffered() ?: throw IOException("Empty queue response")
                while (true) {
                    val line = reader.readLine() ?: break
                    if (line.startsWith("event:")) onStatus("Cloud: ${line.substringAfter(':').trim()}")
                    if (line.startsWith("data:")) {
                        val data = line.substringAfter(':').trim()
                        if (data.startsWith("[")) resultJson = data
                        if (data == "[DONE]") break
                    }
                }
            }
            val result = resultJson ?: throw IOException("Queue ended without a result")
            val outputUrl = findUrl(JSONArray(result)) ?: throw IOException("No output video URL in provider response")
            onStatus("Downloading generated MP4…")
            val response = client.newCall(Request.Builder().url(outputUrl).build()).execute()
            if (!response.isSuccessful) { response.close(); throw IOException("Download HTTP ${response.code}") }
            val out = File(context.cacheDir, "motionforge-${System.currentTimeMillis()}.mp4")
            response.use { res ->
                val body = res.body ?: throw IOException("Empty video response")
                if (body.contentLength() > 512L * 1024 * 1024) throw IOException("Output exceeds 512 MB")
                body.byteStream().use { input -> out.outputStream().use { output -> input.copyTo(output) } }
            }
            val header = ByteArray(12)
            val count = out.inputStream().use { it.read(header) }
            if (out.length() < 1024 || count < 8 || String(header, 4, 4, Charsets.US_ASCII) != "ftyp") {
                out.delete(); throw IOException("Downloaded result is not a valid MP4")
            }
            return FileProvider.getUriForFile(context, "${context.packageName}.files", out)
        } finally { imageFile.delete(); videoFile.delete() }
    }

    private fun upload(file: File, mime: String): String {
        val body = MultipartBody.Builder().setType(MultipartBody.FORM)
            .addFormDataPart("files", file.name, file.asRequestBody(mime.toMediaType())).build()
        val paths = JSONArray(execute(Request.Builder().url("$host/gradio_api/upload").post(body).build()))
        if (paths.length() == 0) throw IOException("Upload returned no file path")
        return paths.getString(0)
    }
    private fun fileData(path: String) = JSONObject().put("path", path).put("meta", JSONObject().put("_type", "gradio.FileData"))
    private fun findUrl(value: Any?): String? {
        when (value) {
            is JSONObject -> {
                for (key in listOf("url", "path")) {
                    val candidate = value.optString(key)
                    if (candidate.startsWith("https://")) return candidate
                    if (key == "path" && candidate.startsWith("/")) return "$host$candidate"
                }
                val keys = value.keys()
                while (keys.hasNext()) findUrl(value.opt(keys.next()))?.let { return it }
            }
            is JSONArray -> for (i in 0 until value.length()) findUrl(value.opt(i))?.let { return it }
            is String -> if (value.startsWith("https://") && (value.contains(".mp4") || value.contains("download"))) return value
        }
        return null
    }
    private fun execute(request: Request): String {
        client.newCall(request).execute().use { response ->
            if (!response.isSuccessful) throw IOException("Provider HTTP ${response.code}: ${response.body?.string()?.take(250)}")
            return response.body?.string() ?: throw IOException("Empty provider response")
        }
    }
    private fun copyToCache(uri: Uri, prefix: String, suffix: String): File {
        val out = File(context.cacheDir, "$prefix-${System.currentTimeMillis()}$suffix")
        val input = context.contentResolver.openInputStream(uri) ?: throw IOException("Cannot read selected media")
        input.use { source -> out.outputStream().use { sink -> source.copyTo(sink) } }
        if (out.length() == 0L) throw IOException("Selected file is empty")
        return out
    }
}
