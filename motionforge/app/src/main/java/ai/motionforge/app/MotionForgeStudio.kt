package ai.motionforge.app

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import android.text.Layout
import android.text.StaticLayout
import android.text.TextPaint
import android.net.Uri
import android.widget.VideoView
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.core.net.toUri
import androidx.media3.common.OverlaySettings
import androidx.media3.common.MediaItem
import androidx.media3.common.MimeTypes
import androidx.media3.effect.BitmapOverlay
import androidx.media3.effect.MatrixTransformation
import androidx.media3.effect.OverlayEffect
import androidx.media3.effect.TextureOverlay
import androidx.media3.effect.StaticOverlaySettings
import androidx.media3.transformer.Composition
import androidx.media3.transformer.EditedMediaItem
import androidx.media3.transformer.Effects
import androidx.media3.transformer.ExportException
import androidx.media3.transformer.ExportResult
import androidx.media3.transformer.Transformer
import androidx.media3.common.util.UnstableApi
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.suspendCancellableCoroutine
import kotlinx.coroutines.withContext
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.io.IOException
import java.util.UUID
import kotlin.coroutines.resume
import kotlin.coroutines.resumeWithException
import kotlin.math.roundToInt

private val StudioAccent = Color(0xFF9B8CFF)
private val StudioMuted = Color(0xFFB7BBC7)

data class MotionForgeKeyframe(
    val timeMs: Long,
    val x: Float = 0f,
    val y: Float = 0f,
    val scale: Float = 0.32f,
    val rotation: Float = 0f,
    val opacity: Float = 1f
)

data class MotionForgeCameraKeyframe(
    val timeMs: Long,
    val panX: Float = 0f,
    val panY: Float = 0f,
    val zoom: Float = 1f,
    val rotation: Float = 0f
)

data class MotionForgeLayer(
    val id: String = UUID.randomUUID().toString(),
    val name: String,
    val imagePath: String? = null,
    val text: String? = null,
    val startMs: Long = 0L,
    val endMs: Long = 10_000L,
    val keyframes: List<MotionForgeKeyframe> = listOf(MotionForgeKeyframe(0L))
)

data class MotionForgeStudioState(
    val trimStartMs: Long = 0L,
    val trimEndMs: Long = 0L,
    val layers: List<MotionForgeLayer> = emptyList(),
    val cameraKeyframes: List<MotionForgeCameraKeyframe> = emptyList()
)

object MotionForgeKeyframes {
    fun sample(frames: List<MotionForgeKeyframe>, timeMs: Long): MotionForgeKeyframe {
        if (frames.isEmpty()) return MotionForgeKeyframe(timeMs)
        val sorted = frames.sortedBy { it.timeMs }
        if (timeMs <= sorted.first().timeMs) return sorted.first().copy(timeMs = timeMs)
        if (timeMs >= sorted.last().timeMs) return sorted.last().copy(timeMs = timeMs)
        val rightIndex = sorted.indexOfFirst { it.timeMs >= timeMs }
        val left = sorted[rightIndex - 1]
        val right = sorted[rightIndex]
        val span = (right.timeMs - left.timeMs).coerceAtLeast(1L)
        val t = ((timeMs - left.timeMs).toFloat() / span.toFloat()).coerceIn(0f, 1f)
        fun lerp(a: Float, b: Float) = a + (b - a) * t
        return MotionForgeKeyframe(
            timeMs = timeMs,
            x = lerp(left.x, right.x),
            y = lerp(left.y, right.y),
            scale = lerp(left.scale, right.scale),
            rotation = lerp(left.rotation, right.rotation),
            opacity = lerp(left.opacity, right.opacity)
        )
    }

    fun upsert(frames: List<MotionForgeKeyframe>, frame: MotionForgeKeyframe): List<MotionForgeKeyframe> =
        (frames.filterNot { it.timeMs == frame.timeMs } + frame).sortedBy { it.timeMs }

    fun sampleCamera(frames: List<MotionForgeCameraKeyframe>, timeMs: Long): MotionForgeCameraKeyframe {
        if (frames.isEmpty()) return MotionForgeCameraKeyframe(timeMs)
        val sorted = frames.sortedBy { it.timeMs }
        if (timeMs <= sorted.first().timeMs) return sorted.first().copy(timeMs = timeMs)
        if (timeMs >= sorted.last().timeMs) return sorted.last().copy(timeMs = timeMs)
        val rightIndex = sorted.indexOfFirst { it.timeMs >= timeMs }
        val left = sorted[rightIndex - 1]
        val right = sorted[rightIndex]
        val span = (right.timeMs - left.timeMs).coerceAtLeast(1L)
        val t = ((timeMs - left.timeMs).toFloat() / span.toFloat()).coerceIn(0f, 1f)
        fun lerp(a: Float, b: Float) = a + (b - a) * t
        return MotionForgeCameraKeyframe(
            timeMs,
            lerp(left.panX, right.panX),
            lerp(left.panY, right.panY),
            lerp(left.zoom, right.zoom),
            lerp(left.rotation, right.rotation)
        )
    }

    fun upsertCamera(
        frames: List<MotionForgeCameraKeyframe>,
        frame: MotionForgeCameraKeyframe
    ): List<MotionForgeCameraKeyframe> =
        (frames.filterNot { it.timeMs == frame.timeMs } + frame).sortedBy { it.timeMs }
}

internal fun encodeStudioState(state: MotionForgeStudioState): String {
    val layers = JSONArray()
    state.layers.forEach { layer ->
        val keyframes = JSONArray()
        layer.keyframes.forEach { frame ->
            keyframes.put(
                JSONObject().put("timeMs", frame.timeMs).put("x", frame.x).put("y", frame.y)
                    .put("scale", frame.scale).put("rotation", frame.rotation).put("opacity", frame.opacity)
            )
        }
        layers.put(
            JSONObject().put("id", layer.id).put("name", layer.name)
                .put("imagePath", layer.imagePath).put("text", layer.text)
                .put("startMs", layer.startMs).put("endMs", layer.endMs)
                .put("keyframes", keyframes)
        )
    }
    val camera = JSONArray()
    state.cameraKeyframes.forEach { frame ->
        camera.put(
            JSONObject().put("timeMs", frame.timeMs).put("panX", frame.panX)
                .put("panY", frame.panY).put("zoom", frame.zoom).put("rotation", frame.rotation)
        )
    }
    return JSONObject().put("trimStartMs", state.trimStartMs)
        .put("trimEndMs", state.trimEndMs).put("layers", layers)
        .put("cameraKeyframes", camera).toString()
}

internal fun decodeStudioState(value: String?): MotionForgeStudioState {
    if (value.isNullOrBlank()) return MotionForgeStudioState()
    return try {
        val root = JSONObject(value)
        val layersJson = root.optJSONArray("layers") ?: JSONArray()
        val layers = buildList {
            for (i in 0 until layersJson.length()) {
                val item = layersJson.optJSONObject(i) ?: continue
                val framesJson = item.optJSONArray("keyframes") ?: JSONArray()
                val frames = buildList {
                    for (j in 0 until framesJson.length()) {
                        val k = framesJson.optJSONObject(j) ?: continue
                        add(
                            MotionForgeKeyframe(
                                k.optLong("timeMs"), k.optDouble("x", 0.0).toFloat(),
                                k.optDouble("y", 0.0).toFloat(), k.optDouble("scale", 0.32).toFloat(),
                                k.optDouble("rotation", 0.0).toFloat(), k.optDouble("opacity", 1.0).toFloat()
                            )
                        )
                    }
                }.ifEmpty { listOf(MotionForgeKeyframe(0L)) }
                add(
                    MotionForgeLayer(
                        id = item.optString("id", UUID.randomUUID().toString()),
                        name = item.optString("name", "Overlay"),
                        imagePath = item.optString("imagePath").takeUnless { it.isBlank() || it == "null" },
                        text = item.optString("text").takeUnless { it.isBlank() || it == "null" },
                        startMs = item.optLong("startMs", 0L),
                        endMs = item.optLong("endMs", 10_000L),
                        keyframes = frames
                    )
                )
            }
        }
        val cameraJson = root.optJSONArray("cameraKeyframes") ?: JSONArray()
        val camera = buildList {
            for (i in 0 until cameraJson.length()) {
                val item = cameraJson.optJSONObject(i) ?: continue
                add(
                    MotionForgeCameraKeyframe(
                        item.optLong("timeMs"),
                        item.optDouble("panX", 0.0).toFloat(),
                        item.optDouble("panY", 0.0).toFloat(),
                        item.optDouble("zoom", 1.0).toFloat(),
                        item.optDouble("rotation", 0.0).toFloat()
                    )
                )
            }
        }
        MotionForgeStudioState(
            root.optLong("trimStartMs", 0L), root.optLong("trimEndMs", 0L), layers, camera
        )
    } catch (_: Exception) {
        MotionForgeStudioState()
    }
}

@Composable
fun MotionForgeStudioScreen(
    videoFile: File,
    projectKey: String,
    store: MotionForgeStore,
    onExported: (File) -> Unit,
    onStatus: (String) -> Unit
) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    var durationMs by remember(videoFile.absolutePath) { mutableLongStateOf(0L) }
    var state by remember(projectKey) { mutableStateOf(store.loadStudioState(projectKey)) }
    var selectedLayerId by remember(projectKey) { mutableStateOf<String?>(state.layers.firstOrNull()?.id) }
    var playheadMs by remember(videoFile.absolutePath) { mutableLongStateOf(0L) }
    var textDraft by remember { mutableStateOf("Your text") }
    var exporting by remember { mutableStateOf(false) }
    var busyLabel by remember { mutableStateOf("Exporting project…") }

    LaunchedEffect(videoFile.absolutePath) {
        val info = withContext(Dispatchers.IO) {
            try { MotionForgeVideoEditor.info(videoFile) } catch (_: Exception) { VideoInfo(0L, 0, 0) }
        }
        durationMs = info.durationMs
        state = state.copy(
            trimStartMs = state.trimStartMs.coerceIn(0L, info.durationMs),
            trimEndMs = if (state.trimEndMs <= 0L) info.durationMs else state.trimEndMs.coerceIn(0L, info.durationMs)
        )
    }
    LaunchedEffect(projectKey, state) {
        kotlinx.coroutines.delay(250)
        store.saveStudioState(projectKey, state)
    }

    val imagePicker = rememberLauncherForActivityResult(ActivityResultContracts.GetContent()) { uri: Uri? ->
        if (uri != null) scope.launch {
            try {
                val imported = withContext(Dispatchers.IO) { store.importMedia(uri, "overlay") }
                val layer = MotionForgeLayer(
                    name = imported.nameWithoutExtension.take(28),
                    imagePath = imported.absolutePath,
                    startMs = playheadMs,
                    endMs = durationMs.coerceAtLeast(playheadMs + 1L),
                    keyframes = listOf(MotionForgeKeyframe(playheadMs))
                )
                state = state.copy(layers = state.layers + layer)
                selectedLayerId = layer.id
                onStatus("Added image layer. Transparent PNG cutouts work best for character compositing.")
            } catch (e: Exception) {
                onStatus("Could not import overlay: " + (e.message ?: "unknown error"))
            }
        }
    }

    val selectedLayer = state.layers.firstOrNull { it.id == selectedLayerId }
    val sampled = selectedLayer?.let { MotionForgeKeyframes.sample(it.keyframes, playheadMs) }
        ?: MotionForgeKeyframe(playheadMs)

    fun updateLayerFrame(transform: (MotionForgeKeyframe) -> MotionForgeKeyframe) {
        val layer = selectedLayer ?: return
        val current = MotionForgeKeyframes.sample(layer.keyframes, playheadMs)
        val next = transform(current).copy(timeMs = playheadMs)
        val updated = layer.copy(keyframes = MotionForgeKeyframes.upsert(layer.keyframes, next))
        state = state.copy(layers = state.layers.map { if (it.id == layer.id) updated else it })
    }

    fun updateCameraFrame(transform: (MotionForgeCameraKeyframe) -> MotionForgeCameraKeyframe) {
        val current = MotionForgeKeyframes.sampleCamera(state.cameraKeyframes, playheadMs)
        val next = transform(current).copy(timeMs = playheadMs)
        state = state.copy(cameraKeyframes = MotionForgeKeyframes.upsertCamera(state.cameraKeyframes, next))
    }

    MaterialTheme(colorScheme = darkColorScheme(primary = StudioAccent)) {
        Column(Modifier.fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(10.dp)) {
            Text("MULTI-LAYER STUDIO", color = StudioAccent, fontSize = 12.sp)
            AndroidView(
                factory = { viewContext ->
                    VideoView(viewContext).apply {
                        setVideoPath(videoFile.absolutePath)
                        setOnPreparedListener { player -> player.isLooping = true; start() }
                    }
                },
                update = { view ->
                    if (view.tag != videoFile.absolutePath) {
                        view.tag = videoFile.absolutePath
                        view.setVideoPath(videoFile.absolutePath)
                        view.setOnPreparedListener { player -> player.isLooping = true; view.start() }
                    }
                },
                modifier = Modifier.fillMaxWidth().height(210.dp)
            )

            Text("TIMELINE · " + formatStudioTime(playheadMs) + " / " + formatStudioTime(durationMs),
                color = StudioMuted, fontSize = 12.sp)
            Slider(
                value = playheadMs.toFloat(),
                onValueChange = { playheadMs = it.toLong().coerceIn(0L, durationMs) },
                valueRange = 0f..durationMs.coerceAtLeast(1L).toFloat(),
                enabled = durationMs > 0L
            )

            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                OutlinedButton(onClick = { imagePicker.launch("image/*") }) { Text("Add image layer") }
                OutlinedButton(onClick = {
                    val layer = MotionForgeLayer(
                        name = "Text layer",
                        text = textDraft.ifBlank { "Text" },
                        startMs = playheadMs,
                        endMs = durationMs.coerceAtLeast(playheadMs + 1L),
                        keyframes = listOf(MotionForgeKeyframe(playheadMs, y = -0.65f, scale = 0.35f))
                    )
                    state = state.copy(layers = state.layers + layer)
                    selectedLayerId = layer.id
                }) { Text("Add text") }
            }
            OutlinedTextField(
                value = textDraft,
                onValueChange = { textDraft = it.take(90) },
                label = { Text("Text overlay content") },
                modifier = Modifier.fillMaxWidth(),
                singleLine = true
            )
            Text(
                "Image tracks can contain transparent PNG character cutouts, stickers and objects. Each track is composited over the generated video and can be animated with keyframes.",
                color = StudioMuted, fontSize = 11.sp
            )

            Text("OVERLAY TRACKS", color = StudioAccent, fontSize = 12.sp)
            if (state.layers.isEmpty()) {
                Text("No overlay tracks yet. Add a transparent PNG or text layer.", color = StudioMuted, fontSize = 12.sp)
            }
            Row(Modifier.fillMaxWidth().horizontalScroll(rememberScrollState())) {
                state.layers.forEach { layer ->
                    FilterChip(
                        selected = selectedLayerId == layer.id,
                        onClick = { selectedLayerId = layer.id },
                        label = { Text(layer.name.take(18)) },
                        modifier = Modifier.padding(end = 6.dp)
                    )
                }
            }
            selectedLayer?.let { layer ->
                Text("Selected: " + layer.name, color = Color.White, fontSize = 14.sp)
                Text("Track in: " + formatStudioTime(layer.startMs), color = StudioMuted, fontSize = 11.sp)
                Slider(
                    value = layer.startMs.toFloat(),
                    onValueChange = { value ->
                        val start = value.toLong().coerceIn(0L, (layer.endMs - 250L).coerceAtLeast(0L))
                        state = state.copy(layers = state.layers.map { if (it.id == layer.id) it.copy(startMs = start) else it })
                    },
                    valueRange = 0f..durationMs.coerceAtLeast(1L).toFloat()
                )
                Text("Track out: " + formatStudioTime(layer.endMs), color = StudioMuted, fontSize = 11.sp)
                Slider(
                    value = layer.endMs.toFloat(),
                    onValueChange = { value ->
                        val end = value.toLong().coerceIn((layer.startMs + 250L).coerceAtMost(durationMs), durationMs)
                        state = state.copy(layers = state.layers.map { if (it.id == layer.id) it.copy(endMs = end) else it })
                    },
                    valueRange = 0f..durationMs.coerceAtLeast(1L).toFloat()
                )
                Text("Position X · " + "%.2f".format(sampled.x), color = StudioMuted, fontSize = 11.sp)
                Slider(value = sampled.x, onValueChange = { v -> updateLayerFrame { it.copy(x = v) } }, valueRange = -1f..1f)
                Text("Position Y · " + "%.2f".format(sampled.y), color = StudioMuted, fontSize = 11.sp)
                Slider(value = sampled.y, onValueChange = { v -> updateLayerFrame { it.copy(y = v) } }, valueRange = -1f..1f)
                Text("Scale · " + "%.2f".format(sampled.scale), color = StudioMuted, fontSize = 11.sp)
                Slider(value = sampled.scale, onValueChange = { v -> updateLayerFrame { it.copy(scale = v) } }, valueRange = 0.05f..1.5f)
                Text("Rotation · " + "%.0f".format(sampled.rotation) + "°", color = StudioMuted, fontSize = 11.sp)
                Slider(value = sampled.rotation, onValueChange = { v -> updateLayerFrame { it.copy(rotation = v) } }, valueRange = -180f..180f)
                Text("Opacity · " + "%.0f".format(sampled.opacity * 100f) + "%", color = StudioMuted, fontSize = 11.sp)
                Slider(value = sampled.opacity, onValueChange = { v -> updateLayerFrame { it.copy(opacity = v) } }, valueRange = 0f..1f)
                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    OutlinedButton(onClick = {
                        updateLayerFrame { it }
                        onStatus("Keyframe stored at " + formatStudioTime(playheadMs))
                    }) { Text("Add keyframe") }
                    TextButton(onClick = {
                        state = state.copy(layers = state.layers.filterNot { it.id == layer.id })
                        selectedLayerId = state.layers.firstOrNull { it.id != layer.id }?.id
                    }) { Text("Delete track") }
                }
                Text(
                    "Keyframes: " + layer.keyframes.sortedBy { it.timeMs }.joinToString(" · ") { formatStudioTime(it.timeMs) },
                    color = StudioMuted, fontSize = 10.sp
                )
            }

            Divider(color = Color.DarkGray)
            Text("CAMERA TRACK", color = StudioAccent, fontSize = 12.sp)
            val camera = MotionForgeKeyframes.sampleCamera(state.cameraKeyframes, playheadMs)
            Text("Zoom · " + "%.2f".format(camera.zoom), color = StudioMuted, fontSize = 11.sp)
            Slider(value = camera.zoom, onValueChange = { v -> updateCameraFrame { it.copy(zoom = v) } }, valueRange = 1f..2.5f)
            Text("Pan X · " + "%.2f".format(camera.panX), color = StudioMuted, fontSize = 11.sp)
            Slider(value = camera.panX, onValueChange = { v -> updateCameraFrame { it.copy(panX = v) } }, valueRange = -0.8f..0.8f)
            Text("Pan Y · " + "%.2f".format(camera.panY), color = StudioMuted, fontSize = 11.sp)
            Slider(value = camera.panY, onValueChange = { v -> updateCameraFrame { it.copy(panY = v) } }, valueRange = -0.8f..0.8f)
            Text("Camera rotation · " + "%.0f".format(camera.rotation) + "°", color = StudioMuted, fontSize = 11.sp)
            Slider(value = camera.rotation, onValueChange = { v -> updateCameraFrame { it.copy(rotation = v) } }, valueRange = -30f..30f)
            OutlinedButton(onClick = {
                updateCameraFrame { it }
                onStatus("Camera keyframe stored at " + formatStudioTime(playheadMs))
            }, modifier = Modifier.fillMaxWidth()) { Text("Add camera keyframe at playhead") }
            Text(
                "Camera and layer sliders auto-update the keyframe at the current playhead. Move the playhead to another time to create a second keyframe; the export interpolates between them.",
                color = StudioMuted, fontSize = 11.sp
            )

            Divider(color = Color.DarkGray)
            Text("SOURCE TRIM", color = StudioAccent, fontSize = 12.sp)
            Text("In: " + formatStudioTime(state.trimStartMs), color = StudioMuted, fontSize = 11.sp)
            Slider(
                value = state.trimStartMs.toFloat(),
                onValueChange = { v ->
                    val start = v.toLong().coerceIn(0L, (state.trimEndMs - 500L).coerceAtLeast(0L))
                    state = state.copy(trimStartMs = start)
                },
                valueRange = 0f..durationMs.coerceAtLeast(1L).toFloat()
            )
            Text("Out: " + formatStudioTime(state.trimEndMs), color = StudioMuted, fontSize = 11.sp)
            Slider(
                value = state.trimEndMs.toFloat(),
                onValueChange = { v ->
                    val end = v.toLong().coerceIn((state.trimStartMs + 500L).coerceAtMost(durationMs), durationMs)
                    state = state.copy(trimEndMs = end)
                },
                valueRange = 0f..durationMs.coerceAtLeast(1L).toFloat()
            )
            Text(
                "Editor exports re-encoded H.264 MP4 with original audio, keyframed camera motion and timed overlay tracks. Export performance and codec support depend on the Android device.",
                color = StudioMuted, fontSize = 11.sp
            )
            Button(
                enabled = !exporting && durationMs > 0L && state.trimEndMs > state.trimStartMs,
                onClick = {
                    exporting = true
                    busyLabel = "Rendering timeline to MP4…"
                    onStatus(busyLabel)
                    scope.launch {
                        try {
                            val target = store.newResultFile("studio")
                            val exported = withContext(Dispatchers.Main) {
                                MotionForgeStudioRenderer.export(context, videoFile, target, state)
                            }
                            onExported(exported)
                            onStatus("Studio export finished · " + exported.name)
                        } catch (e: Exception) {
                            onStatus("Studio export failed: " + (e.message ?: "unsupported codec or media"))
                        } finally {
                            exporting = false
                        }
                    }
                },
                modifier = Modifier.fillMaxWidth()
            ) { Text(if (exporting) "RENDERING…" else "RENDER STUDIO MP4") }
            Text("Project edits save automatically on this phone.", color = StudioMuted, fontSize = 10.sp)
        }
    }
}

private fun formatStudioTime(timeMs: Long): String {
    val safe = timeMs.coerceAtLeast(0L)
    val seconds = safe / 1000L
    val millis = (safe % 1000L) / 100L
    return "%d:%02d.%d".format(seconds / 60L, seconds % 60L, millis)
}

private class KeyframedBitmapOverlay(
    private val bitmap: Bitmap,
    private val layer: MotionForgeLayer,
    private val sourceTimeOffsetUs: Long
) : BitmapOverlay() {
    override fun getBitmap(presentationTimeUs: Long): Bitmap = bitmap

    override fun getOverlaySettings(presentationTimeUs: Long): OverlaySettings {
        val sourceTimeMs = (presentationTimeUs + sourceTimeOffsetUs).coerceAtLeast(0L) / 1000L
        val frame = MotionForgeKeyframes.sample(layer.keyframes, sourceTimeMs)
        val active = sourceTimeMs in layer.startMs..layer.endMs
        return StaticOverlaySettings.Builder()
            .setBackgroundFrameAnchor(frame.x.coerceIn(-1f, 1f), frame.y.coerceIn(-1f, 1f))
            .setOverlayFrameAnchor(0f, 0f)
            .setScale(frame.scale.coerceIn(0.02f, 1.5f), frame.scale.coerceIn(0.02f, 1.5f))
            .setRotationDegrees(frame.rotation.coerceIn(-180f, 180f))
            .setAlphaScale(if (active) frame.opacity.coerceIn(0f, 1f) else 0f)
            .build()
    }

    override fun release() {
        if (!bitmap.isRecycled) bitmap.recycle()
    }
}

private class KeyframedCameraTransformation(
    private val frames: List<MotionForgeCameraKeyframe>,
    private val sourceTimeOffsetUs: Long,
    private val frameWidth: Int,
    private val frameHeight: Int
) : MatrixTransformation {
    override fun getMatrix(presentationTimeUs: Long): Matrix {
        val sourceTimeMs = (presentationTimeUs + sourceTimeOffsetUs).coerceAtLeast(0L) / 1000L
        val frame = MotionForgeKeyframes.sampleCamera(frames, sourceTimeMs)
        val centerX = frameWidth / 2f
        val centerY = frameHeight / 2f
        return Matrix().apply {
            setScale(
                frame.zoom.coerceIn(1f, 2.5f),
                frame.zoom.coerceIn(1f, 2.5f),
                centerX,
                centerY
            )
            postRotate(frame.rotation.coerceIn(-30f, 30f), centerX, centerY)
            postTranslate(
                frame.panX.coerceIn(-0.8f, 0.8f) * frameWidth * 0.5f,
                frame.panY.coerceIn(-0.8f, 0.8f) * frameHeight * 0.5f
            )
        }
    }
}

object MotionForgeStudioRenderer {
    @OptIn(UnstableApi::class)
    suspend fun export(
        context: Context,
        input: File,
        output: File,
        state: MotionForgeStudioState
    ): File {
        if (!input.isFile) throw IOException("The source video is missing.")
        val videoInfo = withContext(Dispatchers.IO) { MotionForgeVideoEditor.info(input) }
        if (videoInfo.width <= 0 || videoInfo.height <= 0) {
            throw IOException("The source video dimensions could not be read.")
        }
        return suspendCancellableCoroutine { continuation ->
        if (!input.isFile) {
            continuation.resumeWithException(IOException("The source video is missing."))
            return@suspendCancellableCoroutine
        }
        if (state.trimEndMs <= state.trimStartMs) {
            continuation.resumeWithException(IOException("Choose a valid trim range."))
            return@suspendCancellableCoroutine
        }

        val overlays = mutableListOf<TextureOverlay>()
        try {
            state.layers.forEach { layer ->
                val bitmap = when {
                    !layer.imagePath.isNullOrBlank() -> loadOverlayBitmap(layer.imagePath)
                    !layer.text.isNullOrBlank() -> renderTextBitmap(layer.text)
                    else -> null
                } ?: return@forEach
                overlays.add(KeyframedBitmapOverlay(bitmap, layer, state.trimStartMs * 1000L))
            }
        } catch (e: Exception) {
            overlays.forEach { try { it.release() } catch (_: Exception) {} }
            continuation.resumeWithException(e)
            return@suspendCancellableCoroutine
        }

        val watermark = MotionForgeLayer(
            name = "AI-generated label",
            text = "AI-GENERATED • MOTIONFORGE",
            startMs = state.trimStartMs,
            endMs = state.trimEndMs,
            keyframes = listOf(
                MotionForgeKeyframe(
                    timeMs = state.trimStartMs,
                    x = 0.76f,
                    y = 0.86f,
                    scale = 0.12f,
                    opacity = 0.9f
                )
            )
        )
        try {
            overlays.add(
                KeyframedBitmapOverlay(
                    renderTextBitmap(watermark.text ?: "AI-GENERATED"),
                    watermark,
                    state.trimStartMs * 1000L
                )
            )
        } catch (e: Exception) {
            overlays.forEach { try { it.release() } catch (_: Exception) {} }
            continuation.resumeWithException(e)
            return@suspendCancellableCoroutine
        }

        val effects = mutableListOf<androidx.media3.common.Effect>()
        if (state.cameraKeyframes.isNotEmpty()) {
            effects.add(
                KeyframedCameraTransformation(
                    state.cameraKeyframes,
                    state.trimStartMs * 1000L,
                    videoInfo.width,
                    videoInfo.height
                )
            )
        }
        if (overlays.isNotEmpty()) effects.add(OverlayEffect(overlays))

        val clipping = MediaItem.ClippingConfiguration.Builder()
            .setStartPositionMs(state.trimStartMs)
            .setEndPositionMs(state.trimEndMs)
            .build()
        val mediaItem = MediaItem.Builder()
            .setUri(input.toUri())
            .setClippingConfiguration(clipping)
            .build()
        val edited = EditedMediaItem.Builder(mediaItem)
            .setEffects(Effects(emptyList(), effects))
            .build()

        val listener = object : Transformer.Listener {
            override fun onCompleted(composition: Composition, exportResult: ExportResult) {
                overlays.forEach { try { it.release() } catch (_: Exception) {} }
                if (continuation.isActive) {
                    if (output.isFile && output.length() > 1024L && exportResult.videoFrameCount > 0) {
                        continuation.resume(output)
                    } else {
                        output.delete()
                        continuation.resumeWithException(IOException("The exporter completed without a valid video file."))
                    }
                } else {
                    output.delete()
                }
            }

            override fun onError(
                composition: Composition,
                exportResult: ExportResult,
                exportException: ExportException
            ) {
                overlays.forEach { try { it.release() } catch (_: Exception) {} }
                output.delete()
                if (continuation.isActive) continuation.resumeWithException(exportException)
            }
        }
        val transformer = try {
            Transformer.Builder(context.applicationContext)
                .setVideoMimeType(MimeTypes.VIDEO_H264)
                .addListener(listener)
                .build()
        } catch (e: Exception) {
            overlays.forEach { try { it.release() } catch (_: Exception) {} }
            continuation.resumeWithException(e)
            return@suspendCancellableCoroutine
        }
        continuation.invokeOnCancellation {
            transformer.cancel()
            overlays.forEach { try { it.release() } catch (_: Exception) {} }
            output.delete()
        }
        try {
            output.parentFile?.mkdirs()
            transformer.start(edited, output.absolutePath)
        } catch (e: Exception) {
            overlays.forEach { try { it.release() } catch (_: Exception) {} }
            output.delete()
            if (continuation.isActive) continuation.resumeWithException(e)
        }
        }
    }

    private fun loadOverlayBitmap(path: String): Bitmap? {
        val source = File(path)
        if (!source.isFile) return null
        val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        BitmapFactory.decodeFile(source.absolutePath, bounds)
        if (bounds.outWidth <= 0 || bounds.outHeight <= 0) return null
        var sample = 1
        while (bounds.outWidth / sample > 1600 || bounds.outHeight / sample > 1600) sample *= 2
        return BitmapFactory.decodeFile(
            source.absolutePath,
            BitmapFactory.Options().apply { inSampleSize = sample; inPreferredConfig = Bitmap.Config.ARGB_8888 }
        )
    }

    private fun renderTextBitmap(text: String): Bitmap {
        val width = 1100
        val padding = 38f
        val paint = TextPaint(Paint.ANTI_ALIAS_FLAG).apply {
            color = android.graphics.Color.WHITE
            textSize = 74f
            typeface = Typeface.create("sans-serif-condensed", Typeface.BOLD)
            setShadowLayer(5f, 2f, 2f, android.graphics.Color.BLACK)
        }
        val layout = StaticLayout.Builder.obtain(text, 0, text.length, paint, width - (padding * 2).toInt())
            .setAlignment(Layout.Alignment.ALIGN_CENTER)
            .setIncludePad(true)
            .setLineSpacing(0f, 1.04f)
            .build()
        val height = (layout.height + padding * 2).toInt().coerceAtMost(900)
        val bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bitmap)
        val bgPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = 0x99090B14.toInt() }
        canvas.drawRoundRect(RectF(10f, 10f, width - 10f, height - 10f), 30f, 30f, bgPaint)
        canvas.save()
        canvas.translate(padding, padding)
        layout.draw(canvas)
        canvas.restore()
        return bitmap
    }
}
