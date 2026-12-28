package exact.android

import android.graphics.Bitmap
import android.graphics.BlendMode
import android.graphics.Canvas
import android.graphics.ColorSpace
import android.graphics.Matrix
import android.graphics.Paint
import android.graphics.Path
import android.graphics.Rect
import android.graphics.RectF
import android.hardware.HardwareBuffer
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.view.View
import java.nio.ByteBuffer
import kotlin.math.abs
import kotlin.math.roundToInt

internal const val UNIFORM = true

internal object UniformNative {
    init {
        System.loadLibrary("exact_uniform")
    }

    @JvmStatic external fun apply(): Long
    @JvmStatic external fun open(): Long
    @JvmStatic external fun close(view: Long)
    @JvmStatic external fun end(view: Long, top: Int)
    @JvmStatic external fun drawings(view: Long, catalogue: ByteArray)
    @JvmStatic external fun picture(view: Long, source: String, bitmap: Bitmap)
    @JvmStatic external fun forget(view: Long, source: String)
    @JvmStatic external fun face(view: Long): String?
    @JvmStatic external fun font(view: Long, face: String, file: ByteBuffer?, index: Int, axes: String)
    @JvmStatic external fun wanted(view: Long): String?
    @JvmStatic external fun letter(view: Long, bitmap: Bitmap, edges: FloatArray)
    @JvmStatic external fun scroll(view: Long, node: Int, x: Float, y: Float)
    @JvmStatic external fun refresh(
        view: Long, top: Int, revision: Long, width: Int, height: Int, scale: Float, dark: Boolean, ground: Int,
        moves: IntArray,
    ): Boolean
    @JvmStatic external fun still(view: Long, node: Int, width: Int, height: Int)
    @JvmStatic external fun shown(view: Long, node: Int): IntArray
    @JvmStatic external fun tile(view: Long, texture: Int): HardwareBuffer?
}

internal object UniformScenes {
    @JvmStatic external fun join(session: Long, view: Long, apply: Long)
}

internal fun uniformPage() = UniformPage()

/** What the library says that a surface shows: whole numbers, and floats by their bits. */
private class Shown(private val from: IntArray) {
    var at = 0
    val left = Float.fromBits(from[at++])
    val top = Float.fromBits(from[at++])
    private val start = at

    fun rewind() { at = start }
    fun more() = at < from.size
    fun int() = from[at++]
    fun float() = Float.fromBits(int())

    /** Cuts what is drawn next. */
    fun cut(canvas: Canvas, path: Path) {
        canvas.clipRect(int(), int(), int(), int())
        if (int() == 0) return
        val (left, top, right) = Triple(float(), float(), float())
        val bottom = float()
        path.rewind()
        path.addRoundRect(left, top, right, bottom, FloatArray(8) { float() }, Path.Direction.CW)
        canvas.clipPath(path)
    }

    fun skipCut() {
        at += 4
        if (int() == 1) at += 12
    }
}

/** A session's page, dialogs and sheets as the uniform renderer draws them (LLP 1172.023.007). */
internal class UniformPage {
    @Volatile private var view = 0L
    private var opened = false
    /** The tiles that are shown or can be shown again, by their textures. */
    private val tiles = HashMap<Int, Bitmap?>()
    /** What the last refresh shows of the page for 0 and of each dialog or sheet, and of the boxes that move in it. */
    private val shows = HashMap<Int, HashMap<Int, Shown>>()
    private var page: ExactCanvasView? = null
    /** The width of each picture that the renderer has, by its source. */
    private val given = HashMap<String, Int>()
    private val paint = Paint(Paint.ANTI_ALIAS_FLAG or Paint.FILTER_BITMAP_FLAG)
    private val whole = Rect()
    private val round = Path()
    private val matrix = Matrix()
    private val numbers = FloatArray(9)
    /** The canvas of the page or dialog that is drawn now. Any other is recorded, and shown elsewhere. */
    private var direct: Canvas? = null

    /** Takes the scenes of a session, before it gives the first. */
    fun join(session: Long) {
        val opened = UniformNative.open()
        if (opened != 0L) UniformScenes.join(session, opened, UniformNative.apply())
        view = opened
    }

    /** Ends all of it, once the session is gone. */
    fun close() {
        Handler(Looper.getMainLooper()).post {
            val open = view
            view = 0
            if (open != 0L) UniformNative.close(open)
        }
    }

    /** Draws what the host shows over `ground`, or says that it cannot. */
    fun draw(host: ExactCanvasView, canvas: Canvas, ground: Int): Boolean {
        if (view == 0L) return false
        val scene = host.scene
        for (id in scene.scrollableIds) {
            val node = scene.nodeById(id) ?: continue
            UniformNative.scroll(view, id, node.scrollX, node.scrollY)
        }
        if (!opened) {
            opened = true
            // An app without vector drawings has no such file.
            val drawings = runCatching { host.context.assets.open("vectors.bin").use { it.readBytes() } }
            drawings.getOrNull()?.let { UniformNative.drawings(view, it) }
        }
        val fonts = scene.tier2.renderer
        giveFonts(fonts)
        givePictures(host)
        val density = host.resources.displayMetrics.density
        giveLetters(fonts, density)
        val top = host.renderRootOverride
        if (top !in shows) begin(host, top)
        val moves = moves(host)
        if (UniformNative.refresh(view, top, scene.revision, host.width, host.height, density, host.isDarkMode, ground, moves)) {
            host.postInvalidateOnAnimation()
        }
        val gone = UniformNative.shown(view, -1)
        // Not left to the garbage collector, which does not count the memory of a tile.
        for (at in 1..gone[0]) tiles.remove(gone[at])?.recycle()
        val shown = HashMap<Int, Shown>()
        collect(top, shown)
        shows[top] = shown
        if (ground != 0) canvas.drawColor(ground)
        direct = canvas
        paint(host, canvas, shown.getValue(top))
        if (EXIT_MOTION) scene.exits.drawOver(host, canvas)
        direct = null
        return true
    }

    private fun collect(node: Int, into: HashMap<Int, Shown>) {
        val shown = Shown(UniformNative.shown(view, node))
        into[node] = shown
        repeat(shown.int()) {
            collect(shown.int(), into)
            shown.int()
            shown.int()
            shown.skipCut()
        }
    }

    /**
     * Draws what is in a box that moves, from its left top, in the place of the host. The host has put
     * the box in its place, turned and scaled it.
     */
    fun body(host: ExactCanvasView, canvas: Canvas, node: SceneNode): Boolean {
        // The host cuts a hole for these, and draws the poster of a video.
        if (node.kind == KIND_VIDEO || node.kind == KIND_FRAME || node.kind == KIND_NATIVE_VIEW) return false
        val leaves = EXIT_MOTION && host.scene.exits.records(node)
        if (leaves && view != 0L && find(node.id) == null) {
            UniformNative.still(view, node.id, host.width, host.height)
            shows[node.id] = HashMap<Int, Shown>().also { collect(node.id, it) }
        }
        val shown = find(node.id) ?: return false
        if (leaves) shows.remove(node.id)
        val opacity = if (leaves) 1f else host.gestureTransform(node.id).opacityOr(node.opacity)
        if (opacity <= 0f) return true
        val save = canvas.save()
        if (opacity < 0.999f) canvas.saveLayerAlpha(null, (opacity * 255f).roundToInt())
        // The host puts a box on a whole pixel, but not a text.
        val whole = node.kind != KIND_TEXT
        val left = if (whole) shown.left - pastPixel(shown.left) else shown.left
        val top = if (whole) shown.top - pastPixel(shown.top) else shown.top
        canvas.translate(-left, -top)
        paint(host, canvas, shown)
        canvas.restoreToCount(save)
        return true
    }

    private fun find(node: Int) = shows.values.firstNotNullOfOrNull { it[node] }

    private fun paint(host: ExactCanvasView, canvas: Canvas, shown: Shown) {
        shown.rewind()
        val parts = IntArray(shown.int()) {
            val at = shown.at
            shown.at += 3
            shown.skipCut()
            at
        }
        var under = 0
        while (shown.more()) {
            val over = shown.int()
            while (under < over) part(host, canvas, shown, parts[under++])
            val x = shown.int().toFloat()
            val y = shown.int().toFloat()
            val save = canvas.save()
            shown.cut(canvas, round)
            canvas.translate(x, y)
            val count = shown.int()
            // Off the pixels, the edges of two tiles share a pixel, and only their sum covers it.
            val adds = count > 1 && !onPixels(canvas)
            if (adds) canvas.saveLayer(null, null)
            paint.blendMode = if (adds) BlendMode.PLUS else null
            repeat(count) {
                val left = shown.int()
                val upper = shown.int()
                val right = shown.int()
                val bottom = shown.int()
                val shows = shown.int()
                // A colour is opaque, so its number is below zero.
                if (shows < 0) {
                    paint.color = shows
                    canvas.drawRect(left.toFloat(), upper.toFloat(), right.toFloat(), bottom.toFloat(), paint)
                } else {
                    val tile = tiles.getOrPut(shows) { tile(shows) } ?: return@repeat
                    // Only the system's GPU draws from this memory.
                    val shown = if (canvas.isHardwareAccelerated) tile else tile.copy(Bitmap.Config.ARGB_8888, false)
                    paint.alpha = 255
                    canvas.drawBitmap(shown, left.toFloat(), upper.toFloat(), paint)
                }
            }
            paint.blendMode = null
            canvas.restoreToCount(save)
        }
        while (under < parts.size) part(host, canvas, shown, parts[under++])
    }

    /** Whether a canvas is drawn as it is and only moved, by whole pixels. */
    private fun onPixels(canvas: Canvas): Boolean {
        if (canvas !== direct) return false
        @Suppress("DEPRECATION") canvas.getMatrix(matrix)
        matrix.getValues(numbers)
        val (x, y) = numbers[Matrix.MTRANS_X] to numbers[Matrix.MTRANS_Y]
        matrix.postTranslate(-x, -y)
        return matrix.isIdentity && abs(pastPixel(x)) < 0.01f && abs(pastPixel(y)) < 0.01f
    }

    /** Has the host draw the box that moves which `within` names at `at`. */
    private fun part(host: ExactCanvasView, canvas: Canvas, within: Shown, at: Int) {
        val next = within.at
        within.at = at
        val scene = host.scene
        val node = scene.nodeById(within.int())
        val shown = node?.let { find(it.id) }
        if (node != null && shown != null) {
            val save = canvas.save()
            val x = within.int().toFloat()
            val y = within.int().toFloat()
            within.cut(canvas, round)
            val density = host.resources.displayMetrics.density
            // The host draws a box from the left top of the one around it.
            val left = shown.left - (node.x + (scene.columnOf(node.id)?.colX ?: 0f)) * density
            val top = shown.top - node.y * density
            canvas.translate(x + left - pastPixel(left), y + top - pastPixel(top))
            host.primitives.grid.within(pastPixel(left), pastPixel(top), whole = true) {
                host.drawNode(canvas, node, canCache = false)
            }
            canvas.restoreToCount(save)
        }
        within.at = next
    }

    /**
     * The boxes that move now, or whose picture the host may take at any time: for each its node, how far it is moved
     * and its colour, which a press can change.
     */
    private fun moves(host: ExactCanvasView): IntArray {
        val scene = host.scene
        val ids = LinkedHashSet<Int>()
        host.gestures.forEachMoved { ids.add(it) }
        if (PRESS_FEEDBACK) host.press?.forEachPressed { ids.add(it) }
        if (LAYOUT_MOTION) scene.layoutMotion.forEachNode { if (scene.nodes[it]?.animatingLayout == true) ids.add(it) }
        if (ExactPredictiveBack.ENABLED && host.renderRootOverride == 0) {
            for (entry in scene.entries) if (scene.nodes[entry.nodeId]?.isCovered == false) ids.add(entry.nodeId)
            host.predictiveBack?.takeIf { it.isActive }?.let { back -> back.incomingNodeIds.forEach { ids.add(it) } }
        }
        ids.removeAll { scene.nodes[it] == null }
        val density = host.resources.displayMetrics.density
        val moves = IntArray(ids.size * 4)
        var at = 0
        for (id in ids) {
            val node = scene.nodes.getValue(id)
            val moved = host.gestureTransform(id)
            moves[at++] = id
            moves[at++] = ((node.shownX - node.x + scene.transforms.dx(node) + (moved?.tx ?: 0f)) * density).roundToInt()
            moves[at++] = ((node.shownY - node.y + scene.transforms.dy(node) + (moved?.ty ?: 0f)) * density).roundToInt()
            moves[at++] = node.bgColor
        }
        return moves
    }

    /** Takes a view that shows `top` until it is gone. The page leaves out what another view shows. */
    private fun begin(host: ExactCanvasView, top: Int) {
        if (top == 0) page = host else page?.postInvalidateOnAnimation()
        host.addOnAttachStateChangeListener(object : View.OnAttachStateChangeListener {
            override fun onViewAttachedToWindow(of: View) = Unit
            override fun onViewDetachedFromWindow(of: View) {
                host.removeOnAttachStateChangeListener(this)
                shows.remove(top)
                if (view != 0L) UniformNative.end(view, top)
                if (page === host) page = null else page?.postInvalidateOnAnimation()
            }
        })
    }

    /** Gives the bitmaps that the store has for the scene and that the view does not have yet. */
    private fun givePictures(host: ExactCanvasView) {
        val scene = host.scene
        given.keys.removeAll { url -> (url !in scene.imageNodesByUrl).also { if (it) UniformNative.forget(view, url) } }
        for ((url, nodes) in scene.imageNodesByUrl) {
            val picture = nodes.mapNotNull { id -> scene.nodeById(id)?.let(host::imageBitmap) }
                .maxByOrNull { it.width } ?: continue
            if (given.getOrDefault(url, 0) >= picture.width) continue
            val bytes = if (picture.config == Bitmap.Config.ARGB_8888) picture else picture.copy(Bitmap.Config.ARGB_8888, false)
            UniformNative.picture(view, url, bytes)
            given[url] = picture.width
        }
    }

    /** Gives the fonts that are in the app, which have no file that the renderer could open. */
    private fun giveFonts(fonts: GlyphTextRenderer) {
        while (true) {
            val face = UniformNative.face(view) ?: return
            val font = if (Build.VERSION.SDK_INT >= 31) fonts.resolveApi31Font(face) else null
            val axes = font?.axes.orEmpty().joinToString(",") { "'${it.tag}' ${it.styleValue}" }
            UniformNative.font(view, face, font?.buffer, font?.ttcIndex ?: 0, axes)
        }
    }

    /** Draws the glyphs in colours of their own that the renderer asks for. */
    private fun giveLetters(fonts: GlyphTextRenderer, density: Float) {
        while (true) {
            val (glyph, size, face) = UniformNative.wanted(view)?.split(' ', limit = 3) ?: return
            // A font has such glyphs from Android 13 on, and this draws them from Android 12 on.
            val font = (if (Build.VERSION.SDK_INT >= 31) fonts.resolveApi31Font(face) else null) ?: continue
            paint.textSize = size.toFloat() * density
            val edges = RectF()
            font.getGlyphBounds(glyph.toInt(), paint, edges)
            edges.roundOut(whole)
            if (whole.isEmpty) continue
            val picture = Bitmap.createBitmap(whole.width(), whole.height(), Bitmap.Config.ARGB_8888)
            val at = floatArrayOf(-whole.left.toFloat(), -whole.top.toFloat())
            Canvas(picture).drawGlyphs(intArrayOf(glyph.toInt()), 0, at, 0, 1, font, paint)
            val points = floatArrayOf(
                whole.left / density, whole.top / density, whole.right / density, whole.bottom / density,
            )
            UniformNative.letter(view, picture, points)
        }
    }

    /** A tile's picture, in the memory that the renderer drew it into. */
    private fun tile(texture: Int): Bitmap? =
        UniformNative.tile(view, texture)?.use { Bitmap.wrapHardwareBuffer(it, ColorSpace.get(ColorSpace.Named.SRGB)) }
}
