package ai.motionforge.app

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
