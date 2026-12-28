package exact.android

import android.app.Activity
import exact.android.images.ImageStore
import java.nio.ByteBuffer
import java.nio.ByteOrder
import org.junit.Assert.assertEquals
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config

/** The bar of `<video controls>` is a view above the canvas. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "mdpi")
class VideoBarTest {
    private val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val page = FieldScrollLayout(activity)
    private val canvas = ExactCanvasView(
        activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
        { _, _, _ -> }, { _, _ -> }, { _, _, _, _, _ -> }, {},
    )

    private fun node(id: Int, parent: Int, what: Int, children: IntArray) {
        scene.nodes[id] = SceneNode(id).apply {
            parentId = parent
            kind = what
            width = 300f
            height = 200f
            this.children = children
        }
    }

    /** These pages of one outlet, the last one on top. */
    private fun show(vararg pages: Int) {
        node(1, 0, KIND_BOX, pages)
        scene.roots = intArrayOf(1)
        scene.entries.clear()
        scene.entryByNode.clear()
        for ((order, id) in pages.withIndex()) {
            val top = order == pages.lastIndex
            scene.nodes[id]!!.flags = if (top) 0 else FLAG_COVERED
            val entry = SceneEntry(
                visit = id.toLong(), nodeId = id, outlet = 1, colX = 0f, colW = 0f, order = order, modalGroup = 0, column = 0,
                presentation = 0, selected = true, backGuarded = false, isPlaceholder = false,
                isBackTop = top && order > 0, isBackIncoming = !top,
            )
            scene.entries.add(entry)
            scene.entryByNode[id] = entry
        }
    }

    @Test fun aBarComesIntoViewAsTheOldPageGoes() {
        page.addView(canvas)
        activity.setContentView(page)
        val video = ExactVideoHost(activity, page, scene, canvas) { it }
        val back = PredictiveBackController().also { canvas.predictiveBack = it }
        fun change() = back.onPagesChanged(scene, still = false, density = 1f, widthPx = 300f, heightPx = 200f, nowMs = 1000L)
        node(2, 1, KIND_BOX, IntArray(0))
        show(2)
        change()

        node(3, 1, KIND_BOX, intArrayOf(4))
        node(4, 3, KIND_VIDEO, IntArray(0))
        show(2, 3)
        val src = "clip.mp4".toByteArray()
        val tail = ByteBuffer.allocate(80).order(ByteOrder.LITTLE_ENDIAN)
        tail.putInt(ExactVideoHost.VIDEO_TAIL_MAGIC).put(1).putInt(0).putInt(1)
        tail.putInt(4).putInt(ExactVideoHost.FLAG_CONTROLS).put(0).putFloat(1f).putFloat(1f).putFloat(-1f).putInt(src.size).put(src)
        video.applyTail(tail.flip() as ByteBuffer)
        change()
        assertEquals("The old page goes over the new one", true, back.slidesOver)
        // The bar arrives after the motion has begun.
        video.sync()
        val bar = page.getChildAt(page.childCount - 1)
        assertEquals("Under the old page", 0f, bar.alpha, 0f)
        back.stepAnimation(1052L)
        video.syncBars()
        assertEquals("Half way", 0.5f, bar.alpha, 0.02f)
        back.stepAnimation(1105L)
        video.syncBars()
        assertEquals("In its place", 1f, bar.alpha, 0f)
    }
}
