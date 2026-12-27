package ai.motionforge.app

import android.content.Context
import android.content.Intent
import android.graphics.BitmapFactory
import android.media.MediaMetadataRetriever
import android.net.Uri
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.provider.OpenableColumns
import android.widget.VideoView
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.background
import androidx.compose.foundation.horizontalScroll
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
import okhttp3.MediaType.Companion.toMediaType
import okhttp3.MultipartBody
import okhttp3.OkHttpClient
import okhttp3.Request
import okhttp3.RequestBody.Companion.asRequestBody
import okhttp3.RequestBody.Companion.toRequestBody
import org.json.JSONArray
import org.json.JSONObject
import org.json.JSONTokener
import java.io.File
import java.io.IOException
import java.net.URI
import java.util.Locale
import java.util.UUID
import java.util.concurrent.TimeUnit

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent { MotionForgeApp() }
    }
}

private val Ink = Color(0xFF0B0D12)
private val Panel = Color(0xFF171B24)
private val Accent = Color(0xFF9B8CFF)
private val Muted = Color(0xFFB7BBC7)
private const val MOTIONFORGE_REPORT_URL = "https://github.com/mayank233233/iv-legacy-shader-engine/issues/new"
private const val MOTIONFORGE_PRIVACY_URL = "https://github.com/mayank233233/iv-legacy-shader-engine/blob/dev/motionforge-app/docs/motionforge-privacy-policy.md"

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun MotionForgeApp() {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val store = remember { MotionForgeStore(context.applicationContext) }
    val mainHandler = remember { Handler(Looper.getMainLooper()) }

    var tab by remember { mutableStateOf("Create") }
    var projectId by remember { mutableStateOf<String?>(null) }
    var title by remember { mutableStateOf("Untitled motion project") }
    var imageFile by remember { mutableStateOf<File?>(null) }
    var videoFile by remember { mutableStateOf<File?>(null) }
    var outputFile by remember { mutableStateOf<File?>(null) }
    var sourceUrl by remember { mutableStateOf("") }
    var mode by remember { mutableStateOf("wan2.2-animate-move") }
    var quality by remember { mutableStateOf("wan-std") }
    var consent by remember { mutableStateOf(false) }
    var busy by remember { mutableStateOf(false) }
    var trimming by remember { mutableStateOf(false) }
    var status by remember { mutableStateOf("Ready · choose an image and a motion clip") }
    var projects by remember { mutableStateOf(store.projects()) }
    var templates by remember { mutableStateOf(store.templates()) }
    var endpoint by remember { mutableStateOf(store.endpoint()) }
    var endpointDraft by remember { mutableStateOf(store.endpoint()) }
    var durationMs by remember { mutableLongStateOf(0L) }
    var trimStartMs by remember { mutableLongStateOf(0L) }
    var trimEndMs by remember { mutableLongStateOf(0L) }
    var reelMessage by remember { mutableStateOf("") }

    LaunchedEffect(Unit) {
        store.projects().filter { it.status == "Generating" }.forEach {
            store.saveProject(it.copy(status = "Interrupted"))
        }
        projects = store.projects()
    }

    val imagePicker = rememberLauncherForActivityResult(ActivityResultContracts.GetContent()) { uri: Uri? ->
        if (uri != null) scope.launch {
            status = "Importing image into project storage…"
            try {
                val file = withContext(Dispatchers.IO) { store.importMedia(uri, "character") }
                imageFile = file
                outputFile = null
                status = "Image ready · " + file.name
            } catch (e: Exception) {
                status = "Image import failed: " + (e.message ?: "unknown error")
            }
        }
    }
    val videoPicker = rememberLauncherForActivityResult(ActivityResultContracts.GetContent()) { uri: Uri? ->
        if (uri != null) scope.launch {
            status = "Importing motion video into project storage…"
            try {
                val file = withContext(Dispatchers.IO) { store.importMedia(uri, "motion") }
                videoFile = file
                outputFile = null
                status = "Motion video ready · " + file.name
            } catch (e: Exception) {
                status = "Video import failed: " + (e.message ?: "unknown error")
            }
        }
    }

    fun persistProject(projectStatus: String, result: File? = outputFile): MotionProject? {
        if (imageFile == null && videoFile == null && result == null && sourceUrl.isBlank()) return null
        val currentId = projectId ?: UUID.randomUUID().toString()
        val project = MotionProject(
            id = currentId,
            title = title.ifBlank { "Motion project" },
            imagePath = imageFile?.absolutePath,
            videoPath = videoFile?.absolutePath,
            resultPath = result?.absolutePath,
            sourceUrl = sourceUrl.trim(),
            mode = mode,
            quality = quality,
            status = projectStatus
        )
        store.saveProject(project)
        projectId = currentId
        projects = store.projects()
        return project
    }

    fun loadProject(project: MotionProject) {
        projectId = project.id
        title = project.title
        imageFile = project.imagePath?.let { File(it).takeIf(File::isFile) }
        videoFile = project.videoPath?.let { File(it).takeIf(File::isFile) }
        outputFile = project.resultPath?.let { File(it).takeIf(File::isFile) }
        sourceUrl = project.sourceUrl
        mode = project.mode
        quality = project.quality
        status = "Loaded project · " + project.status
        tab = if (outputFile != null) "Editor" else "Create"
    }

    fun startGeneration() {
        val image = imageFile
        val video = videoFile
        if (image == null || video == null) {
            status = "Choose both a character image and a motion video."
            return
        }
        if (!consent) {
            status = "Confirm that you have permission to use the uploaded media."
            return
        }
        val draft = persistProject("Generating") ?: return
        busy = true
        outputFile = null
        status = "Checking media compatibility…"
        scope.launch {
            try {
                val issue = withContext(Dispatchers.IO) { validateProviderInputs(image, video) }
                if (issue != null) throw IOException(issue)
                val target = store.newResultFile()
                val result = withContext(Dispatchers.IO) {
                    WanSpaceClient(endpoint, context.applicationContext).generate(image, video, mode, quality, target) { message ->
                        mainHandler.post { status = message }
                    }
                }
                outputFile = result
                persistProject("Complete", result)
                status = "Generation complete · MP4 saved to this project"
                tab = "Editor"
            } catch (e: Exception) {
                persistProject("Failed", null)
                status = "Generation failed: " + (e.message ?: "unknown error")
            } finally {
                busy = false
                projects = store.projects()
            }
        }
    }

    MaterialTheme(
        colorScheme = darkColorScheme(
            background = Ink, surface = Panel, primary = Accent,
            onBackground = Color.White, onSurface = Color.White
        )
    ) {
        Scaffold(
            containerColor = Ink,
            bottomBar = {
                NavigationBar(containerColor = Panel) {
                    listOf("Create", "Library", "Editor", "Settings").forEach { item ->
                        NavigationBarItem(
                            selected = tab == item,
                            onClick = { tab = item },
                            icon = { Text(item.take(1), color = if (tab == item) Accent else Muted) },
                            label = { Text(item) }
                        )
                    }
                }
            }
        ) { padding ->
            Column(
                Modifier.fillMaxSize().padding(padding).background(Ink)
                    .verticalScroll(rememberScrollState()).padding(horizontal = 18.dp, vertical = 16.dp)
            ) {
                Text("MOTIONFORGE", color = Accent, fontSize = 12.sp)
                Text(
                    when (tab) {
                        "Create" -> "Create a motion video"
                        "Library" -> "Your projects and clips"
                        "Editor" -> "Trim and export"
                        else -> "Provider and privacy"
                    },
                    color = Color.White, fontSize = 27.sp
                )
                Spacer(Modifier.height(14.dp))

                when (tab) {
                    "Create" -> {
                        OutlinedTextField(
                            value = title, onValueChange = { title = it },
                            label = { Text("Project name") }, singleLine = true,
                            modifier = Modifier.fillMaxWidth()
                        )
                        Spacer(Modifier.height(12.dp))
                        MediaCard("CHARACTER IMAGE", imageFile?.name ?: "Choose a JPG / PNG / WebP image") {
                            if (!busy) imagePicker.launch("image/*")
                        }
                        Spacer(Modifier.height(10.dp))
                        MediaCard("MOTION VIDEO", videoFile?.name ?: "Choose an MP4 / MOV / AVI video") {
                            if (!busy) videoPicker.launch("video/*")
                        }
                        Spacer(Modifier.height(14.dp))
                        Text("MY MOTION CLIPS", color = Accent, fontSize = 12.sp)
                        Text(
                            "Save your own reference videos here and reuse them in future projects.",
                            color = Muted, fontSize = 12.sp
                        )
                        Spacer(Modifier.height(6.dp))
                        if (templates.isEmpty()) {
                            Text("No saved clips yet.", color = Muted, fontSize = 13.sp)
                        } else {
                            Row(Modifier.fillMaxWidth().horizontalScroll(rememberScrollState())) {
                                templates.forEach { template ->
                                    FilterChip(
                                        selected = videoFile?.absolutePath == template.filePath,
                                        onClick = {
                                            val file = File(template.filePath)
                                            if (file.isFile) {
                                                videoFile = file
                                                outputFile = null
                                                status = "Selected motion clip · " + template.title
                                            } else {
                                                templates = store.templates()
                                            }
                                        },
                                        label = { Text(template.title.take(22)) },
                                        modifier = Modifier.padding(end = 7.dp)
                                    )
                                }
                            }
                        }
                        if (videoFile != null) {
                            OutlinedButton(
                                onClick = {
                                    store.saveTemplate(videoFile!!.nameWithoutExtension.take(40), videoFile!!)
                                    templates = store.templates()
                                    status = "Saved to My Motion Clips"
                                },
                                modifier = Modifier.fillMaxWidth()
                            ) { Text("Save selected video to My Motion Clips") }
                        }
                        Spacer(Modifier.height(16.dp))
                        Text("INSTAGRAM REEL REFERENCE", color = Accent, fontSize = 12.sp)
                        OutlinedTextField(
                            value = sourceUrl,
                            onValueChange = { sourceUrl = it; reelMessage = "" },
                            label = { Text("Paste a public Instagram Reel URL") },
                            placeholder = { Text("https://www.instagram.com/reel/…") },
                            singleLine = true,
                            modifier = Modifier.fillMaxWidth()
                        )
                        Text(
                            "The link is saved with the project and can be opened in Instagram. This app does not scrape Instagram or bypass private/login-protected media. Import a video file separately for generation.",
                            color = Muted, fontSize = 11.sp
                        )
                        OutlinedButton(
                            onClick = {
                                if (!MotionForgeRules.isInstagramVideoUrl(sourceUrl)) {
                                    reelMessage = "Enter a valid public Instagram post or Reel URL."
                                } else {
                                    try {
                                        context.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(sourceUrl.trim())))
                                        reelMessage = "Opened the link. Import the reference video as a file if you have permission to use it."
                                    } catch (_: Exception) {
                                        reelMessage = "No browser or Instagram app is available to open this link."
                                    }
                                }
                            },
                            modifier = Modifier.fillMaxWidth()
                        ) { Text("Open Instagram link") }
                        if (reelMessage.isNotBlank()) Text(reelMessage, color = Muted, fontSize = 12.sp)
                        Spacer(Modifier.height(16.dp))
                        Text("ANIMATION MODE", color = Muted, fontSize = 12.sp)
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            FilterChip(
                                selected = mode.endsWith("move"),
                                onClick = { mode = "wan2.2-animate-move" },
                                label = { Text("Move · animate image") }
                            )
                            FilterChip(
                                selected = mode.endsWith("mix"),
                                onClick = { mode = "wan2.2-animate-mix" },
                                label = { Text("Mix · replace person") }
                            )
                        }
                        Spacer(Modifier.height(10.dp))
                        Text("OUTPUT QUALITY", color = Muted, fontSize = 12.sp)
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            FilterChip(
                                selected = quality == "wan-std",
                                onClick = { quality = "wan-std" },
                                label = { Text("Standard · 15 fps") }
                            )
                            FilterChip(
                                selected = quality == "wan-pro",
                                onClick = { quality = "wan-pro" },
                                label = { Text("Pro · 25 fps") }
                            )
                        }
                        Spacer(Modifier.height(12.dp))
                        Row {
                            Checkbox(checked = consent, onCheckedChange = { consent = it })
                            Column(Modifier.padding(top = 8.dp)) {
                                Text("I confirm everyone recognizable has consented, I have usage rights, and this will not be used to impersonate, deceive or harass.", color = Color.White, fontSize = 12.sp)
                                Text("Selected media is uploaded to the chosen third-party provider.", color = Muted, fontSize = 11.sp)
                            }
                        }
                        Button(
                            enabled = !busy && imageFile != null && videoFile != null && consent,
                            onClick = { startGeneration() },
                            modifier = Modifier.fillMaxWidth().height(54.dp),
                            shape = RoundedCornerShape(14.dp)
                        ) { Text(if (busy) "GENERATING…" else "GENERATE VIDEO") }
                        OutlinedButton(
                            enabled = !busy,
                            onClick = {
                                persistProject("Draft", null)
                                status = "Project saved on this phone"
                            },
                            modifier = Modifier.fillMaxWidth()
                        ) { Text("Save project draft") }
                        Spacer(Modifier.height(10.dp))
                        Text(status, color = if (status.startsWith("Generation failed")) Color(0xFFFF9B9B) else Muted, fontSize = 12.sp)
                        if (busy) {
                            Spacer(Modifier.height(8.dp))
                            LinearProgressIndicator(Modifier.fillMaxWidth())
                            Text("The provider controls its queue. Closing the app may interrupt this request; interrupted jobs can be retried from the project.", color = Muted, fontSize = 11.sp)
                        }
                    }

                    "Library" -> {
                        Text("PROJECTS", color = Accent, fontSize = 12.sp)
                        if (projects.isEmpty()) Text("Your saved projects will appear here.", color = Muted)
                        projects.forEach { project ->
                            Card(
                                onClick = { loadProject(project) },
                                colors = CardDefaults.cardColors(containerColor = Panel),
                                modifier = Modifier.fillMaxWidth().padding(vertical = 5.dp)
                            ) {
                                Column(Modifier.padding(14.dp)) {
                                    Text(project.title, color = Color.White, fontSize = 15.sp)
                                    Text(project.status + " · " + project.mode.removePrefix("wan2.2-animate-"), color = Accent, fontSize = 11.sp)
                                    Text("Tap to reopen · " + project.updatedAt.toString(), color = Muted, fontSize = 10.sp)
                                    TextButton(onClick = {
                                        store.deleteProject(project.id)
                                        projects = store.projects()
                                        if (projectId == project.id) projectId = null
                                    }) { Text("Remove from history") }
                                }
                            }
                        }
                        Spacer(Modifier.height(18.dp))
                        Text("MY MOTION CLIPS", color = Accent, fontSize = 12.sp)
                        templates.forEach { template ->
                            Card(
                                colors = CardDefaults.cardColors(containerColor = Panel),
                                modifier = Modifier.fillMaxWidth().padding(vertical = 4.dp)
                            ) {
                                Row(Modifier.padding(12.dp), horizontalArrangement = Arrangement.SpaceBetween) {
                                    Column(Modifier.weight(1f)) {
                                        Text(template.title, color = Color.White)
                                        Text(File(template.filePath).name, color = Muted, fontSize = 10.sp)
                                    }
                                    TextButton(onClick = {
                                        videoFile = File(template.filePath).takeIf(File::isFile)
                                        outputFile = null
                                        tab = "Create"
                                    }) { Text("Use") }
                                }
                            }
                        }
                        Text("Removing a project removes its history entry; imported media remains in app storage until app data is cleared.", color = Muted, fontSize = 11.sp)
                    }

                    "Editor" -> {
                        val currentOutput = outputFile
                        if (currentOutput == null || !currentOutput.isFile) {
                            Text("No generated video is selected. Generate a clip or open a completed project from Library.", color = Muted)
                            OutlinedButton(onClick = { tab = "Library" }) { Text("Open project library") }
                        } else {
                            MotionForgeStudioScreen(
                                videoFile = currentOutput,
                                projectKey = projectId ?: currentOutput.name,
                                store = store,
                                onExported = { exported ->
                                    outputFile = exported
                                    persistProject("Edited", exported)
                                    status = "Studio export saved to project"
                                },
                                onStatus = { status = it }
                            )
                            if (currentOutput.name.endsWith("-studio.mp4", ignoreCase = true)) {
                                OutlinedButton(
                                    onClick = {
                                        try {
                                            val uri = FileProvider.getUriForFile(
                                                context, context.packageName + ".files", currentOutput
                                            )
                                            val send = Intent(Intent.ACTION_SEND).apply {
                                                type = "video/mp4"
                                                putExtra(Intent.EXTRA_STREAM, uri)
                                                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                                            }
                                            context.startActivity(Intent.createChooser(send, "Share MotionForge video"))
                                        } catch (e: Exception) {
                                            status = "Share failed: " + (e.message ?: "unknown error")
                                        }
                                    },
                                    modifier = Modifier.fillMaxWidth()
                                ) { Text("Share final AI-labelled MP4") }
                            } else {
                                Text("Export from Studio before sharing. The final render includes a visible AI-generated label.", color = Muted, fontSize = 11.sp)
                            }
                            OutlinedButton(
                                onClick = {
                                    try {
                                        context.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(MOTIONFORGE_REPORT_URL)))
                                    } catch (e: Exception) {
                                        status = "Could not open the content-report form: " + (e.message ?: "unknown error")
                                    }
                                },
                                modifier = Modifier.fillMaxWidth()
                            ) { Text("Open GitHub reporting page") }
                            Text(status, color = Muted, fontSize = 11.sp)
                        }
                    }
                    else -> {
                        Text("GENERATION PROVIDER", color = Accent, fontSize = 12.sp)
                        Text("Compatible public Gradio Space base URL", color = Muted, fontSize = 12.sp)
                        OutlinedTextField(
                            value = endpointDraft,
                            onValueChange = { endpointDraft = it },
                            singleLine = true,
                            modifier = Modifier.fillMaxWidth(),
                            label = { Text("HTTPS provider URL") }
                        )
                        Button(
                            onClick = {
                                val normalized = MotionForgeRules.normalizeHttpsBaseUrl(endpointDraft)
                                if (normalized == null) {
                                    status = "Enter an HTTPS host URL without a path, query or credentials."
                                } else {
                                    store.saveEndpoint(normalized)
                                    endpoint = normalized
                                    endpointDraft = normalized
                                    status = "Provider URL saved"
                                }
                            },
                            modifier = Modifier.fillMaxWidth()
                        ) { Text("Save provider") }
                        Text("Default provider: IA7Cast Wan2.2 Animate. It is a community-hosted Space, not infrastructure owned by MotionForge. Its current source forwards requests to an operator-managed Alibaba DashScope API key. Queue capacity, continued availability and free access are not guaranteed.", color = Muted, fontSize = 12.sp)
                        Text("No paid fallback or automatic billing is configured. If the public provider is unavailable, generation stops and reports an error.", color = Muted, fontSize = 12.sp)
                        Text("Only the provider's published controls are exposed: character image, motion video, Move/Mix mode and Standard/Pro quality. Camera controls, background editing, multi-character scenes and face sliders are not falsely shown because this endpoint does not expose them.", color = Muted, fontSize = 12.sp)
                        Text("Safety: only animate people who have given permission. Do not create deceptive impersonations, harassment, scams or abusive content. Studio exports retain a visible AI-generated label. Report harmful output with the in-app report form.", color = Muted, fontSize = 12.sp)
                        Text("Privacy: the image and video files are uploaded to the configured third-party Space, which may forward them to its underlying provider. Do not upload sensitive media. See the project privacy policy before use.", color = Muted, fontSize = 12.sp)
                        Text("The report page opens GitHub in your browser and may require sign-in. Do not attach private images or personal information.", color = Muted, fontSize = 11.sp)
                        OutlinedButton(
                            onClick = {
                                try { context.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(MOTIONFORGE_PRIVACY_URL))) }
                                catch (e: Exception) { status = "Could not open privacy policy: " + (e.message ?: "unknown error") }
                            },
                            modifier = Modifier.fillMaxWidth()
                        ) { Text("Read privacy policy") }
                        OutlinedButton(
                            onClick = {
                                try { context.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(MOTIONFORGE_REPORT_URL))) }
                                catch (e: Exception) { status = "Could not open report form: " + (e.message ?: "unknown error") }
                            },
                            modifier = Modifier.fillMaxWidth()
                        ) { Text("Open GitHub reporting page") }
                        OutlinedButton(
                            onClick = {
                                context.startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(endpoint)))
                            },
                            modifier = Modifier.fillMaxWidth()
                        ) { Text("Open provider Space") }
                        Spacer(Modifier.height(12.dp))
                        Text("Model reference: Wan2.2-Animate-14B is open-source under Apache-2.0, but its model weights are far too large for ordinary phone inference. This app is a remote inference client.", color = Muted, fontSize = 11.sp)
                    }
                }
                Spacer(Modifier.height(20.dp))
            }
        }
    }
}

@Composable
private fun MediaCard(title: String, subtitle: String, onClick: () -> Unit) {
    Card(
        onClick = onClick,
        colors = CardDefaults.cardColors(containerColor = Panel),
        shape = RoundedCornerShape(16.dp),
        modifier = Modifier.fillMaxWidth()
    ) {
        Column(Modifier.padding(16.dp)) {
            Text(title, color = Accent, fontSize = 11.sp)
            Spacer(Modifier.height(6.dp))
            Text(subtitle, color = Color.White, fontSize = 14.sp)
            Text("TAP TO SELECT", color = Muted, fontSize = 10.sp)
        }
    }
}

private fun secondsLabel(ms: Long): String =
    String.format(Locale.US, "%.1f s", ms.coerceAtLeast(0L) / 1000f)

private fun validateProviderInputs(image: File, video: File): String? {
    if (!image.isFile || !video.isFile) return "An imported file is missing. Select it again."
    if (image.length() >= 50L * 1024L * 1024L) return "Choose an image smaller than 50 MB; larger images exceed the app's local processing limit."
    if (video.length() >= 200L * 1024L * 1024L) return "The provider accepts videos smaller than 200 MB."
    val imageExt = image.extension.lowercase(Locale.ROOT)
    if (imageExt !in setOf("jpg", "jpeg", "png", "webp", "bmp")) {
        return "Image format must be JPG, PNG, WebP or BMP."
    }
    val videoExt = video.extension.lowercase(Locale.ROOT)
    if (videoExt !in setOf("mp4", "avi", "mov")) return "Video format must be MP4, AVI or MOV."

    val options = BitmapFactory.Options().apply { inJustDecodeBounds = true }
    BitmapFactory.decodeFile(image.absolutePath, options)
    if (options.outWidth <= 0 || options.outHeight <= 0) {
        return "Android could not read the image dimensions. Try another image file."
    }

    val info = try { MotionForgeVideoEditor.info(video) } catch (_: Exception) {
        return "Android could not read the video metadata. Try a supported MP4, AVI or MOV file."
    }
    if (info.durationMs !in 2000L..30000L) return "The provider accepts reference videos from 2 to 30 seconds."
    if (info.width <= 0 || info.height <= 0) {
        return "Android could not read the video dimensions. Try another video file."
    }
    // Do not reject media solely because its pixel dimensions are small or large.
    // The remote inference service remains the final authority on its own limits.
    return null
}

private class WanSpaceClient(baseUrl: String, private val appContext: Context) {
    private val host = baseUrl.trimEnd('/')
    private val client = OkHttpClient.Builder()
        .followSslRedirects(false)
        .connectTimeout(60, TimeUnit.SECONDS)
        .readTimeout(25, TimeUnit.MINUTES)
        .callTimeout(30, TimeUnit.MINUTES)
        .build()

    fun generate(
        image: File,
        video: File,
        mode: String,
        quality: String,
        target: File,
        onStatus: (String) -> Unit
    ): File {
        if (!host.startsWith("https://")) throw IOException("Provider URL must use HTTPS")
        val workDir = target.parentFile ?: throw IOException("Generation output folder is unavailable")
        val videoInfo = MotionForgeVideoEditor.info(video)
        onStatus("Adapting media dimensions for Wan 2.2…")
        val preparedImage = MotionForgeMediaNormalizer.normalizeImage(
            image, File(workDir, "provider-image-" + target.nameWithoutExtension + ".jpg")
        )
        val preparedVideo = MotionForgeMediaNormalizer.normalizeVideo(
            appContext, video, File(workDir, "provider-video-" + target.nameWithoutExtension + ".mp4"),
            videoInfo.width, videoInfo.height
        )
        onStatus("Uploading character image…")
        val imagePath = try { upload(preparedImage, mimeTypeFor(preparedImage)) } finally { if (preparedImage != image) preparedImage.delete() }
        onStatus("Uploading motion video…")
        val videoPath = try { upload(preparedVideo, mimeTypeFor(preparedVideo)) } finally { if (preparedVideo != video) preparedVideo.delete() }
        onStatus("Submitting to the provider queue…")
        val payload = JSONObject()
            .put("data", JSONArray()
                .put(fileData(imagePath))
                .put(fileData(videoPath))
                .put(mode)
                .put(quality))
        val submit = Request.Builder()
            .url(host + "/gradio_api/call/predict")
            .post(payload.toString().toRequestBody("application/json".toMediaType()))
            .build()
        val eventId = JSONObject(execute(submit)).optString("event_id")
        if (eventId.isBlank()) throw IOException("Provider returned no queue event ID")
        onStatus("Queued · waiting for provider inference…")
        val response = client.newCall(
            Request.Builder().url(host + "/gradio_api/call/predict/" + eventId).build()
        ).execute()
        if (!response.isSuccessful) {
            val code = response.code
            val detail = response.body?.string().orEmpty()
            response.close()
            throw IOException(MotionForgeRules.providerErrorMessage(code, detail))
        }
        val queueContentType = response.header("Content-Type").orEmpty()
        if (queueContentType.contains("text/html", ignoreCase = true)) {
            val code = response.code
            val html = response.body?.string().orEmpty()
            response.close()
            throw IOException(MotionForgeRules.providerErrorMessage(code, html))
        }
        var resultJson: String? = null
        response.use { res ->
            val reader = res.body?.charStream()?.buffered() ?: throw IOException("Empty queue response")
            var lastEvent = ""
            while (true) {
                val line = reader.readLine() ?: break
                if (line.startsWith("event:")) {
                    lastEvent = line.substringAfter(':').trim()
                    onStatus(if (lastEvent == "error") "Provider reported an error…" else "Provider: " + lastEvent)
                }
                if (line.startsWith("data:")) {
                    val data = line.substringAfter(':').trim()
                    if (lastEvent == "error") {
                        throw IOException(MotionForgeRules.providerErrorMessage(null, data))
                    }
                    if (data == "[DONE]") break
                    if (data.startsWith("[") || data.startsWith("{")) {
                        resultJson = data
                        if (lastEvent == "complete") break
                    } else if (data.startsWith("<")) {
                        throw IOException(MotionForgeRules.providerErrorMessage(null, data))
                    }
                }
            }
        }
        val result = resultJson ?: throw IOException(
            "The provider closed the generation stream without a result. " +
                "This can happen when its Space restarts, times out, or returns an incompatible response."
        )
        val parsedResult = try { JSONTokener(result).nextValue() } catch (e: Exception) {
            throw IOException("Provider returned malformed result JSON", e)
        }
        val outputUrl = findVideoUrl(parsedResult)
            ?: throw IOException("Provider response did not contain a secure downloadable video URL")
        onStatus("Downloading generated MP4…")
        val download = client.newCall(Request.Builder().url(outputUrl).build()).execute()
        if (!download.isSuccessful) {
            val code = download.code
            val detail = download.body?.string().orEmpty()
            download.close()
            throw IOException("Video download failed: " + MotionForgeRules.providerErrorMessage(code, detail))
        }
        try {
            download.use { res ->
                val body = res.body ?: throw IOException("Empty video download")
                val maxOutputBytes = 512L * 1024L * 1024L
                if (body.contentLength() > maxOutputBytes) {
                    throw IOException("Output exceeds the 512 MB safety limit")
                }
                target.parentFile?.mkdirs()
                body.byteStream().use { input ->
                    target.outputStream().use { output ->
                        val buffer = ByteArray(64 * 1024)
                        var totalBytes = 0L
                        while (true) {
                            val count = input.read(buffer)
                            if (count < 0) break
                            totalBytes += count
                            if (totalBytes > maxOutputBytes) {
                                throw IOException("Output exceeds the 512 MB safety limit")
                            }
                            output.write(buffer, 0, count)
                        }
                    }
                }
            }
        } catch (e: Exception) {
            target.delete()
            throw e
        }
        val header = ByteArray(12)
        val count = target.inputStream().use { it.read(header) }
        if (target.length() < 1024L || count < 8 || String(header, 4, 4, Charsets.US_ASCII) != "ftyp") {
            target.delete()
            throw IOException("Provider download was not a valid MP4 file")
        }
        return target
    }

    private fun mimeTypeFor(file: File): String = when (file.extension.lowercase(Locale.ROOT)) {
        "jpg", "jpeg" -> "image/jpeg"
        "png" -> "image/png"
        "webp" -> "image/webp"
        "bmp" -> "image/bmp"
        "mp4" -> "video/mp4"
        "mov" -> "video/quicktime"
        "avi" -> "video/x-msvideo"
        else -> throw IOException("Unsupported media type: " + file.extension)
    }

    private fun upload(file: File, mime: String): String {
        val body = MultipartBody.Builder().setType(MultipartBody.FORM)
            .addFormDataPart("files", file.name, file.asRequestBody(mime.toMediaType()))
            .build()
        val response = JSONArray(execute(
            Request.Builder().url(host + "/gradio_api/upload").post(body).build()
        ))
        if (response.length() == 0) throw IOException("Provider upload returned no file path")
        return response.getString(0)
    }

    private fun fileData(path: String) = JSONObject()
        .put("path", path)
        .put("meta", JSONObject().put("_type", "gradio.FileData"))

    private fun isSafeHttpsUrl(value: String): Boolean = try {
        val uri = URI(value)
        uri.scheme.equals("https", ignoreCase = true) &&
            !uri.host.isNullOrBlank() &&
            uri.userInfo == null
    } catch (_: Exception) {
        false
    }

    private fun findVideoUrl(value: Any?): String? {
        when (value) {
            is JSONObject -> {
                val directUrl = value.optString("url")
                if (isSafeHttpsUrl(directUrl)) return directUrl
                val path = value.optString("path")
                if (isSafeHttpsUrl(path)) return path
                if (path.startsWith("/") && path.contains("gradio_api/file=")) return host + path
                if (path.startsWith("/") && path.contains("file=")) return host + "/gradio_api" + path
                val keys = value.keys()
                while (keys.hasNext()) findVideoUrl(value.opt(keys.next()))?.let { return it }
            }
            is JSONArray -> {
                for (i in 0 until value.length()) findVideoUrl(value.opt(i))?.let { return it }
            }
            is String -> if (isSafeHttpsUrl(value)) return value
        }
        return null
    }

    private fun execute(request: Request): String {
        client.newCall(request).execute().use { response ->
            val body = response.body?.string().orEmpty()
            if (!response.isSuccessful) {
                throw IOException(MotionForgeRules.providerErrorMessage(response.code, body))
            }
            val contentType = response.header("Content-Type").orEmpty()
            if (contentType.contains("text/html", ignoreCase = true) || body.trimStart().startsWith("<")) {
                throw IOException(MotionForgeRules.providerErrorMessage(response.code, body))
            }
            if (body.isBlank()) throw IOException("The provider returned an empty response.")
            return body
        }
    }
}
