package exact.android

import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Rect
import android.net.Uri
import android.os.Message
import android.util.Log
import android.view.Gravity
import android.view.MotionEvent
import android.view.View
import android.view.accessibility.AccessibilityNodeInfo
import android.webkit.*
import android.widget.FrameLayout
import java.nio.ByteBuffer
import java.util.Random
import java.util.UUID

internal const val WEB_FRAMES = true

internal val SceneState.frames get() = videoTailHook as? ExactFrameHost

private const val EXWF = 0x46575845
private const val EXWR = 0x52575845

internal class FrameCommand(val id: Int, val kind: Int, val delta: Int, val url: String)

internal fun SceneState.readFrameTail(
    buf: ByteBuffer,
    pages: MutableMap<Int, FrameDocument>,
    asked: MutableList<FrameCommand>,
) {
    fun tag() = if (buf.remaining() >= 4) buf.getInt(buf.position()) else 0
    if (tag() != EXWF && tag() != EXWR) return
    val updates = mutableMapOf<Int, FrameDocument>()
    val commands = mutableListOf<FrameCommand>()
    while (true) {
        val kind = tag()
        if (kind != EXWF && kind != EXWR) break
        check(buf.remaining() >= if (kind == EXWF) 13 else 17) { "truncated iframe record" }
        buf.int
        val id = buf.int
        check(id > 0) { "invalid iframe id" }
        if (kind == EXWR) {
            val command = buf.get().toInt()
            check(command in 0..5) { "invalid iframe command" }
            commands.add(FrameCommand(id, command, buf.int, readUtf8(buf)))
        } else {
            val flags = buf.get().toInt()
            val source = readUtf8(buf)
            val tab = flags and 64 != 0
            val partition = if (tab) readUtf8(buf) else ""
            val origins = if (tab) readUtf8(buf) else ""
            updates[id] = FrameDocument(source, flags, partition, origins, tab && buf.get().toInt() != 0)
        }
    }
    pages.putAll(updates)
    asked.addAll(commands)
}

internal inline fun SceneState.projectFrame(
    node: SceneNode,
    hidden: Int,
    height: Float,
    density: Float,
    noinline transform: (Int) -> GestureController.TransformState?,
    size: (Float, Float) -> Unit,
): VideoProjection? {
    val p = projectMediaGeometry(this, node, hidden, density, transform)
    // WebView computes the initial page scale even behind a cover.
    size(p?.widthDp ?: node.shownWidth, p?.heightDp ?: node.shownHeight)
    return p?.takeUnless {
        coveredByLaterSibling(
            node.id, it.visLeft, it.visTop, it.visRight, it.visBottom, transform, height,
            strictOpaqueUnrounded = true, requirePointerOpaque = true, hiddenReorderRowId = hidden, density = density,
        )
    }
}

internal class ExactFrameHost(
    private val root: FrameLayout,
    private val scene: SceneState,
    private val canvas: ExactCanvasView,
    private val report: (Long, Int, Int, Int, String) -> Unit,
) : (ByteBuffer) -> Unit {
    private val applyVideo = scene.videoTailHook
    private val pages = mutableMapOf<Int, FrameDocument>()
    private val mounts = mutableMapOf<Int, Mount>()
    private val commands = mutableListOf<FrameCommand>()

    // An id that the app kept from an earlier process names no message of this one.
    private var lastMessage = Random().nextInt()

    init {
        val videos = canvas.videoAncestorCheck
        canvas.videoAncestorCheck = { id -> videos?.invoke(id) == true || hasFrameIn(id) }
        canvas.edges.behind += ::hasFrameIn
        canvas.videoPreLayerPunch = { target, box, w, h, d, height, hidden, transform, punch ->
            punchMediaDescendants(target, scene, box, w, h, d, height, hidden, transform,
                { canvas.videoAncestorCheck?.invoke(it) == true }, punch)
        }
    }

    override fun invoke(buf: ByteBuffer) {
        applyVideo?.invoke(buf)
        scene.readFrameTail(buf, pages, commands)
    }

    fun hasFrameIn(id: Int) = pages.keys.any { it == id || scene.isWithin(it, id) }

    fun visible(id: Int) = mounts[id]?.visibility == View.VISIBLE

    fun place(id: Int) = mounts[id]?.takeIf { it.visibility == View.VISIBLE }?.place

    fun clear(hard: Boolean) {
        pages.clear()
        commands.clear()
        if (hard) {
            mounts.values.forEach { if (!it.page.gone) it.dispose() }
            mounts.clear()
        }
    }

    fun pause(paused: Boolean) {
        for (mount in mounts.values) if (!mount.page.gone) {
            if (paused) mount.pause() else mount.web.onResume()
        }
    }

    fun sync() {
        pages.keys.removeAll { scene.nodes[it]?.kind != KIND_FRAME }
        mounts.entries.removeAll { (id, mount) ->
            val keep = mount.current() && pages[id] == mount.page
            if (!keep && !mount.page.gone) mount.dispose()
            !keep
        }
        for ((id, page) in pages) {
            val node = scene.nodes[id] ?: continue
            val mount = mounts[id] ?: Mount(node, page).also {
                mounts[id] = it
                it.open()
            }
            if (mount.page.gone) continue
            val p = scene.projectFrame(
                node, canvas.hiddenReorderRowId(), canvas.height / canvas.density, canvas.density, canvas::gestureTransform,
            ) { w, h -> mount.resize(node, w, h) }
            mount.visibility = if (p == null) View.INVISIBLE else View.VISIBLE
            if (p != null) mount.place(node, p)
        }
        for (command in commands) mounts[command.id]?.let { if (!it.page.gone) it.run(command) }
        commands.clear()
    }

    private inner class Mount(node: SceneNode, val page: FrameDocument) : FrameLayout(root.context) {
        private val idAtMount = node.id
        private val token = node.inputIdentity()
        private val corners = BoxPath()
        private val clip = Rect()
        var place: MediaPlace? = null
            private set
        private val radii = FloatArray(8) { Float.NaN }
        private val next = FloatArray(8)
        val web = WebView(context)

        // The profile goes first: WebView takes none once it is in use.
        private val refusal = prepareTab(web, page, ::hear)
        private val replies = object : LinkedHashMap<Int, (String) -> Unit>() {
            override fun removeEldestEntry(eldest: Map.Entry<Int, (String) -> Unit>) = size > MESSAGES
        }
        private val client = FrameClient(page, ::dispose, ::send)
        private var shown = ""
        private val drag = if (page.fits) FrameDrag(canvas, web, node.id) else null
        private var fitted = ""
        private var window: WebView? = null

        init {
            // With this height WebView lays the document out for its content, not for the view.
            val height = if (page.fits) LayoutParams.WRAP_CONTENT else LayoutParams.MATCH_PARENT
            addView(web, LayoutParams(LayoutParams.MATCH_PARENT, height))
            root.addView(this, root.indexOfChild(canvas), LayoutParams(1, 1, Gravity.LEFT or Gravity.TOP))
            importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_YES
            canvas.nodeViews[idAtMount] = this
            if (FOCUS_PAIRS) tag = idAtMount
            canvas.acquireHardwareLayer()
            web.settings.apply {
                allowFileAccess = false
                allowContentAccess = false
                setGeolocationEnabled(false)
                // Unless the app opens them, a tab follows a link to a new window itself. Another
                // frame opens nothing.
                setSupportMultipleWindows(page.partition.isEmpty() || page.opens)
                domStorageEnabled = page.partition.isNotEmpty()
                javaScriptEnabled = page.scripts
            }
            web.webViewClient = client
            web.webChromeClient = object : WebChromeClient() {
                override fun onReceivedTitle(view: WebView, title: String?) {
                    if (state() != shown) send(FrameDocument.CHANGED)
                }

                override fun onCreateWindow(view: WebView, dialog: Boolean, gesture: Boolean, asked: Message): Boolean {
                    if (!gesture || !page.opens) return false
                    window?.destroy()
                    window = windowOf(web, page, asked) { url ->
                        val done = window ?: return@windowOf
                        window = null
                        // The window is still in its own callback.
                        web.post { done.destroy() }
                        if (url == null) Log.w(TAG, BLOCKED)
                        else send(FrameDocument.WINDOW, message = if (dialog) "new-window" else "foreground-tab", destination = url)
                    }
                    return window != null
                }

                override fun onConsoleMessage(message: ConsoleMessage): Boolean {
                    if (message.message() == BLOCKED) Log.w(TAG, BLOCKED)
                    return true
                }
            }
        }

        fun open() {
            if (refusal != null) return refuse(refusal)
            if (page.canLoad) {
                page.ask()
                web.loadUrl(client.url)
            } else Log.w(TAG, "Blocked iframe source")
        }

        private fun refuse(reason: String) {
            Log.w(TAG, reason)
            send(FrameDocument.FAILED, "NotSupportedError", reason)
        }

        fun run(command: FrameCommand) {
            if (refusal != null) {
                if (command.kind != 3 && command.kind != 4) refuse(refusal)
                return
            }
            when (command.kind) {
                1 -> {
                    val url = command.url.trim { it <= ' ' }
                    // WebView ignores an address without a host, and finds one after any number of slashes.
                    val host = Uri.parse("http://" + url.substringAfter(':').trimStart('/', '\\')).host
                    val opens = FrameDocument.link(Uri.parse(url).scheme) && host != ""
                    if (!opens && !url.equals("about:blank", true)) {
                        return refuse("navigate takes an http or https address")
                    }
                    page.ask()
                    web.loadUrl(url)
                }
                3 -> {
                    web.stopLoading()
                    if (page.stop()) send(FrameDocument.FAILED, "AbortError", "stopLoading")
                }
                4 -> replies[command.delta]?.invoke(command.url)
                5 -> {
                    if (page.partition.isEmpty()) return refuse("clearStorageData needs an iframe with a partition")
                    clearTab(page) {
                        if (!page.gone && target() != null) {
                            page.ask()
                            web.reload()
                        }
                    }
                }
                else -> {
                    if (command.delta != 0 && !web.canGoBackOrForward(command.delta)) {
                        return send(FrameDocument.FAILED, "InvalidStateError", "no history entry at ${command.delta}")
                    }
                    page.ask()
                    if (command.delta == 0) web.reload() else web.goBackOrForward(command.delta)
                }
            }
        }

        // The two history bits, the address and the title.
        private fun state(): String {
            val url = web.url.orEmpty()
            val history = (if (web.canGoBack()) 1 else 0) or (if (web.canGoForward()) 2 else 0)
            // The private address of inline HTML is no address of the app's.
            val address = if (page.inline && url.startsWith(client.url)) url.replaceFirst(client.url, "about:blank") else url
            return "$history\n$address\n${page.title(web.title, url)}"
        }

        // Eight lines that the engine reads in `input/frames.rs`.
        private fun send(event: Int, error: String = "", message: String = "", destination: String = "") {
            if (!page.listens(event)) return
            val target = target() ?: return
            val rev = scene.revision
            if (event == FrameDocument.LOAD) return report(rev, idAtMount, target.generation, 21, page.source)
            val state = state()
            if (event == FrameDocument.CHANGED) shown = state
            val (history, url, title) = state.split('\n')
            val bits = history.toInt() or (if (page.loading) 4 else 0)
            val lines = listOf(event, bits, url, destination, title, error, message, page.source)
            report(rev, idAtMount, target.generation, 3, lines.joinToString("\n"))
        }

        override fun onMeasure(widthSpec: Int, heightSpec: Int) {
            if (!page.fits) return super.onMeasure(widthSpec, heightSpec)
            setMeasuredDimension(MeasureSpec.getSize(widthSpec), MeasureSpec.getSize(heightSpec))
            // Without a limit WebView asks for a new layout whenever the document changes its height.
            web.measure(widthSpec, MeasureSpec.makeMeasureSpec(0, MeasureSpec.UNSPECIFIED))
            fit()
        }

        override fun onLayout(changed: Boolean, left: Int, top: Int, right: Int, bottom: Int) {
            // Under `max-height` the document is taller than the frame and scrolls in it.
            if (page.fits) web.layout(0, 0, right - left, bottom - top)
            else super.onLayout(changed, left, top, right, bottom)
        }

        // Three lines that the engine reads in `input/frames.rs`.
        private fun fit() {
            if (!page.loaded) return
            val n = target() ?: return
            // An animated frame passes through widths that the engine did not lay out.
            if (web.measuredHeight <= 0 || measuredWidth != inner(n.width, n.borderLeft, n.borderRight)) return
            val size = "${n.width}\n${web.measuredHeight / canvas.density}"
            if (size == fitted) return
            fitted = size
            report(scene.revision, idAtMount, n.generation, 39, "$size\n${page.source}")
        }

        /** The whole pixels of a border. The page also lies under a pixel that the border fills in part. */
        private fun inset(border: Float) = (border * canvas.density).toInt()

        private fun inner(size: Float, start: Float, end: Float) =
            (mediaPixels(size, canvas.density) - inset(start) - inset(end)).coerceAtLeast(1)

        private fun target() = scene.nodes[idAtMount].takeIf { current() && mounts[idAtMount] === this }

        // The platform gives the origin, and a reply that reaches only the document that asked.
        private fun hear(text: String, origin: String, reply: (String) -> Unit) {
            val target = target() ?: return
            if (text.length > MESSAGE_LENGTH) {
                Log.w(TAG, "Dropped an iframe message longer than $MESSAGE_LENGTH")
                return
            }
            val number = ++lastMessage
            replies[number] = reply
            val message = "$idAtMount.$number\n$origin\n${page.source}\n$text"
            report(scene.revision, idAtMount, target.generation, 22, message)
        }

        fun pause() {
            web.onPause()
            if (refusal == null) saveTab(page)
        }

        fun current() = scene.nodes[idAtMount]?.inputToken === token

        fun dispose() {
            drag?.cancel()
            if (refusal == null) saveTab(page)
            visibility = View.INVISIBLE
            root.removeView(this)
            canvas.nodeViews.remove(idAtMount, this)
            canvas.releaseHardwareLayer()
            canvas.invalidate()
            removeView(web)
            window?.destroy()
            web.destroy()
        }

        override fun onInitializeAccessibilityNodeInfo(info: AccessibilityNodeInfo) {
            super.onInitializeAccessibilityNodeInfo(info)
            canvas.nodeViews.join(idAtMount, this, info)
        }

        fun resize(n: SceneNode, width: Float, height: Float) {
            val w = inner(width, n.borderLeft, n.borderRight)
            val h = inner(height, n.borderTop, n.borderBottom)
            if (layoutParams.width == w && layoutParams.height == h) return
            // The engine drops a report for a width that it has left.
            if (layoutParams.width != w) fitted = ""
            layoutParams = LayoutParams(w, h, Gravity.LEFT or Gravity.TOP)
            radii[0] = Float.NaN
        }

        fun place(n: SceneNode, p: VideoProjection) {
            val d = canvas.density
            val w = layoutParams.width
            val h = layoutParams.height
            val left = inset(n.borderLeft)
            val top = inset(n.borderTop)
            val at = p.place(d)
            place = at
            alpha = p.alpha
            pivotX = p.widthDp * 0.5f * d - left
            pivotY = p.heightDp * 0.5f * d - top
            translationX = (if (at.upright) at.left.toFloat() else p.leftDp * d) + left
            translationY = (if (at.upright) at.top.toFloat() else p.topDp * d) + top
            scaleX = p.scale
            scaleY = p.scaleY
            rotation = p.rotationDeg
            if (at.clip == null) clip.set(0, 0, w, h) else clip.set(
                (at.clip.left - left).coerceIn(0, w),
                (at.clip.top - top).coerceIn(0, h),
                (at.clip.right - left).coerceIn(0, w),
                (at.clip.bottom - top).coerceIn(0, h),
            )
            clipBounds = clip
            n.radii(next, d)
            val (above, after, below, before) = listOf(n.borderTop, n.borderRight, n.borderBottom, n.borderLeft).map { inset(it).toFloat() }
            insetRadii(next, w + before + after, h + above + below, above, after, below, before)
            if (radii.contentEquals(next)) return
            next.copyInto(radii)
            corners.setInnerBox(0f, 0f, w.toFloat(), h.toFloat(), radii)
            invalidate()
        }

        override fun dispatchDraw(canvas: Canvas) {
            val save = canvas.save()
            canvas.clipPath(corners)
            super.dispatchDraw(canvas)
            canvas.restoreToCount(save)
        }

        override fun dispatchTouchEvent(event: MotionEvent): Boolean {
            if (event.actionMasked == MotionEvent.ACTION_DOWN &&
                !clip.contains(event.x.toInt(), event.y.toInt())) return false
            return drag?.dispatch(event) { super.dispatchTouchEvent(it) } ?: super.dispatchTouchEvent(event)
        }
    }
}

private const val TAG = "ExactFrame"

// The messages of one page that the app can still answer.
private const val MESSAGES = 64
internal const val MESSAGE_LENGTH = 65536

private class FrameClient(
    private val page: FrameDocument,
    private val dispose: () -> Unit,
    private val send: (Int, String, String, String) -> Unit,
) : WebViewClient() {
    val url = if (page.inline) "https://${UUID.randomUUID()}.exact.invalid/" else page.address

    override fun shouldInterceptRequest(view: WebView, request: WebResourceRequest): WebResourceResponse? {
        if (!page.inline || !request.isForMainFrame || request.url.toString() != url) return null
        return try {
            WebResourceResponse("text/html", "UTF-8", page.inlineHtml().inputStream())
        } catch (_: IllegalArgumentException) {
            WebResourceResponse("text/html", "UTF-8", 400, "Bad data", emptyMap(), null)
        }
    }

    override fun shouldOverrideUrlLoading(view: WebView, request: WebResourceRequest): Boolean {
        if (FrameDocument.link(request.url.scheme)) {
            if (!request.isForMainFrame) return false
            if (request.hasGesture() && !request.isRedirect) {
                send(FrameDocument.NAVIGATE, "", "", request.url.toString())
            }
            page.ask()
            return false
        }
        Log.w(TAG, BLOCKED)
        return true
    }

    override fun onPageStarted(view: WebView, url: String, icon: Bitmap?) = page.start()

    override fun doUpdateVisitedHistory(view: WebView, url: String, isReload: Boolean) {
        val failure = page.commit()
        send(FrameDocument.CHANGED, "", "", "")
        if (failure != null) failed(failure)
    }

    override fun onPageCommitVisible(view: WebView, url: String) {
        if (page.scripts && page.partition.isEmpty() && (!page.inline || url != this.url)) view.evaluateJavascript(LINK_POLICY, null)
    }

    override fun onPageFinished(view: WebView, url: String) {
        val failure = page.finish(url, view.url) ?: return
        if (failure.isNotEmpty()) return failed(failure)
        // The document can have reached its height before it loaded.
        if (page.fits) view.requestLayout()
        send(FrameDocument.LOAD, "", "", "")
        send(FrameDocument.SUCCEEDED, "", "", "")
    }

    private fun failed(reason: String) {
        Log.w(TAG, "iframe load failed ($reason)")
        send(FrameDocument.FAILED, "NetworkError", reason, "")
    }

    private fun failed(request: WebResourceRequest, reason: String, answered: Boolean) {
        if (request.isForMainFrame) page.fail(request.url.toString(), reason, answered)
    }

    override fun onReceivedError(view: WebView, request: WebResourceRequest, error: WebResourceError) =
        failed(request, error.description.toString(), answered = false)

    override fun onReceivedHttpError(view: WebView, request: WebResourceRequest, response: WebResourceResponse) =
        failed(request, "HTTP ${response.statusCode}", answered = true)

    override fun onRenderProcessGone(view: WebView, detail: RenderProcessGoneDetail): Boolean {
        Log.w(TAG, "iframe renderer exited")
        page.stop()
        send(FrameDocument.FAILED, "crashed", "the page's renderer ended", "")
        return page.rendererGone(dispose)
    }
}
