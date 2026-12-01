package dev.exact.widgets

import org.json.JSONArray
import org.json.JSONObject

/**
 * A widget entry laid out by the kernel at one size: the snapshot tree `exact_painted::snapshot::render` answers (LLP
 * 1126.003 D2, `host/painted/src/snapshot/tree.rs`). Every length is in dp; a node's `x` and `y` are in its parent's box.
 */
internal class Node(
    val x: Float,
    val y: Float,
    val width: Float,
    val height: Float,
    val background: Color?,
    val radius: Float,
    val radii: List<Radius>?,
    val outline: List<PathCmd>?,
    val innerOutline: List<PathCmd>?,
    val midOutline: List<PathCmd>?,
    val border: Border?,
    val borders: List<Border>?,
    val gradients: List<GradientLayer>,
    val clipPath: ClipPath?,
    val opacity: Float,
    val clip: Boolean,
    val padding: FloatArray?,
    val privacy: String?,
    /** What of the box's paint is still refused by the inflater. */
    val picture: List<String>,
    val label: String?,
    val role: String?,
    val heading: Int?,
    val hidden: Boolean,
    val href: String?,
    val lines: List<Line>,
    val time: Time?,
    val progress: Progress?,
    val image: Image?,
    val children: List<Node>,
) {
    /** Four corner radii (top-left, top-right, bottom-right, bottom-left), uniform or elliptical. */
    fun cornerRadii(): List<Radius> =
        radii ?: List(4) { Radius(radius, radius) }

    /** Whether any corner has a non-zero radius. */
    fun isRounded(): Boolean =
        radius > 0f || radii?.any { it.rx > 0f || it.ry > 0f } == true

    /** Whether the corners can be expressed by Android's uniform `setViewOutlinePreferredRadius`. */
    fun hasUniformRoundCorners(): Boolean =
        radii == null && outline == null

    /** The four border sides (top, right, bottom, left) when any side is visible. */
    fun borderSides(): List<Border>? =
        borders ?: border?.let { b -> List(4) { b } }

    companion object {
        fun parse(o: JSONObject): Node = Node(
            x = o.float("x"), y = o.float("y"), width = o.float("w"), height = o.float("h"),
            background = o.optJSONObject("background")?.let(Color::parse),
            radius = o.float("radius"),
            radii = o.optJSONArray("radii")?.let(::parseRadii),
            outline = o.optJSONArray("outline")?.let(::parsePathOps),
            innerOutline = o.optJSONArray("innerOutline")?.let(::parsePathOps),
            midOutline = o.optJSONArray("midOutline")?.let(::parsePathOps),
            border = o.optJSONObject("border")?.let(Border::parse),
            borders = o.optJSONArray("borders")?.objects()?.takeIf { it.size == 4 }?.map(Border::parse),
            gradients = o.optJSONArray("gradients").objects().map(GradientLayer::parse),
            clipPath = o.optJSONObject("clipPath")?.let(ClipPath::parse),
            opacity = if (o.has("opacity")) o.float("opacity") else 1f,
            clip = o.optBoolean("clip"),
            padding = o.optJSONArray("padding")?.takeIf { it.length() == 4 }?.let { a ->
                floatArrayOf(
                    a.optDouble(0, 0.0).toFloat(), a.optDouble(1, 0.0).toFloat(),
                    a.optDouble(2, 0.0).toFloat(), a.optDouble(3, 0.0).toFloat(),
                )
            },
            privacy = o.optString("privacy").ifEmpty { null },
            picture = o.optJSONArray("picture").strings(),
            label = o.optString("label").ifEmpty { null },
            role = o.optString("role").ifEmpty { null },
            heading = if (o.has("heading")) o.getInt("heading") else null,
            hidden = o.optBoolean("hidden"),
            href = o.optString("href").ifEmpty { null },
            lines = o.optJSONArray("lines").objects().map(Line::parse),
            time = o.optJSONObject("time")?.let(Time::parse),
            progress = o.optJSONObject("progress")?.let(Progress::parse),
            image = o.optJSONObject("image")?.let(Image::parse),
            children = o.optJSONArray("children").objects().map(::parse),
        )
    }
}

/** One corner's horizontal and vertical radius in dp. */
internal data class Radius(val rx: Float, val ry: Float)

/** A colour: a Material role the launcher resolves ([role] is its index, [alpha] its opacity in percent), else ARGB
 * under the light scheme and the dark one. */
internal data class Color(val role: Int?, val alpha: Int, val light: Int, val dark: Int) {
    /** Whether this colour can differ between light and dark schemes. */
    fun isSchemeAware(): Boolean = role != null || light != dark

    companion object {
        fun parse(o: JSONObject): Color =
            if (o.has("m")) Color(o.getInt("m"), o.optInt("a", 100), 0, 0)
            else Color(null, 100, o.getLong("l").toInt(), o.getLong("d").toInt())
    }
}

internal data class Border(val width: Float, val color: Color, val style: String = "solid") {
    fun visible(): Boolean = width > 0f && style != "none" && style != "hidden"

    companion object {
        fun parse(o: JSONObject) = Border(
            width = o.float("width"),
            color = Color.parse(o.getJSONObject("color")),
            style = o.optString("style", "solid").ifEmpty { "solid" },
        )
    }
}

internal data class GradientStop(val at: Float, val color: Color)

internal data class FixedStop(val at: Float, val argb: Int)

internal class GradientLayer(
    val kind: String,
    val x0: Float,
    val y0: Float,
    val x1: Float,
    val y1: Float,
    val cx: Float,
    val cy: Float,
    val rx: Float,
    val ry: Float,
    val from: Float,
    val repeat: Boolean,
    val stops: List<GradientStop>,
    val lightStops: List<FixedStop>,
    val darkStops: List<FixedStop>,
    val solid: Color?,
) {
    fun isSchemeAware(): Boolean =
        solid?.isSchemeAware() == true ||
            stops.any { it.color.isSchemeAware() } ||
            (lightStops.isNotEmpty() && lightStops != darkStops)

    companion object {
        fun parse(o: JSONObject): GradientLayer {
            val stops = o.optJSONArray("stops").objects().map {
                GradientStop(it.float("at"), Color.parse(it.getJSONObject("color")))
            }
            val lightStops = parseFixedStops(o.optJSONArray("lightStops"))
            val darkStops = parseFixedStops(o.optJSONArray("darkStops"))
            return GradientLayer(
                kind = o.optString("kind", "linear"),
                x0 = o.float("x0"), y0 = o.float("y0"), x1 = o.float("x1"), y1 = o.float("y1"),
                cx = o.float("cx"), cy = o.float("cy"), rx = o.float("rx"), ry = o.float("ry"),
                from = o.float("from"), repeat = o.optBoolean("repeat"),
                stops = stops, lightStops = lightStops, darkStops = darkStops,
                solid = o.optJSONObject("color")?.let(Color::parse),
            )
        }

        private fun parseFixedStops(a: JSONArray?): List<FixedStop> {
            if (a == null) return emptyList()
            return List(a.length()) { i ->
                val pair = a.getJSONArray(i)
                FixedStop(pair.getDouble(0).toFloat(), pair.getLong(1).toInt())
            }
        }
    }
}

/** One resolved absolute path step (`M`, `L`, `C`, `Z`) in dp. */
internal class PathCmd(val op: Char, val args: FloatArray)

internal class ClipPath(val empty: Boolean, val evenOdd: Boolean, val ops: List<PathCmd>) {
    companion object {
        fun parse(o: JSONObject) = ClipPath(
            empty = o.optBoolean("empty"),
            evenOdd = o.optBoolean("evenOdd"),
            ops = o.optJSONArray("ops")?.let(::parsePathOps) ?: emptyList(),
        )
    }
}

/** One kernel line: its text, its box and baseline in the node's box, and its runs. */
internal class Line(
    val text: String,
    val x: Float,
    val top: Float,
    val height: Float,
    val baseline: Float,
    val width: Float,
    val rtl: Boolean,
    val runs: List<Run>,
) {
    companion object {
        fun parse(o: JSONObject) = Line(
            o.getString("text"), o.float("x"), o.float("top"), o.float("height"), o.float("baseline"), o.float("width"),
            o.optBoolean("rtl"), o.optJSONArray("runs").objects().map(Run::parse),
        )
    }
}

/** A run of one style, `[start, end)` in UTF-16 units of the line's text, at `x` and `width` in the node's box. */
internal class Run(
    val start: Int,
    val end: Int,
    val x: Float,
    val width: Float,
    val size: Float,
    val weight: Int,
    val italic: Boolean,
    val tabular: Boolean,
    val letterSpacing: Float,
    val color: Color?,
    val underline: Boolean = false,
    val strike: Boolean = false,
    val family: String = "sans-serif",
    val fontAsset: String? = null,
) {
    companion object {
        fun parse(o: JSONObject) = Run(
            start = o.getInt("start"),
            end = o.getInt("end"),
            x = o.float("x"),
            width = o.float("width"),
            size = o.float("size"),
            weight = o.optInt("weight", 400),
            italic = o.optBoolean("italic"),
            tabular = o.optBoolean("tabular"),
            letterSpacing = o.float("letterSpacing"),
            color = o.optJSONObject("color")?.let(Color::parse),
            underline = o.optBoolean("underline"),
            strike = o.optBoolean("strike"),
            family = o.optString("family", "sans-serif").ifEmpty { "sans-serif" },
            fontAsset = o.optString("fontAsset").ifEmpty { null },
        )
    }
}

/** A `time`'s instant (ms since the epoch), its format, and optional text alignment. */
internal data class Time(val datetime: Double, val format: String, val align: String = "left") {
    companion object {
        fun parse(o: JSONObject) = Time(
            datetime = o.getDouble("datetime"),
            format = o.optString("format"),
            align = o.optString("align", "left").ifEmpty { "left" },
        )
    }
}

internal data class Progress(
    val value: Float,
    val max: Float,
    val color: Color,
    val indeterminate: Boolean = false,
    val circular: Boolean = false,
    val start: Double? = null,
    val end: Double? = null,
    val format: String = "",
) {
    /** Progress fraction in `[0, 1]` at [nowMs] (interval when `start`/`end` are given, else `value / max`). */
    fun fraction(nowMs: Double): Float {
        if (start != null && end != null && end > start) {
            val raw = ((nowMs - start) / (end - start)).coerceIn(0.0, 1.0).toFloat()
            return if (format == "countdown") 1f - raw else raw
        }
        return if (max > 0f) (value / max).coerceIn(0f, 1f) else 0f
    }

    companion object {
        fun parse(o: JSONObject) = Progress(
            value = o.optDouble("value", 0.0).toFloat(),
            max = o.optDouble("max", 1.0).toFloat(),
            color = Color.parse(o.getJSONObject("color")),
            indeterminate = o.optBoolean("indeterminate"),
            circular = o.optBoolean("circular"),
            start = if (o.has("start") && !o.isNull("start")) o.getDouble("start") else null,
            end = if (o.has("end") && !o.isNull("end")) o.getDouble("end") else null,
            format = o.optString("format"),
        )
    }
}

/** A resolved Material/custom symbol path ready to paint in `rect` (dp inside the node box). */
internal class SymbolData(
    val paths: List<List<PathCmd>>,
    val viewBox: FloatArray,
    val filled: Boolean,
    val evenOdd: Boolean,
    val mirror: Boolean,
    val weight: Int,
    val rect: FloatArray,
) {
    companion object {
        fun parse(o: JSONObject): SymbolData {
            val pathsArr = o.optJSONArray("paths")
            val paths = if (pathsArr == null) emptyList() else List(pathsArr.length()) {
                parsePathOps(pathsArr.getJSONArray(it))
            }
            val vb = o.optJSONArray("viewBox").floats(4, floatArrayOf(0f, 0f, 24f, 24f))
            val rect = o.optJSONArray("rect").floats(4, floatArrayOf(0f, 0f, 0f, 0f))
            return SymbolData(
                paths = paths,
                viewBox = vb,
                filled = o.optBoolean("filled"),
                evenOdd = o.optBoolean("evenOdd"),
                mirror = o.optBoolean("mirror"),
                weight = o.optInt("weight", 400),
                rect = rect,
            )
        }
    }
}

internal class Image(
    val src: String,
    val fit: String,
    val color: Color?,
    val tint: Color?,
    val contentBox: FloatArray?,
    val contentRadii: List<Radius>?,
    val position: FloatArray,
    val symbol: SymbolData?,
) {
    companion object {
        fun parse(o: JSONObject) = Image(
            src = o.optString("src"),
            fit = o.optString("fit", "fill").ifEmpty { "fill" },
            color = o.optJSONObject("color")?.let(Color::parse),
            tint = o.optJSONObject("tint")?.let(Color::parse),
            contentBox = o.optJSONArray("contentBox")?.takeIf { it.length() == 4 }?.let { it.floats(4, FloatArray(4)) },
            contentRadii = o.optJSONArray("contentRadii")?.let(::parseRadii),
            position = o.optJSONArray("position").floats(4, floatArrayOf(0.5f, 0f, 0.5f, 0f)),
            symbol = o.optJSONObject("symbol")?.let(SymbolData::parse),
        )
    }
}

private fun parseRadii(a: JSONArray): List<Radius>? {
    if (a.length() != 4) return null
    return List(4) { i ->
        val pair = a.getJSONArray(i)
        Radius(pair.optDouble(0, 0.0).toFloat(), pair.optDouble(1, 0.0).toFloat())
    }
}

private fun parsePathOps(a: JSONArray): List<PathCmd> = List(a.length()) { i ->
    val step = a.getJSONArray(i)
    val op = step.getString(0).firstOrNull() ?: 'Z'
    val args = FloatArray((step.length() - 1).coerceAtLeast(0)) { j -> step.optDouble(j + 1, 0.0).toFloat() }
    PathCmd(op, args)
}

private fun JSONObject.float(key: String): Float = optDouble(key, 0.0).toFloat()

private fun JSONArray?.floats(count: Int, fallback: FloatArray): FloatArray {
    if (this == null || length() < count) return fallback
    return FloatArray(count) { i -> optDouble(i, fallback[i].toDouble()).toFloat() }
}

private fun JSONArray?.objects(): List<JSONObject> =
    if (this == null) emptyList() else List(length()) { getJSONObject(it) }

private fun JSONArray?.strings(): List<String> =
    if (this == null) emptyList() else List(length()) { getString(it) }
