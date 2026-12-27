package ai.motionforge.app

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class MotionForgeRulesTest {
    @Test
    fun acceptsInstagramReelAndPostLinks() {
        assertTrue(MotionForgeRules.isInstagramVideoUrl("https://www.instagram.com/reel/AbCdEf123/"))
        assertTrue(MotionForgeRules.isInstagramVideoUrl("https://instagram.com/p/AbCdEf123/"))
    }

    @Test
    fun rejectsLookalikeAndUnrelatedHosts() {
        assertFalse(MotionForgeRules.isInstagramVideoUrl("https://instagram.com.evil.example/reel/123"))
        assertFalse(MotionForgeRules.isInstagramVideoUrl("https://example.com/reel/123"))
        assertFalse(MotionForgeRules.isInstagramVideoUrl("javascript:alert(1)"))
    }

    @Test
    fun normalizesOnlyHttpsHostUrls() {
        assertEquals("https://example.hf.space", MotionForgeRules.normalizeHttpsBaseUrl("https://Example.hf.space/"))
        assertNull(MotionForgeRules.normalizeHttpsBaseUrl("http://example.hf.space"))
        assertNull(MotionForgeRules.normalizeHttpsBaseUrl("https://user:pass@example.hf.space"))
        assertNull(MotionForgeRules.normalizeHttpsBaseUrl("https://example.hf.space/path"))
    }
    @Test
    fun rejectsNonHttpsInstagramAndInvalidRouteShapes() {
        assertFalse(MotionForgeRules.isInstagramVideoUrl("http://instagram.com/reel/AbCdEf123/"))
        assertFalse(MotionForgeRules.isInstagramVideoUrl("https://user@instagram.com/reel/AbCdEf123/"))
        assertFalse(MotionForgeRules.isInstagramVideoUrl("https://instagram.com:444/reel/AbCdEf123/"))
        assertFalse(MotionForgeRules.isInstagramVideoUrl("https://www.instagram.com/reel/AbCdEf123/extra"))
    }

    @Test
    fun rejectsProviderUrlsWithAlternatePortsOrPathComponents() {
        assertNull(MotionForgeRules.normalizeHttpsBaseUrl("https://example.hf.space:8443"))
        assertNull(MotionForgeRules.normalizeHttpsBaseUrl("https://example.hf.space/api"))
        assertNull(MotionForgeRules.normalizeHttpsBaseUrl("https://example.hf.space/?token=secret"))
    }

    @Test
    fun convertsHtmlProviderFailuresIntoReadableMessages() {
        val message = MotionForgeRules.providerErrorMessage(
            503,
            "<!doctype html><html><head><title>Service Unavailable</title></head><body><h1>Try again later</h1></body></html>"
        )
        assertTrue(message.contains("HTTP 503"))
        assertTrue(message.contains("Service Unavailable"))
        assertFalse(message.contains("<html"))
    }

    @Test
    fun handlesJsonAndEmptyProviderErrors() {
        assertTrue(
            MotionForgeRules.providerErrorMessage(429, """{"detail":"Queue is full"}""")
                .contains("Queue is full")
        )
        assertTrue(MotionForgeRules.providerErrorMessage(null, "").contains("without details"))
    }

    @Test
    fun explainsCommonProviderHttpFailures() {
        assertTrue(MotionForgeRules.providerErrorMessage(429, "").contains("queue is full"))
        assertTrue(MotionForgeRules.providerErrorMessage(503, "<html><title>Unavailable</title></html>").contains("restarting"))
        assertTrue(MotionForgeRules.providerErrorMessage(504, "gateway timeout").contains("timed out"))
    }

    @Test
    fun normalizesVerySmallAndVeryLargeMediaDimensions() {
        assertTrue(MotionForgeMediaNormalizer.needsNormalization(200, 200))
        assertTrue(MotionForgeMediaNormalizer.needsNormalization(10000, 10000))
        assertTrue(MotionForgeMediaNormalizer.needsNormalization(10000, 200))
        assertFalse(MotionForgeMediaNormalizer.needsNormalization(1280, 720))
    }

    @Test
    fun normalizedDimensionsStayInsideProviderAspectEnvelope() {
        listOf(
            200 to 200,
            10000 to 10000,
            10000 to 200,
            200 to 10000,
            3840 to 2160
        ).forEach { (width, height) ->
            val (outWidth, outHeight) = MotionForgeMediaNormalizer.targetSize(width, height)
            assertTrue(outWidth >= 256 && outHeight >= 256)
            assertTrue(outWidth <= 1920 && outHeight <= 1920)
            val ratio = maxOf(outWidth, outHeight).toFloat() / minOf(outWidth, outHeight).toFloat()
            assertTrue(ratio <= 3.01f)
            assertEquals(0, outWidth % 2)
            assertEquals(0, outHeight % 2)
        }
    }

}
