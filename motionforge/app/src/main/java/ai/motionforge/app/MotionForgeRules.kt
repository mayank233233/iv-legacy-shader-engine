package ai.motionforge.app

import java.net.URI
import java.util.Locale

object MotionForgeRules {
    fun isInstagramVideoUrl(value: String): Boolean {
        return try {
            val uri = URI(value.trim())
            val scheme = uri.scheme?.lowercase(Locale.ROOT)
            val host = uri.host?.lowercase(Locale.ROOT) ?: return false
            val trustedHost = host == "instagram.com" || host == "www.instagram.com"
            val path = uri.path ?: ""
            val validPath = path.matches(Regex("^/(reel|reels|p|tv)/[A-Za-z0-9_-]+/?$"))
            trustedHost &&
                uri.userInfo == null &&
                (uri.port == -1 || uri.port == 443) &&
                scheme == "https" &&
                validPath
        } catch (_: Exception) {
            false
        }
    }

    fun normalizeHttpsBaseUrl(value: String): String? {
        return try {
            val uri = URI(value.trim())
            val host = uri.host ?: return null
            if (!uri.scheme.equals("https", ignoreCase = true)) return null
            if (uri.userInfo != null || uri.query != null || uri.fragment != null) return null
            if (uri.port != -1 && uri.port != 443) return null
            if (uri.path != null && uri.path.isNotEmpty() && uri.path != "/") return null
            val port = ""
            "https://" + host.lowercase(Locale.ROOT) + port
        } catch (_: Exception) {
            null
        }
    }
}
