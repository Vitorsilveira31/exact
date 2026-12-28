package exact.android

import java.io.File
import java.util.concurrent.Semaphore
import java.util.concurrent.TimeUnit

class ExactActivity(folder: File) : android.content.Context(folder) {
    val isDestroyed = false
    var isFinishing = false
    var message = ""
    var shown = false
    lateinit var dismiss: () -> Unit
    fun runOnUiThread(action: () -> Unit) = action()
    fun finish() { isFinishing = true }
}

fun main(args: Array<String>) {
    System.load(args[0])
    val assets = File(args[1])
    val app = Native.appCreate(assets.resolve("app.plan").readBytes())
    check(app != 0L)
    val incomplete = assets.resolve("incomplete").apply { mkdir() }
    for (name in listOf("app.plan", "app.collection")) {
        val window = ExactActivity(incomplete)
        val result = window.openRelease { _, _ ->
            window.bindCollection(app)
            error("Opened without $name")
        }
        check(result == 0L)
        check(window.shown && window.message.contains("read")) { window.message }
        window.dismiss()
        check(window.isFinishing)
        if (name == "app.plan") assets.resolve(name).copyTo(incomplete.resolve(name))
    }
    val activity = ExactActivity(assets)
    val wake = Semaphore(0)
    val waker = object : AuthFenceWaker {
        override fun onAuthFenceWake() = wake.release()
    }
    fun open(id: Long) = activity.openRelease { _, _ ->
        activity.bindCollection(app)
        Native.createInApp(app, id, true, false, "/", null, null, 390f, 844f, 16f,
            0f, 0f, 0f, 0f, false, Measurer, waker)
    }
    val h = open(1)
    check(h != 0L && activity.filesDir.resolve("exact/com.example.notes").isDirectory)
    check(Native.takeDelta(h) == null)
    do {
        check(wake.tryAcquire(10, TimeUnit.SECONDS))
    } while (!Native.syncAuthFence(h, 0) || Native.takeDelta(h) == null)
    check(open(2) == 0L)
    check(activity.shown && !activity.isFinishing)
    check(activity.message == "the collection `notes` cannot open: store is busy; retry") { activity.message }
    activity.dismiss()
    check(activity.isFinishing)
    Native.destroy(h)
    Native.appDestroy(app)
    check(runCatching { activity.bindCollection(0) }.exceptionOrNull() is IllegalStateException)
    val declaration = assets.resolve("app.collection").readBytes()
    val refused = runCatching { CollectionNative.bind(0, declaration, activity.filesDir.path) }
    check(refused.exceptionOrNull() is IllegalStateException)
}
