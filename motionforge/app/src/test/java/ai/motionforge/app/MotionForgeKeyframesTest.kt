package ai.motionforge.app

import org.junit.Assert.assertEquals
import org.junit.Test

class MotionForgeKeyframesTest {
    @Test
    fun interpolatesLayerTransformBetweenKeyframes() {
        val frames = listOf(
            MotionForgeKeyframe(0L, x = -1f, y = 0f, scale = 0.2f, rotation = 0f, opacity = 0.2f),
            MotionForgeKeyframe(1000L, x = 1f, y = 0.5f, scale = 1.0f, rotation = 90f, opacity = 1.0f)
        )
        val middle = MotionForgeKeyframes.sample(frames, 500L)
        assertEquals(0f, middle.x, 0.001f)
        assertEquals(0.25f, middle.y, 0.001f)
        assertEquals(0.6f, middle.scale, 0.001f)
        assertEquals(45f, middle.rotation, 0.001f)
        assertEquals(0.6f, middle.opacity, 0.001f)
    }

    @Test
    fun clampsToFirstAndLastKeyframesOutsideRange() {
        val frames = listOf(
            MotionForgeKeyframe(100L, x = -0.5f),
            MotionForgeKeyframe(900L, x = 0.75f)
        )
        assertEquals(-0.5f, MotionForgeKeyframes.sample(frames, 0L).x, 0.001f)
        assertEquals(0.75f, MotionForgeKeyframes.sample(frames, 2000L).x, 0.001f)
    }

    @Test
    fun upsertReplacesAtSameTimestampAndKeepsOrder() {
        val original = listOf(MotionForgeKeyframe(0L), MotionForgeKeyframe(200L))
        val updated = MotionForgeKeyframes.upsert(original, MotionForgeKeyframe(0L, scale = 0.8f))
        assertEquals(2, updated.size)
        assertEquals(0.8f, updated.first().scale, 0.001f)
    }

    @Test
    fun interpolatesCameraTrack() {
        val frames = listOf(
            MotionForgeCameraKeyframe(0L, panX = -0.5f, zoom = 1f, rotation = 0f),
            MotionForgeCameraKeyframe(2000L, panX = 0.5f, zoom = 2f, rotation = 20f)
        )
        val middle = MotionForgeKeyframes.sampleCamera(frames, 1000L)
        assertEquals(0f, middle.panX, 0.001f)
        assertEquals(1.5f, middle.zoom, 0.001f)
        assertEquals(10f, middle.rotation, 0.001f)
    }

    @Test
    fun studioStateRoundTripsLayersAndCameraKeyframes() {
        val state = MotionForgeStudioState(
            trimStartMs = 250L,
            trimEndMs = 4500L,
            layers = listOf(
                MotionForgeLayer(
                    id = "layer-1",
                    name = "cutout",
                    imagePath = "/tmp/cutout.png",
                    startMs = 100L,
                    endMs = 3000L,
                    keyframes = listOf(
                        MotionForgeKeyframe(100L, x = -0.4f),
                        MotionForgeKeyframe(1500L, x = 0.7f, scale = 0.8f)
                    )
                )
            ),
            cameraKeyframes = listOf(
                MotionForgeCameraKeyframe(0L),
                MotionForgeCameraKeyframe(2000L, panY = 0.2f, zoom = 1.6f)
            )
        )
        val decoded = decodeStudioState(encodeStudioState(state))
        assertEquals(state.trimStartMs, decoded.trimStartMs)
        assertEquals(state.trimEndMs, decoded.trimEndMs)
        assertEquals(1, decoded.layers.size)
        assertEquals(2, decoded.layers.first().keyframes.size)
        assertEquals(2, decoded.cameraKeyframes.size)
        assertEquals(0.7f, decoded.layers.first().keyframes.last().x, 0.001f)
    }
}
