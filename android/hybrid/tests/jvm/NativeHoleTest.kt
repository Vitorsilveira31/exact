package exact.android

import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.view.View
import android.widget.FrameLayout
import exact.android.NativeViewHostTest.addNode
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.math.abs
import kotlin.math.roundToInt

/** The hole in the canvas has the edges of the native view behind it, at positions between two pixels. */
internal object NativeHoleTest {
    private const val DENSITY = 2.625f
    private const val W = 400f
    private const val H = 700f
    private const val OPAQUE = 0xFF112233.toInt()

    private val context = Context().apply { resources.displayMetrics.density = DENSITY }
    private val root = FrameLayout(context)
    private val canvasView = ExactCanvasView(context).apply {
        setSizeForTest((W * DENSITY).toInt(), (H * DENSITY).toInt())
    }
    private val scene = SceneState()
    private val host: ExactNativeViewHost

    // A scroller 2 at a fractional place holds the view 3. The box 4 lies over both, in a page that fades.
    private val page = addNode(scene, 1, w = W, h = H, children = intArrayOf(2, 4))
    private val scroller = addNode(
        scene, 2, parentId = 1, x = 10.3f, y = 20.7f, w = 200f, h = 300f, flags = FLAG_SCROLLS, children = intArrayOf(3),
    )
    private val view = addNode(scene, 3, parentId = 2, kind = KIND_NATIVE_VIEW, x = 5.2f, y = 7.4f, w = 100.3f, h = 40.2f)
    private val cover = addNode(scene, 4, parentId = 1, w = W, h = 1f)

    init {
        root.addView(canvasView)
        scene.roots = intArrayOf(1)
        scene.nativeViewIds = hashSetOf(3)
        scene.nativeViewLayoutSeq++
        scene.nativeViewTopologySeq++
        val module = ExactModuleContext(
            androidContext = context, postDelayedHook = { _, _ -> }, removeCallbacksHook = {},
            scheduleFrameHook = {}, cancelFrameHook = {}, postMainHook = { it() },
        )
        host = ExactNativeViewHost(
            context = context, packageName = "dev.exact.test", rootLayout = root, scene = scene,
            canvasView = canvasView, onNativeEvent = { _, _, _, _, _ -> },
            moduleFactory = {
                object : ExactModule(it) {
                    override val views = mapOf(
                        "tile" to ExactNativeFactory { _, _, events ->
                            object : ExactNativeInstance(events) {
                                override val view = View(NativeHoleTest.context)
                                override fun setProps(props: Map<String, String>) {}
                            }
                        },
                    )
                }
            },
            moduleContext = module,
        )
        host.applyTail(
            ByteBuffer.allocate(64).order(ByteOrder.LITTLE_ENDIAN).apply {
                putInt(NATIVE_VIEW_TAIL_MAGIC).put(1.toByte()).putInt(0).putInt(1)
                putInt(3).putInt(4).put("tile".toByteArray()).putInt(2).put("{}".toByteArray())
                flip()
            },
            deltaWhole = true,
        )
    }

    private val viewport get() = (0 until root.childCount).map(root::getChildAt).filterIsInstance<NativeViewport>().single()

    private fun sync() {
        scene.nativeViewLayoutSeq++
        host.sync(failClosed = true)
    }

    /** Where the canvas starts to draw the view, in pixels. It scrolls by whole pixels. */
    private fun origin() = Pair(
        (scroller.x + view.x) * DENSITY - (scroller.scrollX * DENSITY).roundToInt(),
        (scroller.y + view.y) * DENSITY - (scroller.scrollY * DENSITY).roundToInt(),
    )

    /** The window edges of the hole that the canvas cuts now, and what it did for it. */
    private fun hole(): Pair<List<Float>, List<Canvas.DrawOp>> {
        val canvas = Canvas()
        val w = view.width * DENSITY
        val h = view.height * DENSITY
        check(canvasView.nativeViewPunchClipOut!!(canvas, 3, DENSITY, w, h) != ExactCanvasView.PUNCH_SKIP_HIDDEN)
        val (x, y) = origin()
        val move = canvas.ops.singleOrNull { it.op == "translate" }
        val size = canvas.ops.singleOrNull { it.op == "scale" }
        val left = x + (move?.l ?: 0f)
        val top = y + (move?.t ?: 0f)
        return listOf(left, top, left + w * (size?.l ?: 1f), top + h * (size?.t ?: 1f)) to canvas.ops
    }

    private fun holeFits(place: String): List<Int> {
        sync()
        val (left, top) = with(viewport.layoutParams as FrameLayout.LayoutParams) { leftMargin to topMargin }
        val placed = with(viewport.container.layoutParams) { listOf(left, top, left + width, top + height) }
        val cut = hole().first
        check(placed.indices.all { abs(placed[it] - cut[it]) < 0.01f }) { "$place: the view is at $placed, its hole at $cut" }
        return placed
    }

    private fun checkScrollClip() {
        page.opacity = 0.4f
        scroller.clipEnabled = true
        scroller.clipW = scroller.width
        scroller.clipH = scroller.height
        scroller.radiusTL = 40f
        scroller.scrollY = 2f
        sync()
        val order = mutableListOf<Int>()
        canvasView.primitives.clipContent = { canvas, node, _, _ ->
            check(canvas.ops.none { it.op == "translate" && it.t < 0f }) { "The clip moved with the rows" }
            order += node.id
        }
        canvasView.nativeViewPreLayerPunch!!(
            Canvas(), page, W * DENSITY, H * DENSITY, DENSITY, H * DENSITY, 0, { null },
        ) { _, leaf, _, _ -> order += leaf.id }
        check(order == listOf(page.id, scroller.id, view.id)) { "Expected both clips before the hole, got $order" }
    }

    private fun checkGround() {
        fun draw() = check(!root.viewTreeObserver.dispatchOnPreDraw())
        draw()
        val fill = root.background as? GradientDrawable ?: error("No ground behind the native view")
        check(fill.color == Color.WHITE)
        canvasView.isDarkMode = true
        draw()
        check(root.background === fill && fill.color == Color.BLACK)

        view.opacity = 0f
        sync()
        draw()
        check(root.background == null) { "The last hidden view left a ground behind" }
        view.opacity = 1f
        sync()
        draw()
        check(root.background != null)
        val safeArea = GradientDrawable()
        root.background = safeArea
        draw()
        check(root.background === safeArea)
        host.onDestroy()
        check(root.background === safeArea) { "Detaching removed the safe area background" }
        root.background = null
        draw()
        check(root.background == null) { "The ground listener survived teardown" }
    }

    fun runAll() {
        val rest = holeFits("a list at rest")
        val size = rest[2] - rest[0] to rest[3] - rest[1]
        check(size == (263 to 106)) { "the view keeps its rounded size: $size" }
        for (step in 1..40) {
            // The view stays inside the list, and the offsets fall between two pixels.
            scroller.scrollX = step * 0.11f
            scroller.scrollY = step * 0.17f
            val moved = holeFits("a list scrolled by ${scroller.scrollX}, ${scroller.scrollY}")
            check(moved[2] - moved[0] to moved[3] - moved[1] == size) { "a scroll does not resize the view: $moved" }
        }

        // The list now cuts the view at its lower edge, which the canvas rounds in the window.
        scroller.scrollX = 0f
        scroller.scrollY = 0f
        for (step in 0..20) {
            scroller.height = 30f + step * 0.13f
            sync()
            val edge = ((scroller.y + scroller.height) * DENSITY).roundToInt()
            val shown = with(viewport.layoutParams as FrameLayout.LayoutParams) { topMargin + height }
            check(shown == edge) { "the view ends at $shown, the list at $edge" }
            val (bounds, ops) = hole()
            val clip = ops.single { it.op == "clipRect" }
            check(abs(bounds[1] + clip.b - shown) < 0.01f) { "the hole must stop at the last visible pixel" }
        }
        scroller.height = 300f

        // The upper and left edges of a list, and of a box that clips without scrolling, cut the view the same way.
        for (scrolls in listOf(true, false)) {
            scroller.flags = if (scrolls) FLAG_SCROLLS else 0
            scroller.clipEnabled = !scrolls
            for (step in 0..20) {
                val cut = 10f + step * 0.13f
                if (scrolls) {
                    scroller.scrollX = cut
                    scroller.scrollY = cut
                } else {
                    scroller.clipX = cut
                    scroller.clipY = cut
                    scroller.clipW = 90f
                    scroller.clipH = 30f
                }
                sync()
                val edge = if (scrolls) 0f else cut
                val expected = with(scroller) { listOf(((x + edge) * DENSITY).roundToInt(), ((y + edge) * DENSITY).roundToInt()) }
                val shown = with(viewport.layoutParams as FrameLayout.LayoutParams) { listOf(leftMargin, topMargin) }
                check(shown == expected) { "the view starts at $shown, the clip at $expected" }
                if (scrolls) continue
                val end = with(scroller) { ((y + cut + 30f) * DENSITY).roundToInt() }
                val shownEnd = with(viewport.layoutParams as FrameLayout.LayoutParams) { topMargin + height }
                check(shownEnd == end) { "the view ends at $shownEnd, the clip at $end" }
            }
        }
        scroller.clipEnabled = false
        scroller.flags = FLAG_SCROLLS
        scroller.scrollX = 0f

        // A box over the list keeps its own part of the canvas, and the view is clear in the same pixels.
        // The box ends where the layout ends the view, which can be a pixel before the placed view does.
        page.opacity = 0.5f
        cover.bgColor = OPAQUE
        for (radius in listOf(0f, 4f)) {
            cover.radiusTL = radius
            for (step in 0..30) {
                scroller.scrollY = 1.1f + step * 0.17f
                val end = (origin().second + view.height * DENSITY) / DENSITY
                cover.y = end - 30f + step * 0.13f
                cover.height = end - cover.y
                sync()
                val top = viewport.layoutParams.let { (it as FrameLayout.LayoutParams).topMargin }
                val placedEnd = top + viewport.container.layoutParams.height
                val ops = hole().second
                val at = ops.indexOfFirst { it.op == "clipOutRect" || it.op == "clipOutPath" }
                val out = ops[at]
                val from = origin().second + ops.take(at).filter { it.op == "translate" }.sumOf { it.t.toDouble() }.toFloat()
                val seen = Canvas()
                viewport.container.setSizeForTest(viewport.container.layoutParams.width, viewport.container.layoutParams.height)
                viewport.container.draw(seen)
                val cleared = seen.ops.last { it.isClear }
                val edge = (cover.y * DENSITY).roundToInt()
                for ((what, start, stop) in listOf(
                    Triple("canvas", (from + out.t).roundToInt().toFloat(), (from + out.b).roundToInt().toFloat()),
                    Triple("view", top + cleared.t, top + cleared.b),
                )) {
                    check(abs(start - edge) < 0.01f) { "the box starts at $edge, its part of the $what at $start" }
                    check(stop > placedEnd - 0.01f) { "the view ends at $placedEnd, the part of the box in the $what at $stop" }
                }
            }
        }
        page.opacity = 1f
        cover.radiusTL = 0f
        cover.bgColor = 0
        cover.y = 0f
        cover.height = 1f

        // A box with the place and size of the view hides it at every scroll offset, also from a list of its own.
        val twin = addNode(scene, 5, parentId = 2, x = view.x, y = view.y, w = view.width, h = view.height)
        val list = addNode(
            scene, 6, parentId = 1, x = scroller.x, y = scroller.y, w = 200f, h = 300f, flags = FLAG_SCROLLS,
            children = intArrayOf(7),
        )
        val far = addNode(scene, 7, parentId = 6, x = view.x, w = view.width, h = view.height)
        scroller.children = intArrayOf(3, 5)
        page.children = intArrayOf(2, 4, 6)
        scene.nativeViewTopologySeq++
        for (over in listOf(twin, far)) {
            over.bgColor = OPAQUE
            for (step in 1..20) {
                scroller.scrollY = step * 0.17f
                list.scrollY = step * 0.23f
                far.y = view.y + ((list.scrollY * DENSITY).roundToInt() - (scroller.scrollY * DENSITY).roundToInt()) / DENSITY
                sync()
                check(viewport.container.visibility == View.GONE) { "box ${over.id} hides the view at ${scroller.scrollY}" }
            }
            over.bgColor = 0
        }
        scroller.scrollY = 0f

        // The canvas draws a turned or scaled view and its hole around the same centre.
        for (moved in listOf(
            GestureController.TransformState().apply { rotateDeg = 15f },
            GestureController.TransformState().apply { scale = 1.1f },
        )) {
            canvasView.samples = mapOf(3 to moved)
            sync()
            check(hole().second.isEmpty()) { "a view turned by ${moved.rotateDeg} and scaled by ${moved.scale}" }
        }
        canvasView.samples = emptyMap()
        checkScrollClip()
        checkGround()
    }
}
