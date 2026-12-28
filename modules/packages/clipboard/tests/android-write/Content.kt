package android.content

import android.os.Build
import android.os.PersistableBundle

abstract class Context {
    abstract fun <T> getSystemService(type: Class<T>): T

    companion object {
        const val CLIPBOARD_SERVICE = "clipboard"
    }
}

class ClipboardManager {
    var clip: ClipData? = null

    /** The system's refusal ends an app that does not catch it. */
    fun setPrimaryClip(value: ClipData) {
        check(Thread.currentThread().name != "main") { "wrote on the main thread" }
        val item = value.getItemAt(0)
        val width = if (Build.VERSION.SDK_INT < 30) Charsets.UTF_16LE else Charsets.UTF_8
        val sent = listOfNotNull(item.text, item.htmlText).sumOf { it.toString().toByteArray(width).size }
        check(sent < (1 shl 20)) { "data parcel size $sent bytes" }
        clip = value
    }
}

class ClipDescription {
    var extras: PersistableBundle? = null
}

class ClipData private constructor(private val item: Item) {
    class Item(val text: CharSequence, val htmlText: String?)

    val description = ClipDescription()
    fun getItemAt(index: Int) = listOf(item)[index]

    companion object {
        @JvmStatic
        fun newPlainText(label: CharSequence, text: CharSequence) = ClipData(Item(text, null))

        @JvmStatic
        fun newHtmlText(label: CharSequence, text: CharSequence, html: String) = ClipData(Item(text, html))
    }
}
