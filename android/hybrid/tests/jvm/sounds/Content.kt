package android.content

import android.media.AudioManager
import java.io.InputStream

open class Context {
    val assets = Assets()
    fun <T> getSystemService(type: Class<T>): T = type.cast(AudioManager())
}

class Assets {
    fun open(name: String): InputStream {
        check(name == "app_assets/kick.wav")
        return ByteArray(3).inputStream()
    }
}
