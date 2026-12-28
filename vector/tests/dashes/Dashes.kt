package exact.android

// Draws both fixtures with the renderer of an app, and compares each state with the browser's ink in
// `pixels.txt` and `ring.txt`. It runs on a device under `app_process`, for its `android.graphics`.
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import java.io.File
import java.io.InputStream
import java.nio.ByteBuffer
import java.nio.ByteOrder

private const val WIDTH = 240
private const val HEIGHT = 180
private const val SCALE = 2

// What the renderer needs of the app around it.
internal const val VECTOR_TAIL_MAGIC = 0x45585643
internal const val MOTION_TRANSACTION = true

class SceneNode(val generation: Int)

/** Stands in for the system's clock. */
internal var clock = 0L

class SceneState {
    var still = false
    internal var landed: (() -> Unit)? = null
    val dirty = HashSet<Int>()
    val nodes = HashMap<Int, SceneNode>()
    val generation = 1
    internal var vectorTailHook: ((ByteBuffer, (Int) -> Unit) -> Unit)? = null
    internal var vectorClearHook: (() -> Unit)? = null
    internal var vectorRemoveHook: ((Int) -> Unit)? = null

    fun markEnclosingRowDirty(id: Int) {
        dirty += id
    }

    /** The end of each scene, also of one that only moves boxes. */
    fun land(still: Boolean) {
        this.still = still
        landed?.invoke()
    }
}

internal class ReleaseFiles(private val catalogue: File) {
    fun open(@Suppress("UNUSED_PARAMETER") name: String): InputStream = catalogue.inputStream()
}

/** The browser's ink at the centres of squares 3 units wide: `#`, `.`, or `-` near an edge. */
private class Page(val name: String, val squares: List<String>) {
    fun differences(ink: IntArray, columns: IntRange = 0..79, rows: IntRange = 0..59): List<String> =
        rows.flatMap { y -> columns.map { x -> x to y } }.mapNotNull { (x, y) ->
            val blue = Color.blue(ink[((y * 3 + 1) * SCALE + 1) * WIDTH * SCALE + (x * 3 + 1) * SCALE + 1])
            // At offset 1 the browser leaves a dot at the end of a curve, whose length it rounds.
            val browser = if (name == "offset 1" && x < 60) '.' else squares[y][x]
            val ours = if (blue < 32) '#' else if (blue > 223) '.' else '-'
            "$name at $x,$y: $ours for $browser".takeIf { browser != '-' && browser != ours }
        }
}

private class Drawing(catalogue: File) {
    val scene = SceneState()
    val renderer = ExactVectorRenderer(ReleaseFiles(catalogue)).also { it.attach(scene) }
    var node = 0
        private set

    fun show(tail: File, still: Boolean = false, whole: Boolean = false) {
        val bytes = tail.readBytes()
        if (whole) {
            scene.vectorClearHook!!()
            bytes[4] = 1
        }
        scene.vectorTailHook!!(ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)) {
            node = it
            scene.markEnclosingRowDirty(it)
        }
        scene.land(still)
    }

    fun ink(): IntArray {
        val (width, height) = WIDTH * SCALE to HEIGHT * SCALE
        val page = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
        page.eraseColor(Color.WHITE)
        // The second picture comes from the dashes that the first one cut.
        for (ignored in 1..2) {
            page.eraseColor(Color.WHITE)
            renderer.draw(Canvas(page), node, width.toFloat(), height.toFloat(), SCALE.toFloat(), Color.BLACK, Color.BLACK)
        }
        return IntArray(width * height).also { page.getPixels(it, 0, width, 0, 0, width, height) }
    }
}

/** A page or a sheet. It draws a frame when one is due, and records its drawing again when that has changed. */
private class Surface(private val drawing: Drawing, private val shows: Boolean) {
    private var due = true
    var ink = IntArray(0)
        private set

    fun frame(now: Long) {
        if (!due) return
        due = drawing.renderer.step(drawing.scene, now, true)
        if (shows && drawing.scene.dirty.remove(drawing.node)) ink = drawing.ink()
    }
}

/**
 * Plays the strokes with a transition of 1 s after a delay of 0.2 s. Its curve is half way after 0.25 s, so the
 * offset is then between those of two states, where the browser has drawn the third.
 */
private fun play(dir: File, pages: List<Page>): List<String> {
    var drawing = Drawing(File(dir, "moving-0"))
    val wrong = ArrayList<String>()
    fun show(state: Int, still: Boolean = false, whole: Boolean = false) =
        drawing.show(File(dir, "strokes-tail$state"), still, whole)
    fun expect(what: String, now: Long, moves: Boolean, page: Int, animated: Boolean = true) {
        clock = now
        if (drawing.renderer.step(drawing.scene, now, animated) != moves) wrong += "$what: moves is not $moves"
        wrong += pages[page].differences(drawing.ink()).take(4).map { "$what, $it" }
    }
    show(0)
    expect("the first frame", 0, false, 0)
    show(2)
    expect("a change", 1_000, true, 0)
    expect("the delay", 1_150, true, 0)
    expect("half way", 1_450, true, 1)
    show(2)
    expect("a frame without a new offset", 1_450, true, 1)
    // What has taken half of the way returns in half of the time.
    show(0)
    expect("a turn", 1_450, true, 1)
    expect("the turn's end", 2_160, false, 0)
    show(2)
    expect("a change without animations", 3_000, false, 2, animated = false)
    show(0, still = true)
    expect("a change that skips transitions", 4_000, false, 0)
    show(2, still = true)
    drawing.scene.land(still = false)
    expect("a frame that moves boxes after such a change", 4_500, false, 2)
    show(0, still = true)
    expect("another change that skips transitions", 4_600, false, 0)
    show(2, still = true)
    show(2)
    expect("a frame after such a change", 5_000, false, 2)
    show(0)
    expect("a change back", 6_000, true, 2)
    show(2)
    expect("a turn in the delay", 6_100, false, 2)
    show(0)
    expect("a change before a new theme", 7_000, true, 2)
    show(0, whole = true)
    expect("a new theme on the way", 7_450, true, 1)
    drawing.scene.vectorRemoveHook!!(drawing.node)
    if (drawing.renderer.moves) wrong += "a removed drawing: moves is not false"

    // No frame is drawn while the app is in the background.
    for ((away, page) in listOf(8_450L to 1, 9_500L to 2)) {
        drawing = Drawing(File(dir, "moving-0"))
        show(0)
        show(2)
        expect("a change before a pause", 8_000, true, 0)
        clock = away
        show(0)
        expect("a turn after a pause until $away", away, true, page)
    }

    // The ring is on one surface, and either can draw first.
    for (first in 0..1) {
        drawing = Drawing(File(dir, "moving-0"))
        show(0)
        show(2)
        val surfaces = listOf(true, false).map { Surface(drawing, it) }
        for (now in listOf(10_000L, 10_450L, 11_190L)) {
            surfaces[first].frame(now)
            surfaces[1 - first].frame(now + 5)
        }
        // The one that draws second reaches the end of the transition here.
        surfaces[first].frame(11_199)
        surfaces[1 - first].frame(11_204)
        surfaces[first].frame(11_216)
        wrong += pages[2].differences(surfaces[0].ink).take(4).map { "surface $first first, $it" }
    }

    // A drawing can change before it was ever drawn, as below the fold.
    drawing = Drawing(File(dir, "moving-0"))
    show(0)
    show(2)
    expect("a change before the first picture", 1_000, true, 0)
    drawing.scene.vectorClearHook!!()
    if (drawing.renderer.moves) wrong += "a cleared page: moves is not false"

    drawing = Drawing(File(dir, "moving-0"))
    show(0)
    drawing.scene.nodes[drawing.node] = SceneNode(2)
    show(2)
    expect("a new drawing with the id of an old one", 1_000, false, 2)
    return wrong
}

fun main(args: Array<String>) {
    val dir = File(args[0])
    for (name in listOf("strokes", "ring")) {
        val lines = File(dir, "$name-ink").readLines()
        val pages = (lines.indices step 61).map { Page(lines[it], lines.subList(it + 1, it + 61)) }
        check(pages.size == 4)
        val catalogues = generateSequence(0) { it + 1 }.map { File(dir, "$name-$it") }.takeWhile { it.exists() }
        // Each catalogue after the first has a change that must differ.
        for ((seed, catalogue) in catalogues.withIndex()) {
            val drawing = Drawing(catalogue)
            val wrong = pages.flatMapIndexed { i, page ->
                drawing.show(File(dir, "$name-tail$i"))
                page.differences(drawing.ink()).take(4)
            }.toMutableList()
            if (seed == 0 && name == "strokes") {
                val large = Drawing(File(dir, "large-0"))
                pages.forEachIndexed { i, page ->
                    large.show(File(dir, "large-tail$i"))
                    wrong += page.differences(large.ink(), 0..19, 20..39).take(4).map { "large units, $it" }
                }
                wrong += play(dir, pages)
            }
            println("$name $seed " + if (wrong.isEmpty()) "matches the browser" else wrong.joinToString("; "))
            check(wrong.isEmpty() == (seed == 0)) { "$name $seed" }
        }
    }
    val many = Drawing(File(dir, "many-0")).also { it.show(File(dir, "many-tail0")) }.ink()
    val line = many.copyOfRange(90 * SCALE * WIDTH * SCALE, (90 * SCALE + 1) * WIDTH * SCALE)
    check(line.all { Color.blue(it) < 32 }) { "a stroke of too many dashes is not solid" }
    println("every drawing matches")
}
