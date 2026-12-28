package android.content

import android.content.res.AssetManager
import java.io.File

open class Context(folder: File) {
    val filesDir = File(folder, "files")
    val assets = AssetManager(folder)
}
