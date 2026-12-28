package exact.android

import android.app.Activity
import java.nio.ByteBuffer
import java.nio.ByteOrder

class SurfaceGlyphs(fonts: ExactFontRegistry)
class ExactFontRegistry
class Primitives { val measurer = Measurer() }
class Measurer { val fonts = ExactFontRegistry() }

abstract class KeyCanvas(context: android.content.Context) : android.view.View(context) {
    var paint: (android.graphics.Canvas) -> Unit = {}
    override fun draw(canvas: android.graphics.Canvas) = paint(canvas)
}

class ExactCanvasView : SurfaceCanvas(android.content.Context()) {
    val scene = Scene()
    val ax = Access()
    val density = 2f
    var revealed = 0
    fun revealField(focus: FieldFocus) { revealed = focus.id }
    val touchSlop = 8
    var draggingScroll = false
    var topId = 4
    /** What the page's own touch pipeline heard. */
    val heard = ArrayList<Int>()
    var goingBack = false
    fun predictiveBackTakes(event: android.view.MotionEvent) = goingBack
    fun hitTest(x: Float, y: Float) = Hit(topId, 2)
    fun restingTransform(id: Int) = Unit
    fun handleTouch(event: android.view.MotionEvent, hit: Hit?) {
        check(if (event.actionMasked == 0) hit?.topId == 0 && hit.scrollId == 2 else hit == null)
        heard.add(event.actionMasked)
        draggingScroll = event.actionMasked == 2 && event.x >= 80f
    }
    val primitives = Primitives()
}

class Hit(val topId: Int, val scrollId: Int) {
    fun scrolling() = Hit(0, scrollId)
}
object ExactPredictiveBack { const val ENABLED = true }
open class MotionOwner
fun isCanvasTargetLive(scene: Scene, id: Int, generation: Int) = !scene.covered

fun Scene.tapPositions(path: LongArray, root: Int, x: Float, y: Float, transform: (Int) -> Unit): LongArray {
    check(path.single() in 4L..5L)
    return longArrayOf(path.single(), (x - 10.0).toBits(), (y - 15.0).toBits())
}

class Access {
    var changes = 0
    var visible = true
    fun isSurfaceExposed() = true
    fun exposedVirtualIds() = if (visible) setOf(4) else emptySet()
    fun sendVirtual(id: Int, type: Int, fill: (android.view.accessibility.AccessibilityEvent) -> Unit) {
        val event = android.view.accessibility.AccessibilityEvent().also(fill)
        check(id == 4 && type == 2048 && event.contentChangeTypes == 2)
        changes++
    }
}

class Scene : CanvasOwner() {
    val keyboardMotion get() = this
    var isMoving = false
    val nodes = mapOf(4 to SceneNode(4, 1), 5 to SceneNode(5, 1))
    var parent = 2
    var covered = false
    fun markAncestors(id: Int, into: MutableSet<Int>) {
        check(id == 4)
        into.add(parent)
    }
    var dirty = 0
    fun markEnclosingRowDirty(id: Int) { dirty = id }
}

class SceneNode(val id: Int, val generation: Int) {
    var flags = 0
    var width = 40f
    var height = 20f
}
class FieldFocus(val id: Int, val generation: Int)

/** Both threads of the host are lists that the test empties. */
class ExactActivity : Activity() {
    val onOwner = ArrayDeque<() -> Unit>()
    val onMain = ArrayDeque<() -> Unit>()
    val owner = Owner()
    var sessionHandle = 1L
    var drains = 0

    inner class Owner {
        fun execute(run: () -> Unit) = onOwner.addLast(run)
    }

    fun postOwnerResult(run: () -> Unit) = onMain.addLast(run)

    fun drainOwner() {
        drains++
    }

    fun nowMs() = 7L

    /** Runs what waits on both threads, the owner's first. */
    fun settle() {
        while (true) (onOwner.removeFirstOrNull() ?: onMain.removeFirstOrNull() ?: return)()
    }
}

/** The page: the canvases it shows, what it posts, and what it hears. */
internal object SurfaceNative {
    var shown: List<ShownSurface> = emptyList()
        set(value) {
            field = value
            changed = true
        }
    var changed = false

    /** The canvases of the scene that the host took last. */
    var scene: List<ShownSurface> = emptyList()
    val heard = ArrayList<String>()
    var asked = 0

    fun takeShown(session: Long): ByteArray? {
        check(session == 1L)
        if (!changed) return null
        changed = false
        val size = shown.sumOf { 20 + it.name.length + it.args.size }
        val rows = ByteBuffer.allocate(size).order(ByteOrder.LITTLE_ENDIAN)
        for (row in shown) {
            rows.putInt(row.node).putInt(row.generation)
            for (field in listOf(row.name.toByteArray(), row.args)) rows.putInt(field.size).put(field)
            rows.putInt(row.pans)
        }
        return rows.array()
    }

    fun report(session: Long, node: Int, generation: Int, failed: Boolean, text: String, nowMs: Long): Boolean {
        check(session == 1L && nowMs == 7L)
        check(++asked < 100) { "The host asks without an end." }
        if (scene.none { it.node == node && it.generation == generation }) return false
        heard.add("$node ${if (failed) "error" else "message"} $text")
        return true
    }
}

object Native {
    val posts = ArrayDeque<Array<String>>()

    fun takeSurfaceMessage(session: Long): Array<String>? {
        check(session == 1L)
        return posts.removeFirstOrNull()
    }
}

const val KEYBOARD_MOTION = true
const val KEY_SURFACES = false
fun ExactCanvasView.commandKeys(id: Int, blur: Boolean) {}
fun ExactCanvasView.keysNode(left: Boolean) = 0
