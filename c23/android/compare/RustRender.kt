package exact.android

import android.app.Activity
import android.os.SystemClock
import android.widget.FrameLayout
import capture.SurfaceCapture.*
import exact.android.images.ImageStore
import java.io.File
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [35], manifest = Config.NONE, qualifiers = QUALIFIERS)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
open class RustRender {
    internal open fun boot(activity: Activity, plan: ByteArray, planFile: File, measurer: TextMeasurer,
                           waker: AuthFenceWaker): Long =
        createStandalone(plan, null, WIDTH.toFloat(), HEIGHT.toFloat(),
            windowFont(activity.resources.displayMetrics, null), 0f, 0f, 0f, 0f, false, measurer, waker)

    internal open fun exerciseModule(activity: Activity, handle: Long, press: (String) -> Unit,
                                     capture: (String, String) -> Unit) = check(false) { "Missing module for $APP" }

    @Test open fun render() {
        Native.ensureLoaded()
        val controller = Robolectric.buildActivity(Activity::class.java)
        val activity = controller.get()
        // Config.NONE skips the theme in android/hybrid/app/src/main/AndroidManifest.xml.
        activity.setTheme(android.R.style.Theme_DeviceDefault_Light_NoActionBar)
        controller.setup()
        val dm = activity.resources.displayMetrics
        val photos = if (APP == "apple-images") ImageRun() else null
        val transport = HttpTransport({ photos ?: error("No HTTP") }, false)
        val images = ImageStore(activity, activity.assets, transport, { it }) { photos?.ready() }
        val scene = SceneState()
        var dialogs = emptyList<ExactDialogHost.DialogSpec>()
        scene.dialogTailHook = { buf ->
            ExactDialogHost.decodeTail(buf)?.let { (specs, order) ->
                check(order == specs.filter { it.open }.map { it.node })
                if (APP != "apple-alerts" && APP != "web-fixture/dialog-command") check(order.isEmpty())
                dialogs = specs
            }
        }
        val measurer = TextMeasurer(dm.density)
        val planFile = File(checkNotNull(System.getProperty("plan")))
        if (APP == "apple-vectors" || APP == "frame" || photos != null) {
            // Robolectric has no application APK here. Attach the same
            // baked catalogue that the upstream Android packager supplies.
            val path = planFile.resolveSibling(if (photos == null) "vectors.apk" else "images.apk")
            val assets = activity.assets
            val add = android.content.res.AssetManager::class.java.getMethod("addAssetPath", String::class.java)
            check(add.invoke(assets, path.absolutePath) as Int != 0)
            assets.open(if (photos == null) "vectors.bin" else "app_assets/sample.png").use { check(it.read() != -1) }
        }
        val vectors = ExactVectorRenderer(activity.assets)
        val theme = ExactThemeState()
        val palette = theme.initFrom(activity)
        val plan = planFile.readBytes()
        // Standalone builds without linked sources forward to Native.createWithKept.
        var ready = 0
        val waker = object : AuthFenceWaker {
            override fun onAuthFenceWake() { ++ready }
        }
        val handle = boot(activity, plan, planFile, measurer, waker)
        check(handle != 0L) { "JNI boot rejected" }
        fun reply() {
            check(ready == 1) { "Expected one pending source reply, found $ready" }
            --ready
            check(wake(handle, SystemClock.uptimeMillis()))
        }
        var fields: ExactFieldHost? = null
        var views: NativeViewsRun? = null
        try {
            theme.bootSession(handle, palette)
            photos?.bind(images, scene, handle)
            lateinit var canvas: ExactCanvasView
            val settlements = ArrayDeque<() -> Unit>()
            canvas = ExactCanvasView(activity, scene, measurer, images, vectors, theme,
                { rev, id, gen -> check(Native.press(handle, rev, id, gen, SystemClock.uptimeMillis())) },
                { _, _ -> }, { rev, id, gen, kind, value ->
                    check(APP == "apple-gestures")
                    // Match OwnerDispatch. A release can restore the same authored
                    // transform without sending another style delta.
                    val settled = canvas.releaseSettlement(id, kind)
                    check(Native.nativeEvent(handle, rev, id, gen, kind, value, SystemClock.uptimeMillis()))
                    if (settled != null) settlements.addLast(settled)
                }, {})
            canvas.becomeGround()
            vectors.attach(scene)
            if (APP == "frame" || APP == "stocktake") views = NativeViewsRun(activity, scene, canvas, handle)
            val surface = if (APP in setOf("apple-fields", "apple-list", "notes", "studio", "files", "stocktake")) {
                val root = views?.surface ?: FrameLayout(activity).apply { addView(canvas) }
                fields = ExactFieldHost(activity, activity.packageName, root, scene, canvas,
                    onDispatchText = { id, rev, gen, value, secure, settled ->
                        check(!secure && scene.nodes[id]?.testId == when (APP) {
                            "notes" -> "title"
                            "studio" -> "colour"
                            "stocktake" -> "code"
                            "apple-list" -> "search"
                            else -> error("Unexpected edit")
                        })
                        check(Native.text(handle, rev, id, gen, value, secure, SystemClock.uptimeMillis()))
                        settled(gen, true, Native.fieldEditQueued(handle, rev, id, gen))
                    },
                    onDispatchEnd = { _, _, _, _, _, _ -> error("Unexpected submit") },
                    onDispatchFocus = { _, _, _, _ -> })
                root
            } else views?.surface ?: canvas
            activity.setContentView(surface)
            canvas.requestFocus()
            layout(surface)

            fun syncScene(phase: String, changed: Boolean? = true) {
                var count = 0
                var measureList = (APP == "apple-list" || APP == "files") && phase == "loaded"
                while (true) {
                    val delta = Native.takeDelta(handle)
                    if (delta == null) {
                        if (!measureList) break
                        measureList = false
                        // The first scene only contains the bootstrap rows.
                        // Report the top of the list to measure its viewport.
                        val tag = if (APP == "files") "entries" else "rows"
                        val rows = scene.nodes.values.single { it.testId == tag }
                        check(Native.scroll(handle, rows.id, rows.scrollY, SystemClock.uptimeMillis()))
                        continue
                    }
                    check(++count <= 32) { "Scene failed to settle" }
                    val flight = Native.inFlightSeq(handle)
                    canvas.syncAccessibilityTrackingBeforeDelta()
                    if (views != null) views.apply(delta, flight) else {
                        scene.applyDelta(delta)
                        canvas.onSceneUpdated()
                        check(Native.acknowledgeDelta(handle, flight, scene.revision, scene.generation))
                    }
                    if (photos != null)
                        syncSceneImageDemands(scene, images, dm.density, WIDTH.toFloat(), HEIGHT.toFloat())
                }
                while (settlements.isNotEmpty()) settlements.removeFirst().invoke()
                val error = Native.lastError(handle)
                check(error.isEmpty()) { error }
                check(changed == null || (count > 0) == changed) { "Unexpected scene delta count $count for $phase" }
            }

            fun capture(phase: String, label: String, changed: Boolean = true, afterDraw: Runnable? = null) {
                syncScene(phase, changed)
                check(dialogs.none { it.open }) { "Cannot capture the ground through an open dialog" }
                // Ground content excludes covered routes and separate dialog windows.
                val nodes = scene.nodes.values.filter { node ->
                    generateSequence(node) { scene.nodes[it.parentId] }
                        .none { it.isCovered || it.isDialogRoot || it.opacity <= 0f }
                }.sortedBy { it.id }
                val data = nodes.joinToString("") {
                    "${it.testId}\t${it.text}\t${it.x}\t${it.y}\t${it.width}\t${it.height}\n"
                }
                check(nodes.any { it.text == label }) { "No label '$label': $data" }
                fields?.let {
                    it.sync(false)
                    val expected = when (APP) {
                        "apple-fields" -> 3
                        "studio", "files", "stocktake" -> 1
                        "notes" -> if (phase.endsWith("detail")) 1 else 0
                        else -> if (phase in setOf("initial", "search", "changed")) 1 else 0
                    }
                    check(it.bindings.size == expected) { "Expected $expected native inputs, found ${it.bindings.size}" }
                }
                if (APP == "apple-gestures") settleGestures()
                draw(surface, phase, data, afterDraw)
            }

            fun press(tag: String) {
                val node = scene.nodes.values.single { it.testId == tag }
                check(Native.press(handle, scene.revision, node.id, node.generation, SystemClock.uptimeMillis())) {
                    "press $tag: ${Native.lastError(handle)}"
                }
            }
            if (APP == "stocktake") {
                capture("initial", "Try LIME-42")
                val field = checkNotNull(fields).bindings.values.single().view
                check(field.text.isEmpty())
                field.setText("A.4")
                capture("typed", "Try LIME-42")
                check(field.text.toString() == "A.4")
                checkNotNull(views).checkStock()
            } else if (views != null) {
                views.exerciseFrame(::press) { phase, label -> capture(phase, label) }
            } else if (APP == "sentry") {
                syncScene("initializing")
                fun disabled(tag: String) = scene.nodes.values.single { it.testId == tag }.isDisabled
                check(disabled("send") && disabled("message"))
                exerciseModule(activity, handle, ::press) { phase, label -> capture(phase, label) }
                check(!disabled("send") && !disabled("message"))
            } else if (APP == "process-identity") {
                exerciseModule(activity, handle, ::press) { phase, label -> capture(phase, label) }
            } else if (APP == "web-fixture/dialog-command") {
                capture("initial", "0")
                press("reveal")
                syncScene("open")
                val close = dialogs.single { it.open }.actions.single { it.testId == "close" }
                check(close.enabled && close.title == "Close")
                check(DialogNative.activateDialogAction(handle, scene.revision, close.node,
                    close.generation, SystemClock.uptimeMillis()))
                capture("closed", "1")
            } else if (APP == "hello") {
                capture("initial", "Hello world")
            } else if (APP == "web-fixture/tabs") {
                capture("initial", "home")
                press("increment"); capture("incremented", "Home 1")
                press("push-collection"); capture("collection", "collection")
                press("tab-search"); capture("search", "search")
                press("tab-cart"); capture("cart", "cart")
                press("tab-home"); capture("retained", "collection")
                press("increment"); capture("second", "Home 2")
            } else if (APP == "web-fixture/texts") {
                capture("initial", "1 items")
                press("run"); capture("added", "2 items")
                press("run"); capture("third", "3 items")
            } else if (APP == "koma") {
                capture("initial", "Press Control+Shift+PrintScreen to capture once.")
                check(ready == 0)
                val title = scene.nodes.values.single { it.text == "Capture all displays" }
                val button = scene.nodes.getValue(title.parentId)
                check(Native.press(handle, scene.revision, button.id, button.generation, SystemClock.uptimeMillis()))
                capture("pending", "Capturing")
                reply()
                capture("done", "App window: 402 × 920 px, 160 DPI.")
            } else if (APP == "files") {
                capture("initial", "Opening folder…")
                reply()
                capture("loaded", "Alpha.txt")
                press("open-0")
                capture("selected", "Preview")
                press("preview")
                reply()
                capture("preview", "Hello from Files.")
            } else if (APP == "sdui-demo") {
                // Leave the feed pending. This route uses only the original
                // Contract's preview and the fallback for a closed sandbox.
                syncScene("startup")
                val feed = HttpTransport.decodeRequestsFrame(checkNotNull(Native.takeHttpRequests(handle))).single()
                check(feed.method == "GET" && feed.url == "https://sdui-demo.example/api/screen?section=overview")
                press("nav-artifacts")
                capture("preview", "Sandbox closed (0 live WebViews).")
            } else if (photos != null) {
                photos.exercise(handle, scene, canvas, images, ::syncScene, ::press) {
                    capture(it, "Remote image: error", false)
                }
            } else if (APP == "apple-navigation") {
                fun link(tag: String): String? {
                    val node = scene.nodes.values.single { it.testId == tag }
                    return HrefNative.pressOrExternalHref(handle, scene.revision, node.id,
                        node.generation, SystemClock.uptimeMillis(), "")
                }
                capture("initial", "0")
                check(link("external") == "https://example.com")
                press("chrome"); capture("transparent", "Change chrome")
                press("chrome"); capture("hidden", "Change chrome")
                press("reset"); capture("reset", "Home")
                check(link("detail") == null); capture("detail", "1 move")
                check(Native.back(handle, SystemClock.uptimeMillis(), canvas.lastPredictiveBackExpectedVisit()))
                capture("back", "1")
                check(link("detail") == null); capture("second", "2 moves")
                check(Native.back(handle, SystemClock.uptimeMillis(), canvas.lastPredictiveBackExpectedVisit()))
                capture("returned", "2")
            } else if (APP == "product-tabs") {
                fun control(title: String): SceneNode {
                    val label = scene.nodes.values.single { it.text == title }
                    return generateSequence(label) { scene.nodes[it.parentId] }.first { it.isPressable }
                }
                fun activate(title: String, phase: String, expected: String) {
                    val button = control(title)
                    check(Native.press(handle, scene.revision, button.id, button.generation, SystemClock.uptimeMillis()))
                    capture(phase, expected)
                }
                fun upload() = scene.nodes.values.single { it.kind == KIND_PROGRESS && it.isAxValued }.axValue
                capture("initial", "A waxed canvas tote.")
                check(control("Details").isAxSelected && control("All").isAxChecked)
                check(upload() == AX_VALUE_MAX * 4 / 10)
                activate("Reviews", "reviews", "4.8 from 210 reviews.")
                activate("Stock", "stock", "12 in stock.")
                check(control("Stock").isAxSelected && !control("Reviews").isAxSelected)
                activate("Open", "filtered", "Open")
                check(control("Open").isAxChecked && !control("All").isAxChecked)
                activate("Sort by price", "sorted", "Sort by price")
                check(control("Sort by price").isAxPressed)
                activate("Reload", "reloaded", "Reload")
                activate("Upload more", "uploaded", "Upload more")
                check(upload() == AX_VALUE_MAX * 8 / 10)
                activate("Hide promo", "hidden", "Free shipping this week")
                activate("Delete item", "confirm", "This cannot be undone.")
                activate("Cancel", "cancelled", "12 in stock.")
                activate("Delete item", "reopened", "Delete")
                activate("Delete", "dismissed", "12 in stock.")
            } else if (APP == "apple-text") {
                capture("initial", "Product details")
            } else if (APP == "forma-starter") {
                capture("initial", "0 actions")
                press("starter-primary"); capture("primary", "1 action")
                press("starter-secondary"); capture("secondary", "2 actions")
                press("starter-tertiary"); capture("tertiary", "3 actions")
                press("starter-icon"); capture("icon", "4 actions")
            } else if (APP == "apple-appearance") {
                fun node(tag: String) = scene.nodes.values.single { it.testId == tag }
                fun scrollSection(phase: String) {
                    val heading = scene.nodes.values.single { it.text == "Peaks" }
                    val list = generateSequence(heading) { scene.nodes[it.parentId] }
                        .first { it.maxScrollY > 0f }
                    check(list.moveScroll(0f, 104f))
                    canvas.scrolledLocally(list)
                    check(Native.scroll(handle, list.id, list.scrollY, SystemClock.uptimeMillis()))
                    // The Android canvas moves this non-virtualized list locally.
                    // The scroll report does not move the heading independently.
                    capture(phase, "Peak", changed = false)
                    check(list.moveScroll(0f, 0f))
                    canvas.scrolledLocally(list)
                    check(Native.scroll(handle, list.id, list.scrollY, SystemClock.uptimeMillis()))
                    syncScene("restore-$phase", changed = false)
                }
                capture("initial", "0")
                scrollSection("sticky")
                check(node("faded").opacity == 0f)
                check(node("inherited-none").isPointerNone)
                check(node("styled-disabled").isDisabled)
                press("transparent-hit"); capture("transparent-hit", "1")
                press("restored"); capture("restored", "2")
                press("toggle-disabled"); capture("enabled", "2")
                check(!node("styled-disabled").isDisabled)
                press("styled-disabled"); capture("styled", "3")
                press("advance"); capture("half", "3")
                check(node("faded").opacity == 0.5f)
                scrollSection("static")
                press("advance"); capture("opaque", "3")
                check(node("faded").opacity == 1f)
                press("toggle-disabled"); capture("disabled", "3")
                check(node("styled-disabled").isDisabled)
            } else if (APP == "apple-vectors") {
                capture("initial", "Ready")
                press("icon-button"); capture("pressed", "Pressed")
                press("disable"); capture("disabled", "Pressed")
                check(scene.nodes.values.single { it.testId == "disabled-button" }.isDisabled)
                press("disable"); capture("enabled", "Pressed")
                check(!scene.nodes.values.single { it.testId == "disabled-button" }.isDisabled)
                press("disabled-button"); capture("ready", "Ready")
                press("unrelated"); capture("bumped", "1")
            } else if (APP == "apple-gestures") {
                prepareGestures()
                capture("initial", "Exact Gestures")
                swipeFirstRow(canvas)
                capture("deleted", "Swipes: 0 (none) · Rows: 2 · Holds: 0 · Drops: 0")
                swipeFirstRow(canvas)
                capture("single", "Swipes: 0 (none) · Rows: 1 · Holds: 0 · Drops: 0")
                swipeFirstRow(canvas)
                capture("empty", "Swipes: 0 (none) · Rows: 0 · Holds: 0 · Drops: 0")
                press("toggle-drawer"); capture("open", "Drawer: 124px")
                press("toggle-drawer"); capture("closed", "Drawer: 64px")
                swipe(canvas, 80, 138, 175)
                capture("right", "Swipes: 1 (right)")
                swipe(canvas, 365, 138, -285)
                capture("left", "Swipes: 2 (left)")
                swipe(canvas, 90, 138, 110)
                capture("rest", "Swipes: 2 (left)", changed = false)
                swipe(canvas, 80, 138, 175)
                capture("reversed", "Swipes: 3 (right)")
                // Unmount the committed swipe, then return to verify a fresh mount.
                press("tab-reorder"); capture("reorder", "Drops: 0 · none")
                check(scene.nodes.values.none { it.testId == "swipe-card" })
                reorder(canvas) { phase, label -> capture(phase, label) }
                press("reset-reorder"); capture("reset", "Drops: 0 · none")
                press("tab-gestures"); capture("remounted", "Swipes: 3 (right)")
                gesturesAfterRemount(canvas) { phase, label -> capture(phase, label) }
                press("close-sheet"); capture("sheet-closed", "Detent: 0px")
            } else if (APP == "apple-fields") {
                capture("initial", "Next")
                press("advance"); capture("full-name", "Next")
                press("advance"); capture("empty", "Next")
            } else if (APP == "apple-list") {
                val data = File(checkNotNull(System.getProperty("listData")))
                val headers = HttpTransport.encodeHeadersFrame(listOf("content-type" to "application/json"))
                fun readPage(n: Int) = HttpTransport.decodeRequestsFrame(checkNotNull(Native.takeHttpRequests(handle)))
                    .also { batch -> check(batch.size == 1) { "Page $n requests: ${batch.map { it.url }}" } }
                    .single().also { check(it.url == "https://list.example/rows/$n" && it.method == "GET") }
                capture("initial", "0|2|false|0")
                val request = readPage(1)
                val search = checkNotNull(fields).bindings.values.single().view
                search.setText("blue")
                capture("search", "blue")
                check(Native.takeHttpRequests(handle) == null)
                // The Rust owner clock uses monotonic time outside Robolectric.
                val timer = DoubleArray(3)
                val token = Native.nextDeadline(handle, timer)
                check(token != 0L && timer[0] in 0.0..300.0 && timer[2] == 0.0)
                Thread.sleep(kotlin.math.ceil(timer[0]).toLong() + 1L)
                check(Native.wakeDeadline(handle, token, SystemClock.uptimeMillis()) == 1)
                val find = HttpTransport.decodeRequestsFrame(checkNotNull(Native.takeHttpRequests(handle))).single()
                check(find.url == "https://list.example/search/blue" && find.method == "GET")
                check(Native.completeHttp(handle, find.id, 200, headers,
                    data.resolve("search.json").readBytes(), SystemClock.uptimeMillis()))
                search.setText("later")
                // Close after sampling the field but before PNG compression
                // can consume the real 300 ms search deadline on a busy JVM.
                capture("changed", "later") {
                    check(Native.nextDeadline(handle, timer) != 0L)
                    press("close-search")
                }
                capture("closed", "0|2|false|0")
                check(Native.nextDeadline(handle, timer) == 0L)
                check(Native.takeHttpRequests(handle) == null) { "Closing search must cancel the second request" }
                check(Native.completeHttp(handle, request.id, 200, headers,
                    data.resolve("page-1.json").readBytes(), SystemClock.uptimeMillis()))
                capture("loaded", "Amber 1.1")
                fun scrollTo(top: Int) {
                    val rows = scene.nodes.values.single { it.testId == "rows" }
                    check(rows.moveScroll(rows.scrollX, top.toFloat()))
                    canvas.scrolledLocally(rows)
                    check(Native.scroll(handle, rows.id, rows.scrollY, SystemClock.uptimeMillis()))
                }
                for (n in 2..4) {
                    scrollTo(440 + (n - 2) * 40 * 44)
                    capture("loading-$n", "${(n - 1) * 40}|$n|false|${n - 1}")
                    check(Native.completeHttp(handle, readPage(n).id, 200, headers,
                        data.resolve("page-$n.json").readBytes(), SystemClock.uptimeMillis()))
                    capture("loaded-$n", "${n * 40}|${n + 1}|${n == 4}|${n - 1}")
                }
                scrollTo(6160)
                capture("last", "160|5|true|4")
                scrollTo(0)
                capture("returned", "Amber 1.1")
            } else if (APP == "studio") {
                fun readStudio(method: String, path: String) =
                    HttpTransport.decodeRequestsFrame(checkNotNull(Native.takeHttpRequests(handle)))
                        .single().also { check(it.url == "http://127.0.0.1:4740$path" && it.method == method) }
                val headers = HttpTransport.encodeHeadersFrame(listOf("content-type" to "application/json"))
                capture("initial", "Exact Studio")
                check(Native.completeHttp(handle, readStudio("GET", "/board").id, 200, headers,
                    BOARD.toByteArray(), SystemClock.uptimeMillis()))
                capture("board", "Select")
                press("select-notes")
                check(Native.completeHttp(handle, readStudio("POST", "/select/notes").id, 409, headers,
                    "{}".toByteArray(), SystemClock.uptimeMillis()))
                capture("refused", "select: HTTP 409 from http://127.0.0.1:4740")
                check(Native.completeHttp(handle, readStudio("GET", "/board").id, 200, headers,
                    BOARD.replace("\"live\":false", "\"live\":true").toByteArray(), SystemClock.uptimeMillis()))
                capture("updated", "Deselect")
                fun submit(path: String, reply: String) {
                    val post = readStudio("POST", path)
                    if (path == "/edit") {
                        val body = org.json.JSONObject(post.body.decodeToString())
                        check(body.get("token") == "note.ink" && body.get("value") == "#ff6600" && body.length() == 2)
                    }
                    check(Native.completeHttp(handle, post.id, 200, headers,
                        reply.toByteArray(), SystemClock.uptimeMillis()))
                    check(Native.completeHttp(handle, readStudio("GET", "/board").id, 200, headers,
                        BOARD.toByteArray(), SystemClock.uptimeMillis()))
                }
                press("deselect-notes")
                submit("/deselect/notes", ACCEPTED)
                capture("deselected", "Select")
                check(scene.nodes.values.none { it.testId == "refused-message" })
                checkNotNull(fields).bindings.values.single().view.setText("#ff6600")
                capture("edited", "#ff6600")
                press("edit"); submit("/edit", LOCKED)
                capture("locked", "Choose another token")
                press("edit"); submit("/edit", ACCEPTED)
                capture("accepted", "#ff6600")
                check(scene.nodes.values.none { it.testId == "edit-refused-message" })
            } else if (APP == "notes") {
                fun readNotes(path: String = "/notes") = HttpTransport.decodeRequestsFrame(checkNotNull(Native.takeHttpRequests(handle)))
                    .single().also { check(it.url == "https://notes.example$path" && it.method == "GET") }
                val headers = HttpTransport.encodeHeadersFrame(listOf("content-type" to "application/json"))
                check(Native.completeHttp(handle, readNotes().id, 503, headers, "{}".toByteArray(), SystemClock.uptimeMillis()))
                capture("failed", "Couldn’t load the notes list. Retry")
                press("retry-list")
                val reply = File(checkNotNull(System.getProperty("notes"))).readBytes()
                check(Native.completeHttp(handle, readNotes().id, 200, headers, reply, SystemClock.uptimeMillis()))
                capture("loaded", "Groceries")
                press("row-1"); capture("pending-detail", "Save")
                check(Native.completeHttp(handle, readNotes("/notes/1").id, 503, headers,
                    "{}".toByteArray(), SystemClock.uptimeMillis()))
                capture("failed-detail", "Couldn’t load this note. Retry")
                press("retry-detail"); capture("retrying-detail", "Save")
                val note = File(checkNotNull(System.getProperty("notes"))).resolveSibling("note-1.json")
                check(Native.completeHttp(handle, readNotes("/notes/1").id, 200, headers,
                    note.readBytes(), SystemClock.uptimeMillis()))
                capture("detail", "Groceries")
                check(Native.back(handle, SystemClock.uptimeMillis(), canvas.lastPredictiveBackExpectedVisit()))
                capture("back", "Groceries")
                fun deliver(id: Long, status: Int, filename: String? = null) {
                    val bytes = filename?.let { note.resolveSibling(it).readBytes() } ?: "{}".toByteArray()
                    check(Native.completeHttp(handle, id, status, headers, bytes, SystemClock.uptimeMillis()))
                }
                fun save(): Long {
                    press("save")
                    val request = HttpTransport.decodeRequestsFrame(checkNotNull(Native.takeHttpRequests(handle))).single()
                    check(request.method == "PATCH" && request.url == "https://notes.example/notes/2")
                    val body = org.json.JSONObject(request.body.decodeToString())
                    check(body.get("id") == "2" && body.get("title") == "Ideas, sorted" && body.length() == 2)
                    return request.id
                }
                press("row-2")
                deliver(readNotes("/notes/2").id, 200, "note-2.json")
                capture("second-detail", "Ideas")
                val title = checkNotNull(fields).bindings.values.single().view
                title.setText("Ideas, sorted")
                capture("edited-detail", "Ideas, sorted")
                deliver(save(), 500)
                deliver(readNotes().id, 200, "notes.json")
                capture("failed-save-detail", "The note couldn't be saved.")
                deliver(save(), 200, "note-2-saved.json")
                deliver(readNotes().id, 200, "notes-saved.json")
                capture("saved-detail", "Ideas, sorted")
                check(scene.nodes.values.none { it.testId == "error" })
                check(Native.back(handle, SystemClock.uptimeMillis(), canvas.lastPredictiveBackExpectedVisit()))
                capture("updated", "Ideas, sorted")
                press("row-1"); capture("leaving-detail", "Save")
                val pending = readNotes("/notes/1").id
                check(Native.back(handle, SystemClock.uptimeMillis(), canvas.lastPredictiveBackExpectedVisit()))
                capture("cancelled", "Ideas, sorted")
                val cancelled = java.nio.ByteBuffer.wrap(checkNotNull(Native.takeAbortedHttp(handle)))
                    .order(java.nio.ByteOrder.LITTLE_ENDIAN)
                check(cancelled.int == 1 && cancelled.long == pending && !cancelled.hasRemaining())
            } else if (APP == "apple-alerts") {
                fun text(tag: String) = scene.nodes.values.single { it.testId == tag }.text
                fun pressCaption(caption: String) {
                    val title = scene.nodes.values.single { it.text == caption }
                    val node = scene.nodes.getValue(title.parentId)
                    check(node.isPressable)
                    check(Native.press(handle, scene.revision, node.id, node.generation, SystemClock.uptimeMillis()))
                    syncScene(caption)
                }
                fun open(tag: String): ExactDialogHost.DialogSpec {
                    press(tag)
                    syncScene(tag)
                    return dialogs.single { it.open }
                }
                fun choose(action: ExactDialogHost.AlertActionSpec, phase: String, state: String, cancels: Int) {
                    check(action.enabled)
                    check(DialogNative.activateDialogAction(handle, scene.revision, action.node,
                        action.generation, SystemClock.uptimeMillis()))
                    capture(phase, state)
                    check(text("state") == state && text("cancels") == "cancels:$cancels")
                }
                fun confirm(tag: String, phase: String, state: String, modified: Boolean = false) {
                    val alert = open("open")
                    check(alert.title == "Remove item?" && alert.message == "This cannot be undone.")
                    val actions = alert.actions.associateBy { it.testId }
                    check(actions.getValue("keep").title == if (modified) "Another action" else "Keep")
                    check(actions.getValue("remove").enabled == !modified)
                    choose(actions.getValue(tag), phase, state, 0)
                }
                capture("initial", "Open alert")
                check(text("state") == "none|0" && text("cancels") == "cancels:0")
                check(dialogs.size == 3)
                confirm("keep", "kept", "keep|1")
                confirm("remove", "removed", "remove|2")
                press("widen")
                syncScene("widen")
                pressCaption("Disable action")
                confirm("cancel", "cancelled", "remove|3", modified = true)

                val guard = open("open-guarded")
                check(!DialogNative.dismissDialog(handle, guard.node, guard.generation, true, SystemClock.uptimeMillis()))
                syncScene("prevented")
                val guarded = dialogs.single { it.open }
                check(guarded.node == guard.node && guarded.generation == guard.generation)
                check(text("state") == "remove|3" && text("cancels") == "cancels:1")
                choose(guarded.actions.single { it.title == "Done guarded" }, "guarded-closed", "remove|4", 1)

                val sheet = open("open-sheet")
                check(scene.nodes.getValue(sheet.node).height == 240f)
                pressCaption("Resize")
                check(scene.nodes.getValue(sheet.node).height == 288f)
                press("close-sheet")
                capture("sheet-closed", "remove|5")
                check(text("state") == "remove|5" && text("cancels") == "cancels:1")
            } else {
                check(APP == "apple-tabs")
                capture("initial", "Products")
                val requests = checkNotNull(Native.takeHttpRequests(handle))
                val req = HttpTransport.decodeRequestsFrame(requests).single()
                check(req.url == "https://products.example/items" && req.method == "GET")
                // Leave the request unanswered while the user opens a detail,
                // covers it, and returns to the still-empty product list.
                press("pending"); capture("pending-detail", "Product detail")
                press("cover"); capture("covered-detail", "Covered products")
                press("uncover"); capture("uncovered-detail", "Product detail")
                check(Native.back(handle, SystemClock.uptimeMillis(), canvas.lastPredictiveBackExpectedVisit()))
                capture("pending-return", "Products")
                check(scene.nodes.values.none { it.testId == "row-31" })
                val headers = HttpTransport.encodeHeadersFrame(listOf("content-type" to "application/json"))
                check(Native.completeHttp(handle, req.id, 200, headers, REPLY.toByteArray(), SystemClock.uptimeMillis()))
                capture("loaded", "Canvas bag")
                press("row-31"); capture("detail", "Product detail")
                press("tab-search"); capture("search", "Search products")
                press("tab-saved"); capture("saved", "Saved products")
                press("tab-home"); capture("return", "Product detail")
                check(Native.back(handle, SystemClock.uptimeMillis(), canvas.lastPredictiveBackExpectedVisit()))
                capture("back", "Canvas bag")
                press("cover"); capture("covered", "Covered products")
                press("uncover"); capture("uncovered", "Canvas bag")
            }
            check(Native.takeHttpRequests(handle) == null)
            check(ready == 0)
        } finally {
            views?.close()
            fields?.destroy()
            controller.pause().stop().destroy()
            images.shutdown()
            if (photos == null) Native.destroy(handle) else photos.close(handle)
        }
    }
}
