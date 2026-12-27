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
        val detail = if (raw.isBlank()) "" else {
            var message = raw
            val isHtml = raw.startsWith("<") ||
                raw.contains("<html", ignoreCase = true) ||
                raw.contains("<!doctype", ignoreCase = true)
            if (isHtml) {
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
                    else -> "The provider host returned an HTML error page."
                }
            } else {
                val jsonMessage = Regex("(?is)\"(?:detail|message|error|description)\"\\s*:\\s*\"(.*?)\"")
                    .find(raw)?.groupValues?.get(1)
                if (!jsonMessage.isNullOrBlank()) message = jsonMessage
            }
            if (message.length > 180) message = message.take(180).trimEnd() + "…"
            message
        }

        val statusHint = when (statusCode) {
            400 -> "The provider rejected the request. Check that the selected inputs and generation mode are supported."
            404 -> "The provider endpoint was not found. Its hosted app may have changed or restarted."
            413 -> "The provider rejected an upload because it was too large."
            429 -> "The provider is rate-limiting requests or its queue is full. Wait before trying again."
            500 -> "The provider encountered an internal generation error."
            502, 503 -> "The provider host is unavailable or restarting. Wait a little and retry."
            504 -> "The provider timed out while processing the request. A long generation may still have been running."
            else -> null
        }
        val prefix = if (statusCode != null) "Provider HTTP $statusCode" else "Provider error"
        return buildString {
            append(prefix)
            if (!detail.isNullOrBlank()) append(": ").append(detail)
            if (statusHint != null) append(if (detail.isNullOrBlank()) ": " else " — ").append(statusHint)
            if (detail.isNullOrBlank() && statusHint == null) append(": The service returned no explanation.")
            if (statusCode == null && detail.isNullOrBlank()) append(": The provider reported an error without details.")
            if (raw.startsWith("<") || raw.contains("<html", ignoreCase = true) || raw.contains("<!doctype", ignoreCase = true)) {
                append(" (HTML response converted to text.)")
            }
        }
    }

}
