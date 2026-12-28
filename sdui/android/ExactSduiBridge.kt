// Opt-in Android JNI & Material BottomSheetDialog host bridge for Exact SDUI
// (`X3RS` + `X3WD` + HWUI runtime VectorScene + Tier 2b jailed artifact sheet, `LLP 1020`, `LLP 1210.000`).
package dev.exact.sdui

import android.content.Context
import android.content.DialogInterface
import android.os.Build
import android.os.Bundle
import android.os.SystemClock
import android.util.Log
import android.view.GestureDetector
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.accessibility.AccessibilityNodeInfo
import android.view.accessibility.AccessibilityNodeProvider
import android.view.inputmethod.EditorInfo
import android.view.inputmethod.InputConnection
import android.view.inputmethod.InputConnectionWrapper
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebView
import android.webkit.WebViewClient
import android.widget.TextView
import androidx.webkit.WebMessageCompat
import androidx.webkit.WebViewCompat
import androidx.webkit.WebViewFeature
import com.google.android.material.bottomsheet.BottomSheetDialog
import java.io.ByteArrayInputStream
import java.util.UUID

class ExactSduiBridge(
    sessionId: Long,
    envelopeDigest: Long,
    viewportHeightPx: Float,
) : AutoCloseable {
    private var handle: Long = nativeCreateHost(sessionId, envelopeDigest, viewportHeightPx)
    private var activeSheet: BottomSheetDialog? = null

    fun setQuarantinePath(path: String): Int = nativeSetQuarantinePath(handle, path)

    fun registerComponent(name: String): Int = nativeRegisterComponent(handle, name)

    fun registerAction(name: String): Int = nativeRegisterAction(handle, name)

    fun mountSandboxedWidget(
        arenaId: Int,
        messageId: Long,
        widgetHash: Long,
        frame: ByteArray,
        fallback: String,
    ): Int = nativeMountX3wdWidget(handle, arenaId, messageId, widgetHash, frame, fallback)

    fun unmountArena(arenaId: Int): Int = nativeUnmountArena(handle, arenaId)

    fun setWidgetNumberCell(arenaId: Int, cellIdx: Int, value: Double): Int =
        nativeSetNumberCell(handle, arenaId, cellIdx, value)

    fun setWidgetBoolCell(arenaId: Int, cellIdx: Int, value: Boolean): Int =
        nativeSetBoolCell(handle, arenaId, cellIdx, value)

    fun setWidgetStringCell(arenaId: Int, cellIdx: Int, value: String): Int =
        nativeSetStringCell(handle, arenaId, cellIdx, value)

    fun pressWidgetNode(arenaId: Int, nodeIdx: Int, userGesture: Boolean): Int =
        nativePressNode(handle, arenaId, nodeIdx, userGesture)

    /** Status-framed `[i32_le status][length-prefixed WidgetEvent if len > 4]`. */
    fun takeWidgetEventFramed(arenaId: Int): ByteArray =
        nativeTakeWidgetEvent(handle, arenaId)

    fun deliverRemoteFrame(arenaId: Int, streamId: Long, frame: ByteArray): Int =
        nativeDeliverX3rsFrame(handle, arenaId, streamId, frame)

    fun deliverRemoteStream(arenaId: Int, streamId: Long, stream: ByteArray): Int =
        nativeDeliverX3rsStream(handle, arenaId, streamId, stream)

    fun remotePushBegin(arenaId: Int, streamId: Long, epoch: Long): Int =
        nativeRemotePushBegin(handle, arenaId, streamId, epoch)

    /** Feed binary push bytes; writes `[applied, keepalives]` into `outCounts` (len >= 2). */
    fun remotePushFeed(
        arenaId: Int,
        streamId: Long,
        chunk: ByteArray,
        outCounts: IntArray,
    ): Int = nativeRemotePushFeed(handle, arenaId, streamId, chunk, outCounts)

    /** Read committed cursor into `outCursor` (len >= 4): `[hasSkeleton, epoch, skeletonId, lastSeq]`. */
    fun remoteResumeCursor(arenaId: Int, outCursor: LongArray): Int =
        nativeRemoteResumeCursor(handle, arenaId, outCursor)

    /** Status-framed `[i32_le status][u64_le digest][u16_le name_len][name_utf8]` on status 0. */
    fun invokeServerActionFramed(arenaId: Int, nodeIdx: Int): ByteArray =
        nativeInvokeServerAction(handle, arenaId, nodeIdx)

    fun setRemoteIslandNumber(
        arenaId: Int,
        component: String,
        slot: String,
        key: String,
        value: Double,
    ): Int = nativeSetRemoteIslandNumber(handle, arenaId, component, slot, key, value)

    fun getRemoteIslandNumber(
        arenaId: Int,
        component: String,
        slot: String,
        key: String,
    ): Double? {
        val value = nativeGetRemoteIslandNumber(handle, arenaId, component, slot, key)
        return if (value.isNaN()) null else value
    }

    fun lowerChartVectorWire(arenaId: Int, chartIdx: Int, width: Float, height: Float): ByteArray? =
        nativeLowerChart(handle, arenaId, chartIdx, width, height)

    fun lowerChartScene(arenaId: Int, chartIdx: Int, width: Float, height: Float): ByteArray? =
        nativeLowerChartScene(handle, arenaId, chartIdx, width, height)

    fun copyLastTextsJson(): ByteArray? = nativeCopyLastTextsJson(handle)

    fun copyProjectedSceneJson(): ByteArray? = nativeCopyProjectedSceneJson(handle)

    fun copyArenaProjectedSceneJson(arenaId: Int): ByteArray? =
        nativeCopyArenaProjectedSceneJson(handle, arenaId)

    fun copyArenaProjectedSceneBin(arenaId: Int, sinceRevision: Int = 0): ByteArray? =
        nativeCopyArenaProjectedSceneBin(handle, arenaId, sinceRevision)

    fun copyArenaLeafScene(arenaId: Int, nodeIdx: Int, fontSizePt: Float = 17f): ByteArray? =
        nativeCopyArenaLeafScene(handle, arenaId, nodeIdx, fontSizePt)

    /**
     * Present one ephemeral jailed Android WebView in a Material BottomSheetDialog (`LLP 1020` §1-§2).
     * Zero live WebViews are ever mounted inside recycled chat list rows.
     *
     * [onWidgetEvent] gets the JSON `{"action": text, "payload": object}` of the document, once for
     * each tap, and only for an action that [registerAction] names.
     */
    fun openArtifactSheet(
        context: Context,
        artifactId: String,
        htmlDocument: String,
        largeDetent: Boolean = false,
        onWidgetEvent: (String) -> Unit,
    ) {
        dismissArtifactSheet()
        val needs = listOf(WebViewFeature.WEB_MESSAGE_LISTENER, WebViewFeature.DOCUMENT_START_SCRIPT)
        if (!needs.all(WebViewFeature::isFeatureSupported)) {
            activeSheet = BottomSheetDialog(context).apply {
                setContentView(
                    TextView(context).apply { text = "Update Android System WebView to open this." }
                )
                setOnDismissListener(::sheetClosed)
                show()
            }
            return
        }
        nativeOpenArtifactSheet(handle, artifactId, largeDetent)
        val nonce = UUID.randomUUID().toString().replace("-", "").take(16)
        val docUrl = "https://w-$nonce.exact.invalid/index.html"

        val webView = ArtifactWebView(context).apply {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                setRendererPriorityPolicy(WebView.RENDERER_PRIORITY_BOUND, true)
            }
            settings.apply {
                javaScriptEnabled = true
                allowFileAccess = false
                allowContentAccess = false
                domStorageEnabled = false
                databaseEnabled = false
                setGeolocationEnabled(false)
                setSupportMultipleWindows(false)
            }
            webViewClient = object : WebViewClient() {
                override fun shouldOverrideUrlLoading(
                    view: WebView,
                    request: WebResourceRequest,
                ): Boolean = true

                override fun shouldInterceptRequest(
                    view: WebView,
                    request: WebResourceRequest,
                ): WebResourceResponse {
                    return if (request.url.toString() == docUrl) {
                        WebResourceResponse(
                            "text/html",
                            "utf-8",
                            200,
                            "OK",
                            mapOf("Content-Security-Policy" to ARTIFACT_CSP),
                            ByteArrayInputStream(htmlDocument.toByteArray(Charsets.UTF_8)),
                        )
                    } else {
                        WebResourceResponse(
                            "text/plain",
                            "utf-8",
                            403,
                            "Forbidden",
                            emptyMap(),
                            ByteArrayInputStream(ByteArray(0)),
                        )
                    }
                }
            }
        }
        var start = 0L
        var count = 0
        // The sandbox gives the document an opaque origin, which no origin rule can name.
        WebViewCompat.addWebMessageListener(
            webView,
            "exactArtifactBridge",
            setOf("*"),
        ) { _, message, _, isMainFrame, _ ->
            // A closed sheet keeps its view until its listener runs, which is later.
            val fromSheet = isMainFrame && webView.isAttachedToWindow
            if (fromSheet && message.type == WebMessageCompat.TYPE_STRING) {
                val data = message.data ?: return@addWebMessageListener
                if (data.toByteArray(Charsets.UTF_8).size <= 4096) {
                    val now = SystemClock.uptimeMillis()
                    if (now - start >= 1000) {
                        start = now
                        count = 0
                    }
                    count += 1
                    if (count <= 64) receive(data, webView, onWidgetEvent)
                }
            }
        }
        WebViewCompat.addDocumentStartJavaScript(webView, FIRST_SCRIPT, setOf("*"))
        webView.loadUrl(docUrl)

        val dialog = BottomSheetDialog(context).apply {
            setContentView(webView)
            setOnDismissListener {
                webView.destroy()
                sheetClosed(it)
            }
        }
        activeSheet = dialog
        dialog.show()
    }

    private fun receive(text: String, webView: ArtifactWebView, onWidgetEvent: (String) -> Unit) {
        val status = nativeReceiveArtifactEvent(handle, text, webView.tapped)
        if (status == OK) {
            webView.tapped = false
            return onWidgetEvent(text)
        }
        val reason = when (status) {
            ERR_PROFILE_MISMATCH -> "no tap came before it"
            ERR_INVALID_ARG -> "registerAction does not name its action"
            ERR_BUDGET_EXCEEDED -> "it is longer than 4096 bytes"
            else -> "it is not {\"action\": text, \"payload\": object}"
        }
        Log.w("ExactSdui", "Dropped a text of the artifact: $reason")
    }

    fun dismissArtifactSheet() {
        val sheet = activeSheet ?: return
        sheet.dismiss()
        sheetClosed(sheet)
    }

    /** A dialog calls its listener later, when the next sheet can already be open. */
    private fun sheetClosed(sheet: DialogInterface) {
        if (activeSheet !== sheet) return
        activeSheet = null
        nativeDismissArtifactSheet(handle)
    }

    override fun close() {
        dismissArtifactSheet()
        if (handle != 0L) {
            nativeDestroyHost(handle)
            handle = 0L
        }
    }

    companion object {
        const val OK: Int = 0
        const val ERR_INVALID_ARG: Int = -1
        const val ERR_PROFILE_MISMATCH: Int = -2
        const val ERR_BUDGET_EXCEEDED: Int = -3
        const val ERR_INVALID_DATA: Int = -4
        const val ERR_BUFFER_TOO_SMALL: Int = -5
        const val ERR_QUARANTINED: Int = -6

        /**
         * Neither the content policy nor `shouldInterceptRequest` covers WebRTC. WebView runs this
         * first in every frame except a blank one. The sandbox keeps the document out of a blank
         * frame, which refuses a `javascript:` address because it has no default policy for trusted
         * types. The document needs that policy for `innerHTML`.
         */
        private const val FIRST_SCRIPT = """
            delete window.RTCPeerConnection;
            delete window.webkitRTCPeerConnection;
            trustedTypes.createPolicy("default", {
              createHTML: text => text,
              createScript: text => text,
              createScriptURL: text => text,
            });
        """

        private const val ARTIFACT_CSP =
            "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; " +
                "img-src data:image/png data:image/jpeg data:image/webp data:image/gif; " +
                "font-src data:; connect-src 'none'; frame-src 'none'; object-src 'none'; " +
                "base-uri 'none'; form-action 'none'; sandbox allow-scripts allow-forms; " +
                "require-trusted-types-for 'script'"

        fun loadLibrary(name: String = "sdui_android") {
            System.loadLibrary(name)
        }

        @JvmStatic external fun nativeCreateHost(sessionId: Long, envelopeDigest: Long, viewportHeightPx: Float): Long
        @JvmStatic external fun nativeSetQuarantinePath(handle: Long, path: String): Int
        @JvmStatic external fun nativeDestroyHost(handle: Long)
        @JvmStatic external fun nativeRegisterComponent(handle: Long, name: String): Int
        @JvmStatic external fun nativeRegisterAction(handle: Long, name: String): Int
        @JvmStatic external fun nativeMountX3wdWidget(
            handle: Long,
            arenaId: Int,
            messageId: Long,
            widgetHash: Long,
            frame: ByteArray,
            fallback: String,
        ): Int
        @JvmStatic external fun nativeUnmountArena(handle: Long, arenaId: Int): Int
        @JvmStatic external fun nativeSetNumberCell(handle: Long, arenaId: Int, cellIdx: Int, value: Double): Int
        @JvmStatic external fun nativeSetBoolCell(handle: Long, arenaId: Int, cellIdx: Int, value: Boolean): Int
        @JvmStatic external fun nativeSetStringCell(handle: Long, arenaId: Int, cellIdx: Int, value: String): Int
        @JvmStatic external fun nativePressNode(handle: Long, arenaId: Int, nodeIdx: Int, userGesture: Boolean): Int
        @JvmStatic external fun nativeTakeWidgetEvent(handle: Long, arenaId: Int): ByteArray
        @JvmStatic external fun nativeDeliverX3rsFrame(handle: Long, arenaId: Int, streamId: Long, frame: ByteArray): Int
        @JvmStatic external fun nativeDeliverX3rsStream(handle: Long, arenaId: Int, streamId: Long, stream: ByteArray): Int
        @JvmStatic external fun nativeRemotePushBegin(handle: Long, arenaId: Int, streamId: Long, epoch: Long): Int
        @JvmStatic external fun nativeRemotePushFeed(
            handle: Long,
            arenaId: Int,
            streamId: Long,
            chunk: ByteArray,
            outCounts: IntArray,
        ): Int
        @JvmStatic external fun nativeRemoteResumeCursor(handle: Long, arenaId: Int, outCursor: LongArray): Int
        @JvmStatic external fun nativeInvokeServerAction(handle: Long, arenaId: Int, nodeIdx: Int): ByteArray
        @JvmStatic external fun nativeSetRemoteIslandNumber(
            handle: Long,
            arenaId: Int,
            component: String,
            slot: String,
            key: String,
            value: Double,
        ): Int
        @JvmStatic external fun nativeGetRemoteIslandNumber(
            handle: Long,
            arenaId: Int,
            component: String,
            slot: String,
            key: String,
        ): Double
        @JvmStatic external fun nativeLowerChart(
            handle: Long,
            arenaId: Int,
            chartIdx: Int,
            width: Float,
            height: Float,
        ): ByteArray?
        @JvmStatic external fun nativeLowerChartScene(
            handle: Long,
            arenaId: Int,
            chartIdx: Int,
            width: Float,
            height: Float,
        ): ByteArray?
        @JvmStatic external fun nativeOpenArtifactSheet(handle: Long, artifactId: String, largeDetent: Boolean): Int
        @JvmStatic external fun nativeDismissArtifactSheet(handle: Long): Int
        @JvmStatic external fun nativeReceiveArtifactEvent(handle: Long, text: String, userGesture: Boolean): Int
        @JvmStatic external fun nativeCopyLastTextsJson(handle: Long): ByteArray?
        @JvmStatic external fun nativeCopyProjectedSceneJson(handle: Long): ByteArray?
        @JvmStatic external fun nativeCopyArenaProjectedSceneJson(handle: Long, arenaId: Int): ByteArray?
        @JvmStatic external fun nativeCopyArenaProjectedSceneBin(
            handle: Long,
            arenaId: Int,
            sinceRevision: Int,
        ): ByteArray?
        @JvmStatic external fun nativeCopyArenaLeafScene(
            handle: Long,
            arenaId: Int,
            nodeIdx: Int,
            fontSizePt: Float,
        ): ByteArray?
    }
}

/**
 * Knows whether a person has just tapped the document. The document cannot be asked, because its
 * scripts can change what a script of the host would read there.
 */
private class ArtifactWebView(context: Context) : WebView(context) {
    @Volatile private var tappedAt = 0L

    /** A tap counts for five seconds, as in Chromium, or until the host clears it. */
    var tapped: Boolean
        get() = tappedAt != 0L && SystemClock.uptimeMillis() - tappedAt < 5000
        set(value) {
            tappedAt = if (value) SystemClock.uptimeMillis() else 0L
        }

    private val taps = GestureDetector(
        context,
        object : GestureDetector.SimpleOnGestureListener() {
            override fun onSingleTapUp(event: MotionEvent): Boolean {
                tapped = true
                return false
            }
        },
    ).apply {
        // Otherwise the second of two quick taps, or a slow one, would not count.
        setOnDoubleTapListener(null)
        setIsLongpressEnabled(false)
    }

    override fun dispatchTouchEvent(event: MotionEvent): Boolean {
        taps.onTouchEvent(event)
        return super.dispatchTouchEvent(event)
    }

    /** A page's button hears Enter when it goes down and the space bar when it comes up. */
    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        val presses = when (event.keyCode) {
            KeyEvent.KEYCODE_ENTER, KeyEvent.KEYCODE_NUMPAD_ENTER, KeyEvent.KEYCODE_DPAD_CENTER ->
                event.action == KeyEvent.ACTION_DOWN && event.repeatCount == 0
            KeyEvent.KEYCODE_SPACE -> event.action == KeyEvent.ACTION_UP
            else -> false
        }
        if (presses) tapped = true
        return super.dispatchKeyEvent(event)
    }

    /** The on-screen keyboard sends a form without a key event, and calls this on its own thread. */
    override fun onCreateInputConnection(attributes: EditorInfo): InputConnection? {
        val page = super.onCreateInputConnection(attributes) ?: return null
        return object : InputConnectionWrapper(page, false) {
            override fun performEditorAction(action: Int): Boolean {
                tapped = true
                return super.performEditorAction(action)
            }
        }
    }

    /** A screen reader presses a control of the page without a touch. */
    override fun getAccessibilityNodeProvider(): AccessibilityNodeProvider? {
        val page = super.getAccessibilityNodeProvider() ?: return null
        return object : AccessibilityNodeProvider() {
            override fun performAction(id: Int, action: Int, arguments: Bundle?): Boolean {
                if (action == AccessibilityNodeInfo.ACTION_CLICK) tapped = true
                return page.performAction(id, action, arguments)
            }

            override fun createAccessibilityNodeInfo(id: Int) = page.createAccessibilityNodeInfo(id)

            override fun findFocus(focus: Int) = page.findFocus(focus)

            override fun findAccessibilityNodeInfosByText(text: String, id: Int) =
                page.findAccessibilityNodeInfosByText(text, id)

            override fun addExtraDataToAccessibilityNodeInfo(
                id: Int, info: AccessibilityNodeInfo, key: String, arguments: Bundle?,
            ) = page.addExtraDataToAccessibilityNodeInfo(id, info, key, arguments)
        }
    }
}
