package exact.android

import android.graphics.ComposeShader
import android.graphics.Matrix
import android.graphics.PorterDuff
import android.graphics.RadialGradient
import android.graphics.Shader
import java.nio.ByteBuffer
import kotlin.math.hypot

/** The high bits of the stop count select a radial ramp and another layer above it. */
private const val RADIAL = 0x80
private const val MORE = 0x40

private class Layer(buf: ByteBuffer) : GradientLine(buf, (RADIAL or MORE).inv()) {
    val radial = header and RADIAL != 0

    init {
        check(!radial || endX >= startX && endY >= startY) { "invalid EXGR radii" }
    }

    fun layerShader(w: Float, h: Float): Shader {
        if (!radial) return shader(w, h)
        // A circle of radius 1 becomes the ellipse. One without an area paints its last colour.
        val place = Matrix().apply {
            setScale(maxOf((endX - startX) * w, 1e-3f), maxOf((endY - startY) * h, 1e-3f))
            postTranslate(startX * w, startY * h)
        }
        return RadialGradient(0f, 0f, 1f, colors, positions, Shader.TileMode.CLAMP).apply { setLocalMatrix(place) }
    }

    fun composite(below: Int, y: Float): Int {
        if (!radial) return edgeColor(below, y)
        return over(radialEdge(y), below)
    }

    private fun radialEdge(y: Float): Int {
        val at = hypot((0.5f - startX) / (endX - startX), (y - startY) / (endY - startY))
        val next = positions.indexOfFirst { it >= at }
        if (next <= 0) return if (next == 0) colors.first() else colors.last()
        val part = (at - positions[next - 1]) / (positions[next] - positions[next - 1])
        fun mix(shift: Int): Int {
            val from = colors[next - 1] ushr shift and 0xFF
            return (from + ((colors[next] ushr shift and 0xFF) - from) * part).toInt() shl shift
        }
        return mix(24) or mix(16) or mix(8) or mix(0)
    }
}

/** The bottom layer comes first on the wire. */
internal open class GradientSpec(buf: ByteBuffer) {
    private val layers = ArrayList<Layer>(1)

    init {
        do {
            check(layers.size < 4) { "too many EXGR layers" }
            val layer = Layer(buf)
            layers.add(layer)
        } while (layer.header and MORE != 0)
    }

    val isOpaque = layers.any { it.isOpaque }
    val painted = layers.any { it.painted }

    fun sameSpec(other: GradientSpec): Boolean =
        layers.size == other.layers.size && layers.indices.all { layers[it].sameSpec(other.layers[it]) }

    fun shader(w: Float, h: Float): Shader {
        var result = layers.first().layerShader(w, h)
        for (i in 1 until layers.size) {
            result = ComposeShader(result, layers[i].layerShader(w, h), PorterDuff.Mode.SRC_OVER)
        }
        return result
    }

    fun edgeColor(surface: Int, y: Float): Int = layers.fold(surface) { below, layer -> layer.composite(below, y) }
}
