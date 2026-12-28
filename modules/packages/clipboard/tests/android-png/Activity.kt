package android.app

import android.content.ClipboardManager
import android.content.ContentResolver
import android.content.Context
import android.content.Intent
import android.content.res.AssetManager
import java.io.File
import java.nio.file.Files

class Activity : Context() {
    val clipboard = ClipboardManager()
    val isDestroyed = false
    val isFinishing = false
    override val applicationContext get() = this
    override val packageName = "dev.exact.picture"
    override val contentResolver = ContentResolver()
    override val cacheDir: File = Files.createTempDirectory("picture").toFile()
    override val filesDir: File = Files.createTempDirectory("files").toFile()
    override val assets = AssetManager()

    fun requestPermissions(names: Array<String>, code: Int): Unit = error("Unexpected permission")
    fun startActivityForResult(intent: Intent, code: Int): Unit = error("Unexpected activity")
    fun finishActivity(code: Int): Unit = error("Unexpected activity")

    @Suppress("UNCHECKED_CAST")
    override fun <T> getSystemService(type: Class<T>): T = clipboard.takeIf(type::isInstance) as T
}
