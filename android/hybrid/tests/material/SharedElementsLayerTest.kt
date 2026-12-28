package exact.android

import android.app.Activity
import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.HardwareRenderer
import android.graphics.PixelFormat
import android.graphics.RenderNode
import android.media.ImageReader
import android.view.View
import exact.android.images.ImageStore
import java.nio.ByteBuffer
import java.nio.ByteOrder
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

/** What the screen shows of an element that flies to another place. */
@RunWith(RobolectricTestRunner::class)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
@Config(sdk = [36], manifest = Config.NONE, qualifiers = "mdpi")
class SharedElementsLayerTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val page = FieldScrollLayout(activity)
    private val canvas = ExactCanvasView(
        activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
        { _, _, _ -> }, { _, _ -> }, { _, _, _, _, _ -> }, {},
    )
    private val fields = ExactFieldHost(
        activity, activity.packageName, page, scene, canvas, onDispatchText = { _, _, _, _, _, _ -> },
        onDispatchEnd = { _, _, _, _, _, _ -> }, onDispatchFocus = { _, _, _, _ -> },
    )
    private val window = RenderNode("window").apply { setPosition(0, 0, 400, 100) }
    private val reader = ImageReader.newInstance(400, 100, PixelFormat.RGBA_8888, 1)
    private val renderer = HardwareRenderer().apply {
        setSurface(reader.surface)
        setContentRoot(window)
    }

    private fun node(id: Int, left: Float, across: Float, colour: Int) = SceneNode(id).apply {
        parentId = if (id == 1) 0 else 1
        kind = KIND_BOX
        x = left
        width = across
        height = 40f
        bgColor = colour
        scene.nodes[id] = this
    }

    /** A box with the shared name `label`. */
    private fun label(id: Int, left: Float) = node(id, left, 40f, Color.GREEN).also { share(it, "label") }

    private fun share(node: SceneNode, shared: String) {
        val name = shared.toByteArray()
        val record = ByteBuffer.allocate(5 + name.size).order(ByteOrder.LITTLE_ENDIAN)
        record.put(0x26).putInt(name.size).put(name).rewind()
        scene.shared.read(scene, node, record)
    }

    /** The colours at these places, 20 from the top. */
    private fun colours(vararg across: Int): List<Int> {
        page.draw(window.beginRecording())
        window.endRecording()
        val limit = System.nanoTime() + 20_000_000_000
        while (renderer.createRenderRequest().setWaitForPresent(true).syncAndDraw() and HardwareRenderer.SYNC_FRAME_DROPPED != 0) {
            assertTrue("The renderer draws no frame", System.nanoTime() < limit)
            Thread.sleep(2)
        }
        return reader.acquireNextImage().use { frame ->
            val plane = frame.planes[0]
            across.map { x ->
                fun channel(i: Int) = plane.buffer.get(20 * plane.rowStride + x * plane.pixelStride + i).toInt() and 255
                Color.rgb(channel(0), channel(1), channel(2))
            }
        }
    }

    private fun show() {
        page.addView(canvas)
        activity.setContentView(page)
        controller.windowFocusChanged(true)
        scene.shared.view = canvas
        scene.shared.commit(scene, false)
        val across = View.MeasureSpec.makeMeasureSpec(400, View.MeasureSpec.EXACTLY)
        page.measure(across, View.MeasureSpec.makeMeasureSpec(100, View.MeasureSpec.EXACTLY))
        page.layout(0, 0, 400, 100)
    }

    private fun close() {
        renderer.destroy()
        reader.close()
        images.shutdown()
        controller.pause().stop().destroy()
    }

    /** A picture of 200 by 100 with a magenta square in its middle, between two green strips. */
    private fun photo(id: Int, left: Float, across: Float, down: Float, fit: Int, parent: Int = 1) = node(id, left, across, 0).apply {
        parentId = parent
        kind = KIND_IMAGE
        imageUrl = "https://example.com/photo-$id.png"
        height = down
        objectFit = fit
        share(this, "photo")
    }

    private val pixels = Bitmap.createBitmap(200, 100, Bitmap.Config.ARGB_8888).also {
        for (y in 0 until 100) for (x in 0 until 200) it.setPixel(x, y, if (x in 50 until 150) Color.MAGENTA else Color.GREEN)
    }

    /** Fly the photo from a square of 40 to a box of 160 by 80, and stop half way: at 100, in a box of 100 by 60. */
    private fun halfWay(from: Int, to: Int, opacity: Float = 1f) {
        val root = node(1, 0f, 400f, Color.WHITE).also { it.height = 100f }
        val small = photo(2, 0f, 40f, 40f, from)
        root.children = intArrayOf(2)
        scene.roots = intArrayOf(1)
        show()
        // The large photo has another source, which is never decoded here.
        scene.shared.picture(small, pixels)
        scene.shared.leave(scene, intArrayOf(2))
        scene.nodes.remove(2)
        val large = photo(3, 200f, 160f, 80f, to)
        large.opacity = opacity
        root.children = intArrayOf(3)
        scene.shared.commit(scene, false)
        large.layoutSample = doubleArrayOf(100.0, 0.0, 100.0, 60.0)
        scene.markEnclosingRowDirty(large.id)
        canvas.layoutFrame()
    }

    @Test fun aFlyingPhotoIsCroppedAndNeverStretched() {
        halfWay(FIT_COVER, FIT_COVER)
        // The picture is 120 by 60 there, so its green strips are 20 wide. Stretched to the box they would be 25
        // wide, and the stretched thumbnail would have none.
        val shown = listOf(Color.GREEN, Color.GREEN, Color.MAGENTA, Color.MAGENTA, Color.GREEN, Color.WHITE)
        assertEquals(shown, colours(102, 117, 123, 177, 183, 205))
        assertEquals("one photo", listOf(Color.WHITE, Color.WHITE), colours(20, 300))
        close()
    }

    @Test fun aFlyingPhotoGoesFromOneFitToTheOther() {
        halfWay(FIT_COVER, FIT_CONTAIN)
        // The picture is 120 by 60 at one end of the way and 100 by 50 at the other: 110 by 55 here.
        val shown = listOf(Color.GREEN, Color.GREEN, Color.MAGENTA, Color.MAGENTA, Color.GREEN)
        assertEquals(shown, colours(102, 120, 125, 175, 180))
        close()
    }

    @Test fun aFlyingPhotoGoesFromOneOpacityToTheOther() {
        halfWay(FIT_COVER, FIT_COVER, opacity = 0.5f)
        val seen = colours(150).single()
        assertEquals(255, Color.red(seen))
        assertTrue("0.75 over white is 64, not ${Color.green(seen)}", Color.green(seen) in 58..70)
        close()
    }

    @Test fun aPhotoFadesInWhereItIs() {
        val root = node(1, 0f, 400f, Color.WHITE).also { it.height = 100f }
        val photo = photo(2, 0f, 160f, 80f, FIT_COVER)
        root.children = intArrayOf(2)
        scene.roots = intArrayOf(1)
        show()
        scene.shared.picture(photo, pixels)
        assertEquals(listOf(Color.MAGENTA), colours(80))
        scene.shared.fading[photo.id] = 0f
        scene.markEnclosingRowDirty(photo.id)
        canvas.layoutFrame()
        assertEquals("before the first frame of the fade", listOf(Color.WHITE), colours(80))
        close()
    }

    @Test fun aFlyingElementPassesOverAField() {
        val root = node(1, 0f, 400f, Color.WHITE)
        label(2, 180f)
        root.children = intArrayOf(2)
        scene.roots = intArrayOf(1)
        show()

        // The label moves to the left end, and a field takes the rest of the row.
        val field = node(4, 60f, 300f, Color.MAGENTA).apply { kind = KIND_FIELD }
        scene.editableIds.add(field.id)
        scene.shared.leave(scene, intArrayOf(2))
        scene.nodes.remove(2)
        val label = label(3, 0f)
        root.children = intArrayOf(label.id, field.id)
        scene.shared.commit(scene, false)
        fields.sync(darkMode = false)
        val across = View.MeasureSpec.makeMeasureSpec(400, View.MeasureSpec.EXACTLY)
        page.measure(across, View.MeasureSpec.makeMeasureSpec(100, View.MeasureSpec.EXACTLY))
        page.layout(0, 0, 400, 100)

        fun move(to: DoubleArray?) {
            label.layoutSample = to
            scene.markEnclosingRowDirty(label.id)
            canvas.layoutFrame()
        }
        move(doubleArrayOf(180.0, 0.0, 40.0, 40.0))
        assertEquals("over the field", listOf(Color.WHITE, Color.GREEN, Color.MAGENTA), colours(20, 200, 300))
        move(doubleArrayOf(90.0, 0.0, 40.0, 40.0))
        assertEquals("on its way", listOf(Color.WHITE, Color.GREEN, Color.MAGENTA), colours(20, 110, 200))
        move(null)
        assertEquals("in its place", listOf(Color.GREEN, Color.MAGENTA, Color.MAGENTA), colours(20, 110, 200))

        close()
    }
}
