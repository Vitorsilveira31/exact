package exact.android

import android.content.res.AssetManager
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.Path
import java.io.File
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Base64

/** Draws the records of `bound_shapes.rs` with values that the scene could carry. */
object BoundShapesTest {
    private class Part(
        val site: Int,
        val radius: Float = 0f,
        val width: Float = 0f,
        val opacity: Float = 0f,
        val outline: ByteArray = ByteArray(0),
        val dashes: FloatArray? = null,
    )

    private class Drawn(val points: List<Float>, val radius: Float, val rule: Path.FillType, val paint: Paint.Style, val width: Float, val alpha: Int)

    private class Recorder(private val hardware: Boolean) : Canvas() {
        val drawn = ArrayList<Drawn>()
        override fun isHardwareAccelerated() = hardware
        override fun drawPath(path: Path, paint: Paint) {
            val points = Path::class.java.getField("points").get(path) as List<*>
            val radius = Path::class.java.getField("radius").getFloat(path)
            drawn.add(Drawn(points.map { it as Float }, radius, path.fillType, paint.style, paint.strokeWidth, paint.color ushr 24))
        }
    }

    private fun same(expected: Any?, actual: Any?, label: String) {
        if (expected != actual) throw AssertionError("$label: expected <$expected>, got <$actual>")
    }

    private fun tail(root: Int, parts: List<Part>): ByteBuffer {
        val out = ByteBuffer.allocate(4096).order(ByteOrder.LITTLE_ENDIAN)
        out.putInt(0x45585643).put(0).putInt(0).putInt(1)
        out.putInt(NODE).putInt(root).put(0).putInt(0).putInt(parts.size)
        for (part in parts) {
            out.putInt(part.site).put(if (part.dashes == null) 40 else 56).putInt(0).putInt(0).putInt(0)
            out.putFloat(part.radius).putFloat(part.width).putFloat(part.opacity)
            out.putInt(part.outline.size).put(part.outline)
            part.dashes?.let { dashes ->
                out.putFloat(0f).putInt(dashes.size)
                dashes.forEach(out::putFloat)
            }
            // The place of the part: its scene id, generation and parent.
            out.putInt(NODE + part.site).putInt(1).putInt(NODE)
        }
        out.flip()
        return out
    }

    @JvmStatic
    fun main(args: Array<String>) {
        val dir = File(args[0])
        val baked = ByteBuffer.wrap(File(dir, "vectors.bin").readBytes()).order(ByteOrder.LITTLE_ENDIAN)
        val outline = File(dir, "outline.bin").readBytes()
        val wire = Base64.getEncoder().encode(outline)
        val limits = ByteBuffer.wrap(File(dir, "limits.bin").readBytes()).order(ByteOrder.LITTLE_ENDIAN)
        val farthest = limits.getFloat() - 12
        val widest = limits.getFloat()
        val first = baked.getInt(4)
        val (second, colored) = generateSequence(4) { it + 8 + baked.getInt(it + 4) }.drop(1).take(2).map(baked::getInt).toList()
        val renderer = ExactVectorRenderer(AssetManager::class.java.getConstructor(File::class.java).newInstance(dir))

        fun draw(root: Int, vararg parts: Part, hardware: Boolean = false): List<Drawn> {
            val dirty = ArrayList<Int>()
            val bytes = tail(root, parts.toList())
            renderer.applyTail(bytes) { dirty.add(it) }
            same(false, bytes.hasRemaining(), "a reader takes the whole table, so the next table is read in place")
            same(listOf(NODE), dirty, "a changed shape repaints its drawing")
            return Recorder(hardware).also { renderer.draw(it, NODE, 24f, 24f, 1f, -1, -1) }.drawn
        }

        fun circle(radius: Float, width: Float = 2f, opacity: Float = 1f) =
            draw(first, Part(1), Part(2, radius, width, opacity)).filter { it.paint == Paint.Style.STROKE }

        val (path, ring) = draw(first, Part(1, outline = wire), Part(2, 4f, 3f, 0.5f))
        same(listOf(1f, 2f, 3f, 4f), path.points, "the outline comes from the scene")
        same(Path.FillType.EVEN_ODD, path.rule, "the fill rule comes from the catalogue")
        same(listOf(12f, 8f), ring.points, "a circle keeps its baked centre")
        same(listOf(4f, 3f, 128), listOf(ring.radius, ring.width, ring.alpha), "radius, width and opacity")

        for (bad in listOf(ByteArray(0), "?".toByteArray(), wire.copyOf(20), Base64.getEncoder().encode(outline + 0))) {
            val (cleared, kept) = draw(first, Part(1, outline = bad), Part(2, 4f, 3f, 1f))
            same(emptyList<Float>(), cleared.points, "an unreadable outline draws nothing")
            same(4f, kept.radius, "and leaves the other shapes")
        }
        same(emptyList<Float>(), draw(first)[0].points, "a part without values draws no outline")

        for (radius in listOf(0f, -1f, Float.NaN, Float.POSITIVE_INFINITY, farthest + 1)) {
            same(emptyList<Float>(), circle(radius).single().points, "radius $radius")
        }
        same(farthest, circle(farthest).single().radius, "the farthest edge can reach the coordinate limit")
        for (width in listOf(0f, -1f, Float.NaN, widest + 0.5f)) same(0, circle(4f, width).size, "stroke width $width")
        same(widest, circle(4f, widest).single().width, "the widest stroke")
        for (opacity in listOf(0f, -1f, Float.NaN)) same(0, circle(4f, 2f, opacity).size, "opacity $opacity")
        same(255, circle(4f, 2f, 7f).single().alpha, "opacity over 1")

        for (radius in listOf(4f, 6f)) {
            same(radius, draw(second, Part(1, radius), hardware = true).single().radius, "an icon draws its new shape")
        }

        // Android shows the new color of an `svg` at once.
        same(2f, draw(colored, Part(1, width = 2f, opacity = 1f)).last().width, "a drawing with a transition of its color")

        val whole = tail(first, listOf(Part(1, outline = wire)))
        val dashed = tail(first, listOf(Part(1, outline = wire, dashes = floatArrayOf(4f, 2f))))
        for ((table, end) in listOf(whole to 1, whole to 13, whole to wire.size + 14, dashed to 13, dashed to 22).map { (t, n) -> t to t.limit() - n }) {
            val cut = table.duplicate().order(ByteOrder.LITTLE_ENDIAN).apply { limit(end) }
            val refused = runCatching { renderer.applyTail(cut) {} }.exceptionOrNull()
            same(IllegalStateException::class.java, refused?.javaClass, "a cut table of $end bytes")
        }
    }

    private const val NODE = 7
}
