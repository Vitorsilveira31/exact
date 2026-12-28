package exact.android

import android.app.PictureInPictureParams
import android.content.Context
import android.content.pm.PackageManager
import android.content.res.Configuration
import android.graphics.Color
import android.graphics.Matrix
import android.graphics.SurfaceTexture
import android.util.Rational
import android.view.Surface
import android.view.TextureView
import android.view.View
import android.view.ViewGroup
import android.widget.FrameLayout
import java.nio.ByteBuffer

internal const val VIDEO_PICTURE = true

internal object PictureNative {
    /** Makes `pictureInPictureEnabled` false. */
    @JvmStatic external fun unavailable(handle: Long)
}

/**
 * Shows one video above other apps (LLP 1042). Android shrinks the whole activity, so a stage with
 * the video alone covers the page, which keeps its size and does not hear of the change.
 */
open class PictureActivity : PlaybackLevelActivity() {
    private enum class Phase {
        PAGE,
        /** Android agreed to a window and has not opened it. */
        ASKED,
        OPEN,
        /** The window is gone, and only a resume or a stop tells whether it grew or closed. */
        LANDING,
    }

    private var phase = Phase.PAGE
    private var node = 0
    private var generation = 0
    private var closing = false
    private var holding = false
    private var started = false
    private var resumed = false
    private var stage: PictureStage? = null
    private var focus: View? = null
    private lateinit var videos: ExactVideoHost
    private lateinit var scene: SceneState
    private lateinit var page: View
    private lateinit var holdSize: (Boolean) -> Unit
    private lateinit var tell: (node: Int, generation: Int, event: Int, value: String) -> Unit

    /** The page's window hears of no size while [holdSize] has the value true. */
    internal fun bindPicture(
        videos: ExactVideoHost, scene: SceneState, page: View, holdSize: (Boolean) -> Unit,
        tell: (node: Int, generation: Int, event: Int, value: String) -> Unit,
    ) {
        this.videos = videos
        this.scene = scene
        this.page = page
        this.holdSize = holdSize
        this.tell = tell
        videos.onFilm = ::filmChanged
    }

    private val offered get() = packageManager.hasSystemFeature(PackageManager.FEATURE_PICTURE_IN_PICTURE)

    internal fun offerPicture(handle: Long) {
        if (!offered) PictureNative.unavailable(handle)
    }

    /** Reads the optional `EXPP` tail of `android/hybrid/src/picture.rs`. */
    internal fun readPicture(buf: ByteBuffer) {
        if (buf.remaining() < 8 || buf.getInt(buf.position()) != 0x45585050) return
        buf.int
        val id = buf.int
        // The same scene can bring the video, so its views come first.
        page.post { if (id != 0) request(id) else exit() }
    }

    private fun request(id: Int) {
        val target = scene.nodes[id] ?: return
        if (target.inert) return
        val film = videos.film(id)
        val error = when {
            !offered -> "NotSupportedError"
            film == null -> "InvalidStateError"
            phase == Phase.LANDING -> "NotAllowedError"
            else -> null
        }
        if (film == null || error != null) return tell(id, target.generation, FAILED, error.orEmpty())
        val away = phase != Phase.PAGE
        if (away && node == id && generation == target.generation) return
        if (phase == Phase.OPEN) tell(node, generation, LEFT, "")
        node = id
        generation = target.generation
        closing = false
        videos.float(id)
        if (!away) return enter(film)
        filmChanged(film)
        if (phase == Phase.OPEN) tell(node, generation, ENTERED, "")
    }

    private fun enter(film: Film) {
        phase = Phase.ASKED
        holding = true
        holdSize(true)
        val error = try {
            if (enterPictureInPictureMode(params(film))) return
            "NotAllowedError"
        } catch (_: IllegalStateException) {
            "NotAllowedError"
        } catch (_: RuntimeException) {
            "UnknownError"
        }
        refuse(error)
    }

    private fun refuse(error: String) {
        phase = Phase.PAGE
        releaseSize()
        videos.land(closed = false)
        // The activity paused on its way to the window, and this video did not.
        if (!resumed) videos.onPause()
        tell(node, generation, FAILED, error)
    }

    private fun exit() {
        if (phase == Phase.OPEN && !closing) {
            // Android removes a small window that goes to the back, as its close button does.
            moveTaskToBack(true)
        }
        closing = true
    }

    override fun onPictureInPictureModeChanged(inPicture: Boolean, config: Configuration) {
        super.onPictureInPictureModeChanged(inPicture, config)
        // Android can call this during a layout, when no view may come or go.
        page.post { if (inPicture) open() else leave() }
    }

    private fun open() {
        if (phase != Phase.ASKED) return
        phase = Phase.OPEN
        focus = currentFocus
        page.visibility = View.GONE
        stage = PictureStage(this, videos::present).also {
            addContentView(it, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
            videos.film(node)?.let(it::fit)
        }
        tell(node, generation, ENTERED, "")
        if (closing) {
            closing = false
            exit()
        }
    }

    private fun leave() {
        if (phase == Phase.ASKED) return refuse("NotAllowedError")
        if (phase != Phase.OPEN) return
        phase = Phase.LANDING
        videos.present(null)
        stage?.let { (it.parent as ViewGroup).removeView(it) }
        stage = null
        page.visibility = View.VISIBLE
        focus?.requestFocus()
        focus = null
        tell(node, generation, LEFT, "")
        land()
    }

    private fun land() {
        if (phase != Phase.LANDING || started && !resumed) return
        phase = Phase.PAGE
        videos.land(closed = !started)
        releaseSize()
    }

    /** The window of a stopped activity keeps the small size until the person comes back. */
    private fun releaseSize() {
        if (!holding || !resumed || phase != Phase.PAGE) return
        holding = false
        holdSize(false)
    }

    /** The video has another size, or its window must close when [film] is null. */
    private fun filmChanged(film: Film?) {
        if (film == null) return exit()
        stage?.fit(film)
        if (phase == Phase.OPEN) setPictureInPictureParams(params(film))
    }

    private fun params(film: Film): PictureInPictureParams {
        val ratio = Rational(film.width, film.height).coerceIn(NARROWEST, WIDEST)
        return PictureInPictureParams.Builder().setAspectRatio(ratio).setSourceRectHint(film.place).build()
    }

    override fun onStart() {
        super.onStart()
        started = true
    }

    override fun onResume() {
        super.onResume()
        resumed = true
        // The callback can come after the resume, and the video must not wait for it.
        if (phase != Phase.PAGE && !isInPictureInPictureMode) leave()
        land()
        releaseSize()
    }

    override fun onPause() {
        resumed = false
        super.onPause()
    }

    override fun onStop() {
        started = false
        land()
        super.onStop()
    }

    private companion object {
        const val ENTERED = 58
        const val LEFT = 59
        const val FAILED = 60

        /** The range that `PictureInPictureParams.Builder.setAspectRatio` takes. */
        val NARROWEST = Rational(100, 239)
        val WIDEST = Rational(239, 100)
    }
}

/** The whole small window: the video at its own ratio on black. */
private class PictureStage(context: Context, private val show: (Surface?) -> Unit) :
    FrameLayout(context), TextureView.SurfaceTextureListener {
    private val view = TextureView(context)
    private var surface: Surface? = null
    private var film: Film? = null

    init {
        setBackgroundColor(Color.BLACK)
        view.surfaceTextureListener = this
        addView(view, LayoutParams(LayoutParams.MATCH_PARENT, LayoutParams.MATCH_PARENT))
    }

    fun fit(film: Film) {
        this.film = film
        fit(view.width, view.height)
    }

    private fun fit(width: Int, height: Int) {
        val film = film ?: return
        if (width <= 0 || height <= 0) return
        val w = width.toFloat()
        val h = height.toFloat()
        val (sx, sy) = fitScale(0, film.width.toFloat(), film.height.toFloat(), w, h)
        view.setTransform(Matrix().apply { setScale(sx, sy, w * 0.5f, h * 0.5f) })
    }

    override fun onSurfaceTextureAvailable(texture: SurfaceTexture, width: Int, height: Int) {
        surface = Surface(texture)
        show(surface)
        fit(width, height)
    }

    override fun onSurfaceTextureSizeChanged(texture: SurfaceTexture, width: Int, height: Int) = fit(width, height)

    override fun onSurfaceTextureDestroyed(texture: SurfaceTexture): Boolean {
        show(null)
        surface?.release()
        surface = null
        return true
    }

    override fun onSurfaceTextureUpdated(texture: SurfaceTexture) {}
}
