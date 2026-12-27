package ai.motionforge.app

import android.content.Context
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.net.Uri
import android.os.Handler
import android.os.Looper
import androidx.media3.common.MediaItem
import androidx.media3.common.MimeTypes
import androidx.media3.common.util.UnstableApi
import androidx.media3.transformer.Effects
import androidx.media3.effect.Presentation
import androidx.media3.transformer.Composition
import androidx.media3.transformer.EditedMediaItem
import androidx.media3.transformer.ExportException
import androidx.media3.transformer.ExportResult
import androidx.media3.transformer.Transformer
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicReference
import android.media.MediaCodec
import android.media.MediaExtractor
import android.media.MediaFormat
import android.media.MediaMuxer
import android.media.MediaMetadataRetriever
import java.io.File
import java.io.IOException
import java.nio.ByteBuffer

data class VideoInfo(val durationMs: Long, val width: Int, val height: Int)

object MotionForgeVideoEditor {
    fun info(file: File): VideoInfo {
        val retriever = MediaMetadataRetriever()
        try {
            retriever.setDataSource(file.absolutePath)
            val duration = retriever.extractMetadata(MediaMetadataRetriever.METADATA_KEY_DURATION)?.toLongOrNull() ?: 0L
            val width = retriever.extractMetadata(MediaMetadataRetriever.METADATA_KEY_VIDEO_WIDTH)?.toIntOrNull() ?: 0
            val height = retriever.extractMetadata(MediaMetadataRetriever.METADATA_KEY_VIDEO_HEIGHT)?.toIntOrNull() ?: 0
            return VideoInfo(duration, width, height)
        } finally {
            retriever.release()
        }
    }

    @Throws(IOException::class)
    fun trim(input: File, output: File, startMs: Long, endMs: Long) {
        if (!input.isFile) throw IOException("The source video no longer exists")
        if (startMs < 0 || endMs <= startMs) throw IOException("Choose a valid trim range")
        val extractor = MediaExtractor()
        var muxer: MediaMuxer? = null
        var muxerStarted = false
        try {
            extractor.setDataSource(input.absolutePath)
            val trackMap = mutableMapOf<Int, Int>()
            var hasVideo = false
            for (track in 0 until extractor.trackCount) {
                val format = extractor.getTrackFormat(track)
                val mime = format.getString(MediaFormat.KEY_MIME) ?: continue
                if (mime.startsWith("video/") || mime.startsWith("audio/")) {
                    if (mime.startsWith("video/")) hasVideo = true
                    trackMap[track] = -1
                }
            }
            if (!hasVideo) throw IOException("The selected file has no supported video track")
            muxer = MediaMuxer(output.absolutePath, MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4)
            for (track in trackMap.keys.toList()) {
                trackMap[track] = muxer.addTrack(extractor.getTrackFormat(track))
            }
            trackMap.keys.forEach { extractor.selectTrack(it) }
            extractor.seekTo(startMs * 1000L, MediaExtractor.SEEK_TO_PREVIOUS_SYNC)
            val buffer = ByteBuffer.allocateDirect(8 * 1024 * 1024)
            val info = MediaCodec.BufferInfo()
            val endUs = endMs * 1000L
            var baseTimeUs = -1L
            muxer.start()
            muxerStarted = true
            while (true) {
                val sourceTrack = extractor.sampleTrackIndex
                val sampleTime = extractor.sampleTime
                if (sourceTrack < 0 || sampleTime < 0 || sampleTime > endUs) break
                val destinationTrack = trackMap[sourceTrack]
                if (destinationTrack != null) {
                    buffer.clear()
                    val size = extractor.readSampleData(buffer, 0)
                    if (size < 0) break
                    if (size > buffer.capacity()) throw IOException("A video frame exceeds the safe export buffer")
                    if (baseTimeUs < 0) baseTimeUs = sampleTime
                    info.offset = 0
                    info.size = size
                    info.presentationTimeUs = (sampleTime - baseTimeUs).coerceAtLeast(0L)
                    info.flags = extractor.sampleFlags
                    buffer.position(0)
                    buffer.limit(size)
                    muxer.writeSampleData(destinationTrack, buffer, info)
                }
                if (!extractor.advance()) break
            }
            if (baseTimeUs < 0) throw IOException("No video samples were found in the selected range")
        } finally {
            if (muxerStarted) {
                try { muxer?.stop() } catch (_: Exception) { }
            }
            try { muxer?.release() } catch (_: Exception) { }
            extractor.release()
            if (!output.exists() || output.length() < 1024L) output.delete()
        }
    }
}


/**
 * Adapts unusual source dimensions to the provider's documented media envelope.
 * Originals are never overwritten. Normal-size inputs are passed through unchanged.
 */
@OptIn(UnstableApi::class)
object MotionForgeMediaNormalizer {
    private const val MAX_EDGE = 1920
    private const val MIN_EDGE = 256
    private const val MAX_ASPECT = 3f

    fun targetSize(sourceWidth: Int, sourceHeight: Int): Pair<Int, Int> {
        require(sourceWidth > 0 && sourceHeight > 0) { "Media dimensions must be positive" }
        val sourceRatio = sourceWidth.toDouble() / sourceHeight.toDouble()
        val scale = minOf(
            MAX_EDGE.toDouble() / sourceWidth,
            MAX_EDGE.toDouble() / sourceHeight,
            if (minOf(sourceWidth, sourceHeight) < MIN_EDGE) {
                MIN_EDGE.toDouble() / minOf(sourceWidth, sourceHeight)
            } else 1.0
        )
        var width = (sourceWidth * scale).toInt().coerceAtLeast(2)
        var height = (sourceHeight * scale).toInt().coerceAtLeast(2)
        if (sourceRatio > MAX_ASPECT) {
            width = MAX_EDGE
            height = (MAX_EDGE / MAX_ASPECT).toInt()
        } else if (sourceRatio < 1.0 / MAX_ASPECT) {
            height = MAX_EDGE
            width = (MAX_EDGE / MAX_ASPECT).toInt()
        }
        if (minOf(width, height) < MIN_EDGE) {
            if (width <= height) width = MIN_EDGE else height = MIN_EDGE
        }
        width = (width / 2) * 2
        height = (height / 2) * 2
        return width.coerceAtLeast(2) to height.coerceAtLeast(2)
    }

    fun needsNormalization(width: Int, height: Int): Boolean {
        if (width <= 0 || height <= 0) return true
        val short = minOf(width, height)
        val long = maxOf(width, height)
        return short < MIN_EDGE || long > MAX_EDGE ||
            long.toDouble() / short.toDouble() > MAX_ASPECT
    }

    @Throws(IOException::class)
    fun normalizeImage(input: File, output: File): File {
        val bounds = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        BitmapFactory.decodeFile(input.absolutePath, bounds)
        val sourceWidth = bounds.outWidth
        val sourceHeight = bounds.outHeight
        if (sourceWidth <= 0 || sourceHeight <= 0) throw IOException("Cannot read image dimensions")
        if (!needsNormalization(sourceWidth, sourceHeight) && input.length() < 5L * 1024L * 1024L) return input

        val sample = BitmapFactory.Options()
        var sampleSize = 1
        while (sourceWidth / (sampleSize * 2) >= 2048 || sourceHeight / (sampleSize * 2) >= 2048) {
            sampleSize *= 2
        }
        sample.inSampleSize = sampleSize
        val decoded = BitmapFactory.decodeFile(input.absolutePath, sample)
            ?: throw IOException("Could not decode the selected image")
        val (targetWidth, targetHeight) = targetSize(sourceWidth, sourceHeight)
        val canvasBitmap = Bitmap.createBitmap(targetWidth, targetHeight, Bitmap.Config.ARGB_8888)
        try {
            val canvas = Canvas(canvasBitmap)
            canvas.drawColor(Color.BLACK)
            val scale = minOf(targetWidth.toFloat() / decoded.width, targetHeight.toFloat() / decoded.height)
            val drawWidth = decoded.width * scale
            val drawHeight = decoded.height * scale
            val left = (targetWidth - drawWidth) / 2f
            val top = (targetHeight - drawHeight) / 2f
            canvas.drawBitmap(
                decoded, null,
                android.graphics.RectF(left, top, left + drawWidth, top + drawHeight),
                Paint(Paint.FILTER_BITMAP_FLAG)
            )
            output.parentFile?.mkdirs()
            output.outputStream().use { stream ->
                if (!canvasBitmap.compress(Bitmap.CompressFormat.JPEG, 94, stream)) {
                    throw IOException("Could not encode normalized image")
                }
            }
        } finally {
            decoded.recycle()
            canvasBitmap.recycle()
        }
        if (!output.isFile || output.length() == 0L) throw IOException("Image normalization failed")
        return output
    }

    @Throws(IOException::class)
    fun normalizeVideo(context: Context, input: File, output: File, width: Int, height: Int): File {
        val (targetWidth, targetHeight) = targetSize(width, height)
        if (!needsNormalization(width, height)) return input
        output.parentFile?.mkdirs()
        val latch = CountDownLatch(1)
        val failure = AtomicReference<Throwable?>(null)
        val transformerRef = AtomicReference<Transformer?>(null)
        val start = Runnable {
            try {
                val effect = Presentation.createForWidthAndHeight(
                    targetWidth, targetHeight, Presentation.LAYOUT_SCALE_TO_FIT
                )
                val edited = EditedMediaItem.Builder(MediaItem.fromUri(Uri.fromFile(input)))
                    .setEffects(Effects(emptyList(), listOf(effect)))
                    .build()
                val listener = object : Transformer.Listener {
                    override fun onCompleted(composition: Composition, result: ExportResult) {
                        latch.countDown()
                    }
                    override fun onError(composition: Composition, result: ExportResult, exception: ExportException) {
                        failure.set(exception)
                        latch.countDown()
                    }
                }
                val transformer = Transformer.Builder(context)
                    .setVideoMimeType(MimeTypes.VIDEO_H264)
                    .addListener(listener)
                    .build()
                transformerRef.set(transformer)
                transformer.start(edited, output.absolutePath)
            } catch (error: Throwable) {
                failure.set(error)
                latch.countDown()
            }
        }
        Handler(Looper.getMainLooper()).post(start)
        if (!latch.await(10, TimeUnit.MINUTES)) {
            Handler(Looper.getMainLooper()).post { transformerRef.get()?.cancel() }
            output.delete()
            throw IOException("Video dimension conversion timed out")
        }
        failure.get()?.let {
            output.delete()
            throw IOException("Could not convert video to provider-compatible dimensions: " + (it.message ?: it.javaClass.simpleName), it)
        }
        if (!output.isFile || output.length() < 1024L) {
            output.delete()
            throw IOException("Video conversion did not produce a valid MP4")
        }
        return output
    }
}
