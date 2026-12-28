package exact.android

import android.view.View
import android.view.ViewGroup
import android.view.inspector.WindowInspector

open class ExactActivity {
    var activityResumed = true
    val scene = Scene()
    val owner = Owner()
    var sessionHandle = 17L
}

class ExactDocumentActivity : ExactActivity()
class ExactCanvasView(activity: ExactActivity) : View(activity) { var renderRootOverride = 0 }
class Scene(var revision: Long = 23)

class Owner {
    var busy = false
    var before: () -> Unit = {}
    fun post(run: () -> Unit): Boolean {
        before()
        if (!busy) run()
        return true
    }
}

object Bridge {
    var calls = 0
    fun matches(handle: Long, revision: Long, root: Int, path: String): Boolean {
        calls++
        if (path == "/error") throw UnsatisfiedLinkError()
        return handle == 17L && revision == 23L && root == 0 && path == "/"
    }
}

fun exercise(shown: (String) -> Boolean) {
    Bridge.calls = 0
    val activity = ExactActivity()
    val canvas = ExactCanvasView(activity)
    val root = ViewGroup(canvas)
    WindowInspector.root = root
    check(shown("/"))
    check(!shown("/other"))
    root.focused = false
    check(!shown("/"))
    root.focused = true
    activity.activityResumed = false
    check(!shown("/"))
    activity.activityResumed = true
    canvas.isDirty = true
    check(!shown("/"))
    canvas.isDirty = false
    WindowInspector.root = ExactCanvasView(ExactDocumentActivity())
    check(!shown("/"))
    check(Bridge.calls == 2)
    WindowInspector.root = root
    activity.owner.before = { root.focused = false }
    check(!shown("/"))
    root.focused = true
    activity.owner.before = { activity.scene.revision++ }
    check(!shown("/"))
    activity.scene.revision = 23
    activity.owner.before = { canvas.renderRootOverride = 42 }
    check(!shown("/"))
    canvas.renderRootOverride = 0
    activity.owner.before = { canvas.isDirty = true }
    check(!shown("/"))
    canvas.isDirty = false
    activity.owner.before = { activity.activityResumed = false }
    check(!shown("/"))
    activity.activityResumed = true
    activity.owner.before = { activity.sessionHandle++ }
    check(!shown("/"))
    activity.sessionHandle = 17
    activity.owner.before = {}
    check(!shown("/error"))
    activity.owner.busy = true
    check(!shown("/"))
}
