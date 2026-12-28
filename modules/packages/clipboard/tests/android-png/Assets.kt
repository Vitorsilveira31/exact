package android.content.res

import java.io.FileNotFoundException
import java.io.InputStream

class AssetManager {
    val files = HashMap<String, ByteArray>()

    fun open(name: String): InputStream = files[name]?.inputStream() ?: throw FileNotFoundException(name)
}
