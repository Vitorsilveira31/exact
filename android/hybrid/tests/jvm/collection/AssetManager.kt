package android.content.res

import java.io.File

class AssetManager(private val folder: File) {
    fun open(name: String) = folder.resolve(name).inputStream()
}
