package exact.android

import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
import android.graphics.RectF
import android.os.Bundle
import android.text.Spanned
import android.text.StaticLayout
import android.view.KeyEvent
import android.view.accessibility.AccessibilityNodeInfo
import java.lang.reflect.Proxy
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Base64

/** The pills of a Markdown text: their rows, a selection, a copy, a press and their width. */
object AtomsTest {
    private const val TEXT = 7
    private const val ICON = "https://example.com/sam.png"
    private const val SAM = "[Sam Lee](who:1)"

    private fun same(expected: Any?, actual: Any?, label: String) {
        if (expected != actual) throw AssertionError("$label: expected <$expected>, got <$actual>")
    }

    private fun bytes(size: Int, write: ByteBuffer.() -> Unit): ByteArray =
        ByteBuffer.allocate(size).order(ByteOrder.LITTLE_ENDIAN).apply(write).array()

    /** The runs of "Ask ", "Sam Lee", " now ", "tag" and " ok", 20 dp tall for the pills. */
    private val wire = Base64.getEncoder().encodeToString(
        bytes(5 * 28) {
            for ((length, size) in listOf(4 to 16f, 7 to 20f, 5 to 16f, 3 to 20f, 3 to 16f)) {
                putInt(length).putFloat(size)
                repeat(5) { putInt(0) }
            }
        },
    ) + "\n" + """[[4,7,"3 -1 2 ",0,"$ICON","$SAM",1,-1,[287454207,1146447615],null,null,0,0,"Sam \"S\" Lee",[1,4,20]],""" +
        """[16,3,"3 0 0 ",3,"","[tag](tag:n)",0,4,null,null,null,0,2,""]]"""

    private fun scene() = SceneState().apply {
        nodes[TEXT] = SceneNode(TEXT).apply {
            kind = KIND_TEXT
            text = "Ask Sam Lee now tag ok"
        }
    }

    private fun SceneState.tail(removed: List<Int>, dark: Boolean?, magic: String = "ATOM", data: String = wire) {
        val body = data.toByteArray()
        val buf = ByteBuffer.wrap(
            bytes(12 + 4 * removed.size + if (dark == null) 0 else 9 + body.size) {
                put(magic.toByteArray()).putInt(removed.size)
                removed.forEach(::putInt)
                putInt(if (dark == null) 0 else 1)
                if (dark != null) putInt(TEXT).put(if (dark) 1 else 0).putInt(body.size).put(body)
            },
        ).order(ByteOrder.LITTLE_ENDIAN)
        readAtoms(buf)
        same(if (magic == "ATOM") 0 else buf.limit(), buf.remaining(), "the bytes after the table")
    }

    private fun rows() {
        val scene = scene()
        val node = scene.nodes.getValue(TEXT)
        scene.tail(emptyList(), dark = false, magic = "EXBB")
        same(null, node.atoms, "another table")

        scene.tail(emptyList(), dark = false)
        val (sam, tag) = checkNotNull(node.atoms).pills
        same(listOf(4, 11, 16, 19), listOf(sam.start, sam.end, tag.start, tag.end), "the places of the labels")
        same(listOf(SAM, "Sam \"S\" Lee"), listOf(sam.source, sam.name), "the source and the name")
        same(listOf(0xFF112233.toInt(), 0x1F767680), listOf(sam.ink, sam.fill), "the light colours")
        same(listOf(true, false), listOf(sam.pressable, tag.pressable), "only a kind with a role hears a press")
        same(listOf(40, 6), listOf(sam.pixels(2f), small.pixels(2f)), "an icon's size in pixels")
        same(setOf(TEXT), scene.imageNodesByUrl[ICON], "the text that waits for the icon")

        scene.tail(emptyList(), dark = true)
        val dark = node.atoms!!.pills[0]
        same(listOf(0xFF445566.toInt(), 0x3D767680), listOf(dark.ink, dark.fill), "the dark colours")

        scene.tail(listOf(TEXT), dark = null)
        same(null, node.atoms, "a text without pills")
        same(null, scene.imageNodesByUrl[ICON], "an icon that no text draws")

        scene.tail(emptyList(), dark = false, data = """["kinds","faces",[]]""")
        checkNotNull(node.fieldAtoms)
        same(null, node.atoms, "a field table has no Markdown runs")
        scene.tail(listOf(TEXT), dark = null)
        same(null, node.fieldAtoms, "a field without pills")
    }

    /** An icon of 3 dp. */
    private val small = Atom(org.json.JSONArray("""[0,1,"0 3 0 ",0,"a","b",0,-1,null,null,null,0,0,""]"""), false, 20f)

    private fun selection() {
        val scene = scene()
        val node = scene.nodes.getValue(TEXT)
        scene.tail(emptyList(), dark = false)
        fun word(at: Int) = checkNotNull(SelectedText.word(node.text, at) { scene.atomAround(node, it) })
        same("Sam", "${SelectedText.word(node.text, 5)}", "without the places of the pills a word splits a label")
        same("Sam Lee", "${word(5)}", "a word of a pill takes the pill")
        word(0).run {
            extend(6)
            same("Ask Sam Lee", "$this", "a finger that enters a pill takes it whole")
            move(false, 4)
            same("Ask ", "$this", "one step passes the pill")
            move(false, 5)
            same("Ask Sam Lee", "$this", "and the next one takes it again")
            move(true, 9)
            same("Sam Lee", "$this", "the other end stays outside of the pill")
            move(true, 11)
            same("Sam Lee", "$this", "a pill stays when the start passes the end")
        }
        same("k $SAM now [tag](tag:n) o", scene.atomSource(node, 2, 21), "a copy gives the source")
        same("now", scene.atomSource(node, 12, 15), "a copy without a pill")

        val paragraph = SceneNode(1).apply {
            kind = KIND_TEXT
            children = intArrayOf(2, TEXT)
        }
        scene.nodes[1] = paragraph
        scene.nodes[2] = SceneNode(2).apply {
            kind = KIND_TEXT
            text = "First "
        }
        same(10..17, scene.atomAround(paragraph, 12), "a pill after another run")
        same(null, scene.atomAround(paragraph, 5), "the place of the pill in its own run")
        same("st Ask $SAM now", scene.atomSource(paragraph, 3, 21), "a copy of two runs")
    }

    private fun press(tag: Int) {
        same(tag, ATOM_PRESS, "the event that the engine reads")
        val scene = scene()
        val node = scene.nodes.getValue(TEXT)
        scene.tail(emptyList(), dark = false)
        val sam = node.atoms!!.pills[0]
        same("4 20 0\n$SAM", sam.event(0), "a press")
        same("4 20 5\n$SAM", sam.event(KeyEvent.META_SHIFT_ON or KeyEvent.META_ALT_ON), "a press with keys")
        same("4 20 10\n$SAM", sam.event(KeyEvent.META_CTRL_ON or KeyEvent.META_META_ON), "a press with the other keys")
        same(listOf(sam, null, null, null), listOf(0x02040000, 0x02040001, 0x02040002, 0x2000).map { scene.atomNamed(node, it)?.second }, "the actions of a screen reader")
    }

    /** The pills are drawn at 40 and 160 pixels, at two pixels to the dp, in a text with a padding of 5 dp. */
    private fun hit() {
        val scene = scene()
        val node = scene.nodes.getValue(TEXT)
        node.fieldHints = FieldHints(0, 0, left = 5f)
        scene.tail(emptyList(), dark = false)
        val spans = node.atoms!!.pills.mapIndexed { at, pill ->
            AtomSpan(LabelPaint(0), pill.room, pill.room.label, 500, 2f, pill).apply {
                val left = 40f + 120f * at
                box.set(left, 0f, left + 80f, 30f)
            }
        }
        val text = Proxy.newProxyInstance(javaClass.classLoader, arrayOf(Spanned::class.java)) { _, method, _ ->
            when (method.name) {
                "getSpans" -> spans.toTypedArray()
                "length" -> node.text.length
                else -> error(method.name)
            }
        } as Spanned
        node.cachedLayout = StaticLayout.Builder.obtain(text, 0, node.text.length, LabelPaint(0), 500).build()
        fun at(x: Float, y: Float) = CanvasHitResult().takeIf { it.pressAtom(node, 100f, 200f, x, y, node.shownHeight) }

        node.width = 65f
        node.height = 15f
        node.motion = CanvasMotion(0, 0, (2f.toBits() shl 1) or 68, 0f, 0f, 1f, null)
        check(at(64f, 5f)?.hasPan == true)
        val hit = checkNotNull(at(26f, 5f)) { "a press on a pill" }
        check(!hit.hasPan)
        same(SAM, hit.atom?.source, "the pill under the finger")
        same(listOf(125f, 200f, 40f, 15f), listOf(hit.pressableX, hit.pressableY, hit.pressableW, hit.pressableH), "its box")
        same(25f to 0f, hit.pressableBoxX to hit.pressableBoxY, "its place in the text")
        same(listOf(null, null, null), listOf(at(24f, 5f), at(26f, 16f), at(90f, 5f)), "beside it, below it and on a silent pill")
        node.flags = node.flags or FLAG_DISABLED
        same(null, at(26f, 5f), "a disabled text")
    }

    /** Every letter is 10 pixels wide and a capital 8 tall. */
    private fun width() {
        fun wide(room: String, limit: Int): Int {
            val read = checkNotNull(AtomRoom.read(room))
            return AtomSpan(LabelPaint(0), read, read.label, limit, 2f).getSize(LabelPaint(0), null, 0, 1, null)
        }
        same(70 + 12, wide("3 0 0 Sam Lee", 500), "the label and its insets")
        same(70 + 12 + 4 + 8, wide("3 -1 2 Sam Lee", 500), "an icon as tall as the capitals")
        same(70 + 12 + 4 + 18, wide("3 9 2 Sam Lee", 500), "an icon with a size")
        same(60, wide("3 0 0 Sam Lee", 60), "no wider than its line")
        same(null, AtomRoom.read("Sam Lee"), "a run without a room")
    }

    @JvmStatic
    fun main(args: Array<String>) {
        rows()
        selection()
        press(args.single().toInt())
        hit()
        width()
    }
}

/** What `AtomCanvasTest` asks of the canvas. */
internal object PillCanvas {
    /** The parts of a drawing in their order: the fills of the pills, the highlight and the letters. */
    fun layers(canvas: ExactCanvasView, node: SceneNode): List<String> {
        val layers = mutableListOf<String>()
        fun add(layer: String, paint: Paint) {
            if (paint.color ushr 24 != 0 && layer !in layers) layers.add(layer)
        }
        val target = object : Canvas() {
            override fun drawRoundRect(box: RectF, rx: Float, ry: Float, paint: Paint) = add("fill", paint)
            override fun drawPath(path: Path, paint: Paint) = add("highlight", paint)
            override fun drawText(text: String, x: Float, y: Float, paint: Paint) = add("letters", paint)
        }
        canvas.drawNodeBody(target, node, node.width, node.height, childrenCanCache = false)
        return layers
    }

    fun select(canvas: ExactCanvasView, id: Int, end: Int): Boolean = canvas.accessibilityNodeProvider.performAction(
        id, AccessibilityNodeInfo.ACTION_SET_SELECTION,
        Bundle().apply {
            putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_START_INT, 0)
            putInt(AccessibilityNodeInfo.ACTION_ARGUMENT_SELECTION_END_INT, end)
        },
    )

    fun hit(scene: SceneState, x: Float, y: Float): CanvasHitResult = hitTestScene(scene, 0, { null }, x, y)
}
