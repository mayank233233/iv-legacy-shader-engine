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
    fun providerErrorMessage(statusCode: Int?, responseBody: String?): String {
        val raw = responseBody.orEmpty().trim()
        if (raw.isBlank()) {
            return if (statusCode != null) "Provider request failed (HTTP $statusCode). The service returned no explanation."
            else "The provider reported a generation error without details."
        }

        var message = raw
        if (raw.startsWith("<") || raw.contains("<html", ignoreCase = true) || raw.contains("<!doctype", ignoreCase = true)) {
            val title = Regex("(?is)<title[^>]*>(.*?)</title>").find(raw)?.groupValues?.get(1)
            val textOnly = raw
                .replace(Regex("(?is)<(script|style)[^>]*>.*?</\\1>"), " ")
                .replace(Regex("(?s)<[^>]+>"), " ")
                .replace("&nbsp;", " ")
                .replace("&amp;", "&")
                .replace("&quot;", "\"")
                .replace("&#39;", "'")
                .replace(Regex("\\s+"), " ")
                .trim()
            message = when {
                !title.isNullOrBlank() -> title.replace(Regex("<[^>]+>"), "").trim()
                textOnly.isNotBlank() -> textOnly
                else -> "The provider or its hosting proxy returned an HTML error page."
            }
            if (message.length > 220) message = message.take(220).trimEnd() + "…"
            if (message.isBlank()) message = "The provider or its hosting proxy returned an HTML error page."
        } else {
            // Prefer a useful JSON error field over exposing a raw response payload.
            val jsonMessage = Regex("(?is)\"(?:detail|message|error|description)\"\\s*:\\s*\"(.*?)\"")
                .find(raw)?.groupValues?.get(1)
            if (!jsonMessage.isNullOrBlank()) message = jsonMessage
            if (message.length > 220) message = message.take(220).trimEnd() + "…"
        }

        val prefix = if (statusCode != null) "Provider HTTP $statusCode: " else "Provider: "
        return prefix + message + if (raw.startsWith("<") || raw.contains("<html", ignoreCase = true)) {
            " (The service returned a web page instead of the expected API response.)"
        } else ""
    }

}
