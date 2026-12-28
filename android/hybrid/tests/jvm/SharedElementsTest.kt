package exact.android

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Matrix
import android.graphics.RectF
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder

/** Shared elements fly between their places, on changes that the engine sent. */
object SharedElementsTest {
    private const val RED = 0xFFFF0000.toInt()
    private const val BLUE = 0xFF0000FF.toInt()

    /** Set a field that only the test's double has. */
    private fun double(type: String, field: String, value: Any) = Class.forName(type).getField(field).set(null, value)
    private fun along(part: Double) = double("exact.android.LayoutNative", "part", part)
    private fun animations(on: Boolean) = double("android.animation.ValueAnimator", "enabled", on)

    private fun same(expected: Any?, actual: Any?, label: String) {
        if (expected != actual) throw AssertionError("$label: expected <$expected>, got <$actual>")
    }

    @JvmStatic
    fun main(args: Array<String>) {
        val buf = ByteBuffer.wrap(File(args.single()).readBytes()).order(ByteOrder.LITTLE_ENDIAN)
        fun field() = ByteArray(buf.int).also { buf.get(it) }
        var scene = SceneState()
        var step = ""
        fun change(expected: String, part: Double = 0.0, still: Boolean = false) {
            step = field().decodeToString()
            same(expected, step, "step")
            along(part)
            // The last tail of these scenes. `motion(transition="none")` adds it.
            scene.applyDelta(if (still) field() + "TMXE".toByteArray() else field())
        }
        fun frame(part: Double) {
            along(part)
            scene.layoutMotion.doFrame(0)
            scene.shared.fades?.doFrame(0)
        }
        fun named(testId: String) = scene.nodes.values.single { it.testId == testId && !isCovered(scene, it) }

        /** The boxes in the air, with the corner and the background that each has now. */
        fun air(): List<String> {
            val out = ArrayList<String>()
            val canvas = Canvas()
            scene.shared.draw(scene, canvas, 1f) { node, width, height ->
                same(true, scene.shared.hides(node), "$step draws the element once")
                val m = FloatArray(9)
                Matrix().also { canvas.getMatrix(it) }.getValues(m)
                val scale = m[Matrix.MSCALE_X]
                val box = listOf(m[Matrix.MTRANS_X], m[Matrix.MTRANS_Y], width * scale, height * scale, node.radiusTL * scale)
                out.add(box.joinToString(" ") { Math.round(it).toString() } + " " + Integer.toHexString(node.bgColor))
            }
            return out
        }

        change("start")
        same(emptyList<String>(), air(), "nothing flies at the start")

        // The third card is 160 down the list. Its page has the picture at the top.
        val small = Bitmap.createBitmap(10, 8, Bitmap.Config.ARGB_8888)
        val large = Bitmap.createBitmap(39, 20, Bitmap.Config.ARGB_8888)
        same(small, scene.shared.picture(named("card-2"), small), "the card has its own image")
        change("card-2")
        same(listOf("0 160 100 80 10 ffff0000"), air(), "the picture starts as the card")
        same(small, scene.shared.picture(named("photo"), null), "the card's image until the page has its own")
        same(large, scene.shared.picture(named("photo"), large), "then the page's image")
        frame(0.5)
        same(listOf("0 80 245 140 5 ff800080"), air(), "half way")
        val picture = named("photo")
        same(BLUE to 0f, picture.bgColor to picture.radiusTL, "drawing leaves the element as it is")

        // Back turns it round from where it is. The change is the first moment of the way back.
        change("back")
        same(listOf("0 80 245 140 5 ff800080"), air(), "Back starts from the same place")
        frame(0.5)
        same(listOf("0 120 173 110 8 ffc00040"), air(), "half way back")
        same(large, scene.shared.picture(named("card-2"), small), "the sharper image on the way to a small box")
        frame(1.0)
        same(small, scene.shared.picture(named("card-2"), small), "the card's image where it lands")
        same(emptyList<String>(), air(), "the card has landed")
        same(false, scene.shared.hides(named("card-2")), "the card shows in its place")
        same(RED, named("card-2").bgColor, "with its own colour")

        // Nothing flies to a card that has left the window of the list.
        change("card-2")
        frame(1.0)
        named("photo").let { same(false, it.animatingLayout, "the page has landed") }
        val list = scene.nodes.values.single { it.testId == "list" }
        list.scrollY = 300f
        change("back")
        same(emptyList<String>(), air(), "the card is out of view")
        list.scrollY = 0f

        // With animations off, each change is complete at once.
        animations(false)
        change("card-1", 0.5)
        same(emptyList<String>(), air(), "no flight with animations off")
        same(false, scene.shared.flying, "and none that stops the preview of the next Back")
        change("back", 0.5)
        same(emptyList<String>(), air(), "no flight back")
        animations(true)

        // A page that covers the flight carries it on.
        change("card-2")
        frame(0.5)
        change("again")
        same(listOf("0 80 245 140 5 ff800080"), air(), "the new page's picture starts from the flight")
        frame(1.0)
        change("back")
        frame(1.0)

        // A Back gesture let go of the page at half its size.
        scene.shared.held = floatArrayOf(0.5f, 20f, 30f)
        change("back")
        same(listOf("20 30 195 100 0 ff0000ff"), air(), "the picture starts from the page under the finger")
        frame(1.0)

        // An update that skips its transitions starts no flight, nor one out of a page that Back let go of.
        change("card-2", still = true)
        same(false to false, scene.shared.flying to named("photo").animatingLayout, "the picture is in its place")
        scene.shared.held = floatArrayOf(0.5f, 20f, 30f)
        change("back", still = true)
        same(false to false, scene.shared.flying to named("card-2").animatingLayout, "the card is in its place")
        same(null, scene.shared.held, "the page is let go")
        change("card-2")
        same(listOf("0 160 100 80 10 ffff0000"), air(), "the next update flies from the card")
        frame(1.0)
        change("back")
        frame(1.0)

        // A dialog has a window of its own.
        change("card-0")
        frame(1.0)
        named("photo").let { it.flags = it.flags or FLAG_DIALOG_ROOT }
        scene.shared.commit(scene, false)
        change("back")
        same(emptyList<String>(), air(), "nothing flies out of a dialog")

        // Two elements have one name, and another holds a field. A name moves on from an element that stays.
        change("still")
        change("flip")
        same(listOf("0 50 100 50 0 ffff0000"), air(), "only the tag flies")
        same(true, named("tagged").animatingLayout, "to the element that has its name now")
        frame(1.0)
        change("flip")
        val back = listOf("0 200 50 50 0 ff0000ff", "0 250 200 50 0 ff0000ff")
        same(back, air().sorted(), "back to the one that stayed, and to a box without a field")
        change("back")

        // On one screen a box takes the place of another.
        change("open")
        same(emptyList<String>(), air(), "another page shares nothing")
        change("box")
        same(listOf("0 0 100 100 0 ffff0000"), air(), "the box starts small")
        frame(0.5)
        same(listOf("0 0 200 200 0 ff800080"), air(), "the box half way")
        change("box")
        same(listOf("0 0 200 200 0 ff800080"), air(), "the box turns round")
        scene.shared.land(scene)
        same(emptyList<String>(), air(), "a landed box flies no more")
        change("back")
        change("card-3")
        same(1, air().size, "the next flight")
        scene.shared.clear()
        same(emptyList<String>(), air(), "cleared")
        change("back")

        // A label moves from the middle of its row to the start of the field's. The middle of its leading edge
        // travels, and the label has its new size from the start.
        scene = SceneState()
        change("start")
        change("edit")
        val scaled = "155 190 79 45 0 0"
        same(listOf("0 235 100 40 0 0", "155 110 44 25 0 0", scaled, "191 155 44 25 0 0"), air().sorted(), "labels leave")
        for (still in listOf("none", "zero")) {
            same(false, named(still).animatingLayout, "a label with the transition $still is in its place at once")
        }
        fun duration(testId: String) = Class.forName("exact.android.LayoutNative")
            .getMethod("duration", Int::class.java).invoke(null, named(testId).id) as Double
        same(300L, Math.round(duration("label") * 1000), "a label with a transition uses its time")
        same(250L, Math.round(duration("title") * 1000), "and one without the time of a flight")
        val query = named("query")
        same(false, query.animatingLayout, "the field is in its place at once")
        same(52f to 338f, query.shownX to query.shownWidth, "beside the label")
        frame(0.5)
        same(true, "78 110 44 25 0 0" in air(), "half way at the same size")
        change("edit")
        val turned = listOf("233 145 79 45 0 0", "78 100 79 45 0 0")
        same(turned, air().filter { it.endsWith(" 79 45 0 0") }.sorted(), "labels turn round at their new size")

        // A Back gesture that starts during a flight ends it. The label keeps its own transition for the next move.
        change("edit")
        scene.shared.land(scene)
        same(false, scene.shared.flying || named("label").animatingLayout, "the label has landed")
        change("shift")
        same(0f to 60f, named("label").let { it.shownX to it.x }, "it moves on from where it landed")
        same(300L, Math.round(duration("label") * 1000), "in the time of its transition")
        same(false, scene.shared.flying, "as any other element does")
        change("edit")
        change("leave")
        same(20f, named("kept").run { fontSize }, "the label that stays has its new size")
        same(false, scene.shared.flying, "a label in the same place does not fly")

        // A photo opens over its list. Its picture of 200 by 100 fills the thumbnail and fits into the large box.
        scene = SceneState()
        change("start")

        /** Each photo in the air: its box, the place of its picture on the screen, its corner and its opacity. */
        fun photos(): List<String> {
            val out = ArrayList<String>()
            val canvas = Canvas()
            scene.shared.draw(scene, canvas, 1f) { node, width, height ->
                val m = FloatArray(9)
                Matrix().also { canvas.getMatrix(it) }.getValues(m)
                val scale = m[Matrix.MSCALE_X]
                val at = scene.shared.place(node, 200f, 100f, width, height, 1f)
                    ?: RectF().also { fitImage(it, node.objectFit, 200f, 100f, width, height, 1f) }
                val box = listOf(m[Matrix.MTRANS_X], m[Matrix.MTRANS_Y], width * scale, height * scale).map { Math.round(it) }
                val picture = listOf(at.left, at.top, at.width(), at.height()).map { Math.round(it * scale) }
                val look = "${Math.round(node.radiusTL * scale)} ${Math.round(node.opacity * 100)}"
                if (node.imageUrl.substringAfterLast('/').substringBefore('.') == "photo") out.add("$box $picture $look") else out.add("strip $box $picture")
            }
            return out.sorted()
        }
        fun photo() = photos().filter { !it.startsWith("strip") }
        val thumbnail = "[0, 260, 130, 130] [-65, 0, 260, 130] 20 100"
        val middle = "[0, 130, 260, 218] [-44, 22, 348, 174] 10 75"
        change("cell-2")
        same(listOf(thumbnail), photo(), "the photo starts as the thumbnail")
        same(listOf("strip [0, 400, 90, 90] [-45, 0, 180, 90]"), photos() - photo().toSet(), "a cut picture without a transition")
        frame(0.5)
        same(listOf(middle), photo(), "half way, with the crop of its box and in its own proportions")
        same(300L, Math.round(duration("large") * 1000), "in the time of its transition")
        same(1f to FIT_CONTAIN, named("large").let { it.opacity to it.objectFit }, "drawing leaves the photo as it is")
        same(null, scene.shared.place(named("large"), 200f, 100f, 390f, 306f, 1f), "and so is its picture at rest")

        // Back turns it round, and the next press turns that round. One photo is in the air each time.
        change("close")
        same(listOf(middle), photo(), "Back starts from the same picture")
        frame(1.0)
        same(emptyList<String>(), photo(), "the thumbnail has landed")
        change("cell-2")
        change("close")
        change("cell-2")
        same(listOf(thumbnail), photo(), "opened, closed and opened at once")
        frame(1.0)
        same(emptyList<String>(), photo(), "no copy stays behind")
        same(1f, scene.shared.opacity(named("large").id), "and the photo shows")
        change("close")
        frame(1.0)

        // The upper part of the thumbnail is scrolled out of view, so the photo fades in where it is.
        val grid = named("grid")
        grid.scrollY = 300f
        change("cell-2")
        fun fade(testId: String) = named(testId).let { scene.shared.opacity(it.id) to scene.shared.hides(it) }
        same(emptyList<String>(), photo(), "a cut thumbnail does not fly")
        same(0f to false, fade("large"), "the photo begins to fade in")
        same(false, named("large").animatingLayout, "in its place from the first frame")
        frame(0.5)
        same(0.5f to false, fade("large"), "half way in")
        same(0.5f, scene.shared.faded(named("large").id, null)!!.opacity, "as the canvas draws it")
        frame(1.0)
        same(1f to false, fade("large"), "the photo is there")
        same(null, scene.shared.faded(named("large").id, null), "without a layer")
        change("close")
        same(listOf("[0, 0, 390, 306] [0, 56, 390, 195] 0 50"), photo(), "the thumbnail shows whole again")
        frame(1.0)

        // The list cuts the lower part of this one, both ways.
        change("cell-3")
        same(0f to false, fade("large"), "the photo fades in")
        frame(1.0)
        change("close")
        same(0f to false, fade("thumb-3"), "the thumbnail fades in")
        same(emptyList<String>(), photo(), "and does not fly")
        frame(1.0)

        // A thumbnail that is out of view, and then animations off.
        named("grid").scrollY = 200f
        change("cell-0")
        same(0f to false, fade("large"), "nothing to fly from")
        animations(false)
        frame(0.5)
        same(1f to false, fade("large"), "a fade ends when animations are turned off")
        change("close")
        named("grid").scrollY = 200f
        change("cell-0")
        same(1f to false, fade("large"), "and none starts")
        animations(true)
        same(false, buf.hasRemaining(), "steps left over")
        println("SharedElementsTest passed")
    }

    private fun isCovered(scene: SceneState, node: SceneNode): Boolean {
        var at: SceneNode? = node
        while (at != null) {
            if (at.isCovered) return true
            at = scene.nodes[at.parentId]
        }
        return false
    }
}
