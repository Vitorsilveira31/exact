package exact.android

import android.graphics.Bitmap
import android.graphics.Canvas
import exact.android.images.AppFiles
import java.nio.ByteBuffer
import java.nio.charset.StandardCharsets
import java.nio.file.Files
import java.nio.file.StandardCopyOption
import java.util.concurrent.LinkedBlockingQueue
import java.util.concurrent.ThreadPoolExecutor
import java.util.concurrent.TimeUnit
import kotlin.math.roundToInt

internal const val CANVAS_CAPTURE = true

private const val EXCP = 0x45584350

/** `capture` in the `native_events` of `scene/tables/scene.json`. */
internal const val CAPTURE_EVENT = 70

/** Why there is no file: a DOMException's name and a sentence. */
private class CaptureRefused(val error: String, message: String) : Exception(message)

/**
 * Saves the elements inside a `canvas` as a PNG and answers with its `capture` event
 * (LLP 1020.002 D7). The main thread draws them once the scene of the calling action is applied.
 * One other thread encodes and answers, so the answers keep the order of the commands.
 */
internal class CanvasCaptures(
    private val scene: SceneState,
    private val folders: List<String>,
    files: () -> AppFiles,
    private val viewOf: (SceneNode) -> ExactCanvasView,
    private val answer: (revision: Long, node: Int, generation: Int, value: String) -> Unit,
) {
    private class Request(val node: Int, val path: String, val clip: FloatArray?, val surface: Boolean)

    private val files by lazy(files)
    private val waiting = ArrayDeque<Request>()
    private val writer = ThreadPoolExecutor(1, 1, 5, TimeUnit.SECONDS, LinkedBlockingQueue())
        .apply { allowCoreThreadTimeOut(true) }

    /** Reads the optional `EXCP` tail of `android/hybrid/src/captures.rs`. */
    fun read(buf: ByteBuffer): Boolean {
        if (buf.remaining() < 8 || buf.getInt(buf.position()) != EXCP) return false
        buf.int
        val count = buf.int
        check(count in 1..buf.remaining() / 9) { "Invalid capture count" }
        repeat(count) {
            val node = buf.int
            val length = buf.int
            check(length in 0 until buf.remaining()) { "Invalid capture path length" }
            val path = ByteArray(length).also(buf::get).toString(StandardCharsets.UTF_8)
            val flags = buf.get().toInt()
            check(flags in 0..3) { "Invalid capture flags" }
            val clip = if (flags and 1 != 0) FloatArray(4) { buf.float } else null
            waiting.add(Request(node, path, clip, surface = flags and 2 != 0))
        }
        return true
    }

    fun close() {
        waiting.clear()
        writer.shutdownNow()
    }

    fun finish(applied: Boolean) {
        if (!applied) return waiting.clear()
        val revision = scene.revision
        while (true) {
            val request = waiting.removeFirstOrNull() ?: return
            val node = scene.nodeById(request.node) ?: continue
            val generation = node.generation
            val picture = runCatching { picture(node, request) }
            writer.execute {
                val value = picture.mapCatching {
                    save(it, request.path)
                    "${it.width}\n${it.height}\n\n"
                }.getOrElse { e ->
                    val error = (e as? CaptureRefused)?.error ?: "UnknownError"
                    "0\n0\n$error\n${(e.message ?: e.toString()).replace('\n', ' ')}"
                }
                picture.getOrNull()?.recycle()
                if (!writer.isShutdown) answer(revision, request.node, generation, "$value\n${request.path}")
            }
        }
    }

    private fun picture(node: SceneNode, request: Request): Bitmap {
        if (folders.none { request.path == it || request.path.startsWith("$it/") }) {
            throw CaptureRefused("NotAllowedError", "No fs.write grant covers ${request.path}")
        }
        if (request.surface) throw CaptureRefused("NotSupportedError", "Android cannot draw the surface of this canvas")
        val width = node.shownWidth
        val height = node.shownHeight
        if (width <= 0f || height <= 0f) throw CaptureRefused("InvalidStateError", "The canvas has no size")
        val (x, y, w, h) = request.clip ?: floatArrayOf(0f, 0f, width, height)
        if (!(x >= 0f && y >= 0f && w > 0f && h > 0f && x + w <= width && y + h <= height)) {
            throw CaptureRefused("IndexSizeError", "The clip is not inside the canvas")
        }
        overlay(node)?.let { throw CaptureRefused("NotSupportedError", "Android cannot save $it in a canvas") }
        val view = viewOf(node)
        val pixels = { length: Float -> (length * view.density).roundToInt().coerceAtLeast(1) }
        val bitmap = Bitmap.createBitmap(pixels(w), pixels(h), Bitmap.Config.ARGB_8888)
        val canvas = Canvas(bitmap)
        canvas.translate(-x * view.density, -y * view.density)
        // The children alone, because the background and the border belong to the page.
        val all = Float.POSITIVE_INFINITY
        view.drawChildren(
            canvas, node.children, canCache = false, cacheDepth = 0,
            clipLeftDp = -all, clipRightDp = all, clipTopDp = -all, clipBottomDp = all,
            suppressVideoPunch = true, skipCovered = false,
        )
        return bitmap
    }

    /** The first element inside [node] that another view draws over the canvas. */
    private fun overlay(node: SceneNode): String? = node.children.asSequence().firstNotNullOfOrNull { id ->
        val child = scene.nodeById(id) ?: return@firstNotNullOfOrNull null
        when (child.kind) {
            KIND_FIELD -> "a text field"
            KIND_VIDEO -> "a video"
            KIND_FRAME -> "an iframe"
            KIND_NATIVE_VIEW -> "a native view"
            else -> if (NATIVE_CONTROLS && child.nativeControl) "a native control" else overlay(child)
        }
    }

    /** A reader sees the old file or the whole new one. */
    private fun save(picture: Bitmap, name: String) {
        val path = files.target(name) ?: throw CaptureRefused("NotAllowedError", "$name names no file that the app can write")
        val part = Files.createTempFile(path.parent, "capture", null)
        try {
            Files.newOutputStream(part).use {
                check(picture.compress(Bitmap.CompressFormat.PNG, 100, it)) { "Android cannot encode the picture" }
            }
            if (!writer.isShutdown) Files.move(part, path, StandardCopyOption.ATOMIC_MOVE)
        } finally {
            Files.deleteIfExists(part)
        }
    }
}

open class CaptureActivity : PictureActivity() {
    internal var captures: CanvasCaptures? = null

    internal fun finishCaptures(applied: Boolean) {
        captures?.finish(applied)
    }

    override fun onDestroy() {
        captures?.close()
        super.onDestroy()
    }
}

/** Reads the requests of each scene behind the moves of its players, and draws once it is applied. */
internal fun ExactActivity.captureCanvases() {
    captures = CanvasCaptures(
        scene,
        captureGrants,
        files = { AppFiles.forApp(filesDir, cacheDir) },
        viewOf = { dialogHost.sheetCanvasFor(it) ?: canvasView },
    ) { revision, node, generation, value ->
        owner.execute {
            val h = sessionHandle
            if (h != 0L) {
                Native.nativeEvent(h, revision, node, generation, CAPTURE_EVENT, value, nowMs())
                drainOwner()
            }
        }
    }
    val players = scene.videoTailHook
    scene.videoTailHook = { buf ->
        players?.invoke(buf)
        captures?.read(buf)
    }
}
