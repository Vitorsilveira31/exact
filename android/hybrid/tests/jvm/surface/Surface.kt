package dev.exact.shell

import android.app.Activity

open class ExactWorldSurface(activity: Activity, val name: String, val listener: Listener) {
    interface Listener {
        fun onReady()

        fun onFailure(message: String)

        fun onRecord(json: String)
    }

    val calls = ArrayList<String>()
    var answer = POST_ACCEPTED

    init {
        check(activity.javaClass.simpleName == "ExactActivity")
    }

    fun postMessage(text: String) = answer.also { if (it == POST_ACCEPTED) calls.add("post $text") }

    fun onStart() = note("start")

    fun onStop() = note("stop")

    fun onPause() = note("pause")

    fun onResume() = note("resume")

    fun onDestroy() = note("destroy")

    fun onWindowFocusChanged(hasFocus: Boolean) = note("focus $hasFocus")

    fun onTrimMemory(level: Int) = note("trim $level")

    protected fun note(call: String) {
        calls.add(call)
    }

    companion object {
        const val POST_ACCEPTED = 0
        const val POST_FULL = 1
        const val POST_OVERSIZED = 2
        const val POST_CLOSED = 3
    }
}

class ExactAppSurface(activity: Activity, name: String, listener: Listener, private val heard: Runnable, glyphs: Any) :
    ExactWorldSurface(activity, name, listener) {
    interface Glyphs {
        fun draw(name: String, weight: Int, italic: Boolean, size: Float, text: String?): ByteArray?
    }
    private val messages = ArrayDeque<String>()

    init {
        opened.add(this)
    }

    fun setArgs(args: ByteArray) = note("args ${String(args)}")

    val edits = ArrayList<String>()
    fun setRenderScale(scale: Float) = note("scale $scale")

    val events = ArrayList<String>()
    fun pointer(action: Int, slot: Int, x: Float, y: Float) { events.add("$action/$slot $x,$y") }
    fun pinch(action: Int, x: Float, y: Float, scale: Float) { events.add("pinch $action $x $scale") }
    fun wheel(x: Float, y: Float, dx: Float, dy: Float) { events.add("wheel $x $dy") }
    fun dispatchKeyEvent(event: android.view.KeyEvent) = event.keyCode != UNCLAIMED && events.add("key ${event.action} ${event.keyCode}")
    val readers = ArrayList<Boolean>()
    fun setReading(value: Boolean) { readers.add(value) }
    var description: String? = null
    fun describe(text: String) {
        description = text
        heard.run()
    }
    fun takeDescription() = description.also { description = null }

    fun takeMessage(): String? = messages.removeFirstOrNull()

    /** The app's type sends `text`. */
    fun sends(text: String) {
        messages.addLast(text)
        heard.run()
    }

    companion object {
        const val UNCLAIMED = 4
        val opened = ArrayList<ExactAppSurface>()
    }
}

object ExactSurfaceText {
    @JvmStatic fun text(target: ExactAppSurface, text: String, from: Int, to: Int) =
        target.edits.add(if (from == -1 && to == -1) text else "[$from,$to]$text")

    @JvmStatic fun delete(target: ExactAppSurface, before: Int, after: Int, points: Boolean) =
        target.edits.add("delete $before $after $points")
}
