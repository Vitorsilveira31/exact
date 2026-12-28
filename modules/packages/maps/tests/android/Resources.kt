package android.content.res

import android.util.DisplayMetrics
import java.io.ByteArrayInputStream
import java.io.FileNotFoundException
import java.io.InputStream

class Resources {
    val displayMetrics = DisplayMetrics()
    val configuration = Configuration()
}

class Configuration(@JvmField val uiMode: Int = mode) {
    companion object {
        const val UI_MODE_NIGHT_MASK = 0x30
        const val UI_MODE_NIGHT_YES = 0x20
        var mode = 0x11
    }
}

/** The files of an app. The bytes of a picture are its width and height. */
class AssetManager {
    companion object { val texts = mutableMapOf<String, String>() }

    private val names = listOf("shop", "on").map { "app_assets/$it" + "@2x.png" }
    fun open(name: String): InputStream =
        texts[name]?.byteInputStream() ?: if (name in names) ByteArrayInputStream(byteArrayOf(80, 120)) else throw FileNotFoundException(name)
}
