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
}
