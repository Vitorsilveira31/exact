package android.provider

import android.content.ContentResolver

object Settings {
    object Secure {
        const val TTS_DEFAULT_RATE = "tts_default_rate"
        var chosen = 150
        fun getInt(resolver: ContentResolver, name: String, normal: Int) =
            if (name == TTS_DEFAULT_RATE) chosen else normal
    }
}
