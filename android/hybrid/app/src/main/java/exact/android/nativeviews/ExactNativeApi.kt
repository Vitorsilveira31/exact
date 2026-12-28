package exact.android

import android.content.Context
import android.content.Intent
import android.os.Handler
import android.os.Looper
import android.view.Choreographer
import android.view.View
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicLong
import java.util.concurrent.atomic.AtomicReference
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine
import kotlin.math.max

/** Platform view type exposed to app-owned Kotlin native views (`LLP 1024`). */
typealias ExactNativeView = View
typealias ExactCommand = suspend (String, String, String, Map<String, Any?>) -> Any?

/** No single visible view has the ID that a command names, or that view left before its delivery. */
internal class ExactTargetGone : IllegalStateException("View command target is gone")

/** Entry point generated in the app's isolated Kotlin module (`-module-name exact-app-modules`). */
interface ExactModuleEntry {
    fun create(context: ExactModuleContext): ExactModule
}

/** Android reports cancelled pickers with Activity.RESULT_CANCELED. */
class ExactActivityResult internal constructor(val resultCode: Int, val data: Intent?)

/** Main-thread slot. A result code is never reused across an activity recreation. */
internal class ExactPresentationGate {
    @Volatile var generation = 0L
        private set
    var foreground = false
        private set
    private var consumed = 0L
    private var owner = 0L
    private var pending = 0
    private var permissions: Set<String>? = null
    var nextCode = 0x4000
        private set

    fun restore(saved: Int) {
        nextCode = maxOf(nextCode, saved)
    }

    private var buffered: (() -> Unit)? = null

    fun resume() {
        foreground = true
        val deliver = buffered
        buffered = null
        deliver?.invoke()
    }

    fun deliverWhenResumed(leases: Map<Long, ExactModuleContext>, deliver: () -> Unit) {
        val ticket = owner
        val lease = leases[ticket] ?: return
        val guarded = { if (owner == ticket && leases[ticket] === lease) deliver() }
        if (foreground) guarded() else buffered = guarded
    }

    fun pause() {
        foreground = false
        generation++
    }

    fun acquire(ticket: Long, activation: Long, observed: Long): Boolean {
        if (!foreground || generation != observed || activation <= consumed || ticket <= 0) return false
        consumed = activation
        if (owner != 0L) return false
        owner = ticket
        return true
    }

    fun begin(ticket: Long, names: Set<String>?): Int {
        check(foreground && ticket > 0 && owner == ticket && pending == 0) { "No presentation slot" }
        check(nextCode <= 0xffff) { "Android activity result codes exhausted" }
        permissions = names
        pending = nextCode++
        return pending
    }

    fun take(code: Int, names: Set<String>?): Boolean {
        if (pending == 0 || pending != code || permissions != names || owner == 0L) return false
        pending = 0
        permissions = null
        return true
    }

    fun cancelPermission(code: Int): Boolean = permissions != null && take(code, permissions)

    fun release(ticket: Long, finish: (Int) -> Unit): Boolean {
        if (owner != ticket || owner == 0L) return false
        val activity = if (permissions == null) pending else 0
        owner = 0
        buffered = null
        pending = 0
        permissions = null
        if (activity != 0) finish(activity)
        return true
    }
}

/** One replaceable value per lease, including while the owner is accepting its last sample. */
internal class LatestSamples(
    private val schedule: (() -> Unit) -> Unit,
    private val publish: suspend (ByteArray) -> Unit,
) : Continuation<Unit> {
    override val context = EmptyCoroutineContext
    private var latest: ByteArray? = null
    private var armed = false
    private var closed = false

    @Synchronized fun offer(bytes: ByteArray) {
        check(!closed) { "Subscription retired" }
        latest = bytes
        if (!armed) {
            armed = true
            schedule(::flush)
        }
    }

    private fun flush() {
        val value = synchronized(this) { latest.also { latest = null } } ?: return
        publish.startCoroutine(value, this)
    }

    @Synchronized override fun resumeWith(result: Result<Unit>) {
        if (result.isFailure) finish()
        if (latest != null) schedule(::flush) else armed = false
    }

    // A terminal reply supersedes undrawn values and travels through its own one-use ticket.
    @Synchronized fun finish() {
        closed = true
        latest = null
    }
}

/** Thread-safe idempotent cancellation handle for frame and timer subscriptions. */
class ExactTicket internal constructor(onStop: () -> Unit) {
    private val cancel = AtomicReference<(() -> Unit)?>(onStop)

    fun stop() {
        cancel.getAndSet(null)?.invoke()
    }
}

/** Frame tick delivered to [ExactModuleContext.frames]. */
data class ExactFrameTick(val now: Double, val dt: Double)

/** The person refused a permission. The app reads the code `PermissionDenied`. [message] stays private. */
class ExactPermissionDenied(message: String) : SecurityException(message)

/**
 * A failure that the app can tell from others. The app reads [code], which is 1 to 64 printable ASCII
 * characters without a space, and [reason]. Put no token, address or text of a library in either.
 */
class ExactCallFailure(val code: String, val reason: String, cause: Throwable? = null) : Exception(reason, cause) {
    init {
        require(code.length in 1..64 && code.all { it in '!'..'~' }) { "A failure code has 1 to 64 printable ASCII characters" }
    }
}

/**
 * Session-scoped timing and scheduling surface passed to [ExactModule] (`P12`: zero
 * process-wide mutable state). Safe to invoke `frames()`, `after()`, and `ExactTicket.stop()`
 * from worker threads as well as the main UI thread.
 */
class ExactModuleContext internal constructor(
    androidContext: Context? = null,
    private val postDelayedHook: ((Long, Runnable) -> Unit)? = null,
    private val removeCallbacksHook: ((Runnable) -> Unit)? = null,
    private val scheduleFrameHook: ((Choreographer.FrameCallback) -> Unit)? = null,
    private val cancelFrameHook: ((Choreographer.FrameCallback) -> Unit)? = null,
    private val postMainHook: ((() -> Unit) -> Unit)? = null,
    private val session: ExactModuleContext? = null,
    internal val publish: (suspend (ByteArray) -> Unit)? = null,
) {
    constructor() : this(androidContext = null)

    private var latest: LatestSamples? = null

    @Synchronized internal fun publishLatest(bytes: ByteArray) {
        check(!closed)
        val stream = latest ?: LatestSamples({ flush ->
            postMain {
                lateinit var frame: ExactTicket
                frame = frames {
                    frame.stop()
                    flush()
                }
            }
        }, checkNotNull(publish)).also { latest = it }
        stream.offer(bytes)
    }

    @Synchronized internal fun finishSamples() {
        latest?.finish()
    }

    internal var permissions: (suspend (Set<String>) -> Map<String, Boolean>)? = null
    internal var launch: (suspend (Intent) -> ExactActivityResult)? = null

    /** The screen that asked is gone. Only a call that presents ends with it. */
    @Volatile internal var orphaned = false
    @Volatile internal var orphan: (() -> Unit)? = null

    /**
     * Asks for a permission the app declares. Throws SecurityException if no press in the foreground
     * started the call, or if Android closed the dialog without an answer.
     */
    suspend fun requestPermission(name: String): Boolean =
        requestPermissions(listOf(name)).getValue(name)

    /** Ask for related permissions together. Android can grant only some of them. */
    suspend fun requestPermissions(names: List<String>): Map<String, Boolean> {
        val requested = names.toSet()
        require(requested.isNotEmpty() && requested.size == names.size) { "Expected distinct permission names" }
        return checkNotNull(permissions) { "No permission request slot" }(requested)
    }

    /** Launch a picker whose result belongs to this invocation. */
    suspend fun present(intent: Intent): ExactActivityResult =
        checkNotNull(launch) { "No presentation slot" }(intent)

    private class FrameEntry(
        val stopped: AtomicBoolean,
        val body: (ExactFrameTick) -> Unit,
    )

    @Volatile private var contextRef: Context? = androidContext
    private val mainHandler: Handler by lazy { Handler(Looper.getMainLooper()) }
    private val nextId = AtomicLong(1L)
    private val frameCallbacks = LinkedHashMap<Long, FrameEntry>(4)
    private val timers = HashMap<Long, Runnable>(4)
    private var frameScheduled = false
    private var dispatchingFrame = false
    private var paused = false
    @Volatile private var closed = false
    @Volatile private var hidden = false

    /**
     * Whether the activity of this call is stopped, as it is until `onStart`. What a call reads now, it
     * reads in the background.
     */
    var stopped: Boolean
        get() = (session ?: this).hidden
        internal set(value) { hidden = value }

    /** Read on the main thread. A dialog can take focus while the activity stays resumed. */
    val resumed: Boolean
        get() = !stopped && !(session ?: this).paused

    private class CaptureScope {
        val lock = Any()
        val tickets = ArrayList<ExactTicket>(2)
        var failed = false
        var settled = false
        var forwardedTo: CaptureScope? = null
    }

    private var lastFrameNanos = 0L
    private val activeTicketCapture = ThreadLocal<CaptureScope?>()

    /**
     * Propagate any active publication ticket-capture scope onto a task dispatched to a worker
     * thread or reusable executor, restoring the worker thread's previous capture context once the
     * task finishes so failed scopes never poison subsequent work on pooled threads.
     */
    fun captureTask(task: Runnable): Runnable {
        val captured = activeTicketCapture.get() ?: return task
        return Runnable {
            val prev = activeTicketCapture.get()
            activeTicketCapture.set(captured)
            try {
                task.run()
            } finally {
                if (prev == null) {
                    activeTicketCapture.remove()
                } else {
                    activeTicketCapture.set(prev)
                }
            }
        }
    }

    /** Kotlin-lambda overload of [captureTask]. */
    fun captureTask(task: () -> Unit): () -> Unit {
        val captured = activeTicketCapture.get() ?: return task
        return {
            val prev = activeTicketCapture.get()
            activeTicketCapture.set(captured)
            try {
                task()
            } finally {
                if (prev == null) {
                    activeTicketCapture.remove()
                } else {
                    activeTicketCapture.set(prev)
                }
            }
        }
    }

    internal fun <T> captureTicketsOnFailure(block: () -> T): T {
        val scope = CaptureScope()
        val prev = activeTicketCapture.get()
        activeTicketCapture.set(scope)
        var succeeded = false
        return try {
            val result = block()
            succeeded = true
            result
        } finally {
            if (prev == null) {
                activeTicketCapture.remove()
            } else {
                activeTicketCapture.set(prev)
            }
            if (succeeded) {
                val inherited = synchronized(scope.lock) {
                    val copy = if (prev != null && scope.tickets.isNotEmpty()) {
                        ArrayList(scope.tickets)
                    } else {
                        null
                    }
                    scope.tickets.clear()
                    if (prev != null) {
                        scope.forwardedTo = prev
                    } else {
                        scope.settled = true
                    }
                    copy
                }
                if (prev != null && inherited != null) {
                    var target: CaptureScope = prev
                    var cancelLate = false
                    while (true) {
                        val next = synchronized(target.lock) {
                            when {
                                target.failed -> {
                                    cancelLate = true
                                    null
                                }
                                target.settled -> null
                                target.forwardedTo != null -> target.forwardedTo
                                else -> {
                                    target.tickets.addAll(inherited)
                                    null
                                }
                            }
                        }
                        if (next == null) break
                        target = next
                    }
                    if (cancelLate) {
                        for (ticket in inherited) {
                            try {
                                ticket.stop()
                            } catch (_: Throwable) {
                            }
                        }
                    }
                }
            } else {
                val toStop = synchronized(scope.lock) {
                    scope.failed = true
                    val copy = ArrayList(scope.tickets)
                    scope.tickets.clear()
                    copy
                }
                for (ticket in toStop) {
                    try {
                        ticket.stop()
                    } catch (_: Throwable) {
                    }
                }
            }
        }
    }

    /** Run [block] and unconditionally cancel any frames/timers scheduled while [block] executes. */
    internal fun cancelTicketsDuring(block: () -> Unit) {
        val scope = CaptureScope()
        val prev = activeTicketCapture.get()
        activeTicketCapture.set(scope)
        try {
            block()
        } finally {
            if (prev == null) {
                activeTicketCapture.remove()
            } else {
                activeTicketCapture.set(prev)
            }
            val toStop = synchronized(scope.lock) {
                scope.failed = true
                val copy = ArrayList(scope.tickets)
                scope.tickets.clear()
                copy
            }
            for (ticket in toStop) {
                try {
                    ticket.stop()
                } catch (_: Throwable) {
                }
            }
        }
    }

    private fun recordTicketBeforePost(ticket: ExactTicket): Boolean {
        var cur = activeTicketCapture.get() ?: return true
        while (true) {
            var nextScope: CaptureScope? = null
            var result: Boolean? = null
            var detach = false
            synchronized(cur.lock) {
                when {
                    cur.failed -> result = false
                    cur.settled -> {
                        detach = true
                        result = true
                    }
                    cur.forwardedTo != null -> nextScope = cur.forwardedTo
                    else -> {
                        cur.tickets.add(ticket)
                        result = true
                    }
                }
            }
            if (detach) activeTicketCapture.remove()
            if (result != null) return result
            cur = nextScope ?: return true
            activeTicketCapture.set(cur)
        }
    }

    val androidContext: Context?
        get() = contextRef

    internal fun requireAndroidContext(): Context =
        contextRef ?: throw IllegalStateException("ExactModuleContext has no active Android Context")

    private val choreographerCallback = object : Choreographer.FrameCallback {
        override fun doFrame(frameTimeNanos: Long) {
            if (closed || paused || frameCallbacks.isEmpty()) {
                frameScheduled = false
                lastFrameNanos = 0L
                return
            }
            val nowMs = frameTimeNanos / 1_000_000.0
            val dtMs = if (lastFrameNanos == 0L) 0.0 else max(0.0, (frameTimeNanos - lastFrameNanos) / 1_000_000.0)
            lastFrameNanos = frameTimeNanos
            val tick = ExactFrameTick(now = nowMs, dt = dtMs)
            val snapshot = ArrayList(frameCallbacks.entries)
            dispatchingFrame = true
            try {
                for ((id, entry) in snapshot) {
                    if (closed || paused) break
                    if (!entry.stopped.get() && frameCallbacks.containsKey(id)) {
                        try {
                            entry.body(tick)
                        } catch (t: Throwable) {
                            android.util.Log.w("Exact", "module frame callback failed: ${t::class.java.simpleName}")
                        }
                    }
                }
            } finally {
                dispatchingFrame = false
                frameScheduled = false
            }
            if (!closed && !paused && frameCallbacks.isNotEmpty()) {
                frameScheduled = true
                scheduleFrame(this)
            } else {
                lastFrameNanos = 0L
            }
        }
    }

    fun frames(body: (ExactFrameTick) -> Unit): ExactTicket {
        if (closed) return ExactTicket {}
        val id = nextId.getAndIncrement()
        val stopped = AtomicBoolean(false)
        val ticket = ExactTicket {
            if (stopped.compareAndSet(false, true)) {
                postMain { removeFrame(id) }
            }
        }
        if (!recordTicketBeforePost(ticket)) {
            stopped.set(true)
            return ExactTicket {}
        }
        postMain {
            if (closed || stopped.get()) return@postMain
            frameCallbacks[id] = FrameEntry(stopped, body)
            ensureFrameLoop()
        }
        return ticket
    }

    fun after(ms: Double, body: () -> Unit): ExactTicket {
        require(ms.isFinite()) { "ExactModuleContext.after delay must be finite" }
        if (closed) return ExactTicket {}
        val id = nextId.getAndIncrement()
        val delayMs = if (ms > 0.0) ms.coerceAtMost(31_536_000_000.0).toLong() else 0L
        val stopped = AtomicBoolean(false)
        val ticket = ExactTicket {
            if (stopped.compareAndSet(false, true)) {
                postMain {
                    timers.remove(id)?.let(::removeCallbacks)
                }
            }
        }
        if (!recordTicketBeforePost(ticket)) {
            stopped.set(true)
            return ExactTicket {}
        }
        postMain {
            if (closed || stopped.get()) return@postMain
            val runnable = Runnable {
                if (closed || stopped.get()) return@Runnable
                if (timers.remove(id) == null) return@Runnable
                try {
                    body()
                } catch (t: Throwable) {
                    android.util.Log.w("Exact", "module timer callback failed: ${t::class.java.simpleName}")
                }
            }
            timers[id] = runnable
            postDelayed(delayMs, runnable)
        }
        return ticket
    }

    internal fun <T> ifCurrent(id: Long, leases: Map<Long, ExactModuleContext>, deliver: () -> T): T {
        check(leases[id] === this) { "Call retired" }
        return deliver()
    }

    internal fun postMain(block: () -> Unit) {
        if (closed) return
        val hook = postMainHook
        if (hook != null) {
            hook(block)
            return
        }
        if (Looper.myLooper() == Looper.getMainLooper()) {
            block()
        } else {
            mainHandler.post { if (!closed) block() }
        }
    }

    internal fun onPause() {
        paused = true
        if (frameScheduled && !dispatchingFrame) {
            frameScheduled = false
            cancelFrame(choreographerCallback)
        }
        lastFrameNanos = 0L
    }

    internal fun onResume() {
        paused = false
        ensureFrameLoop()
    }

    private val cleanup = ArrayList<() -> Unit>()
    private var services: MutableMap<Class<*>, AutoCloseable>? = null

    /** Share a provider between calls, streams and views until the session closes. */
    fun <T : AutoCloseable> service(type: Class<T>, create: () -> T): T {
        val owner = session ?: this
        synchronized(owner.cleanup) {
            check(!closed && !owner.closed)
            val map = owner.services ?: HashMap<Class<*>, AutoCloseable>().also { owner.services = it }
            val service = map.getOrPut(type) {
                create().also { owner.cleanup.add(it::close) }
            }
            check(!closed) { "Call retired" }
            return checkNotNull(type.cast(service))
        }
    }

    /** Detach an SDK observer on retirement. A late registration is disposed immediately. */
    fun onStop(stop: () -> Unit) {
        synchronized(cleanup) {
            if (!closed) {
                cleanup.add(stop)
                return
            }
        }
        stop()
    }

    internal fun retire() {
        // A queued SDK callback can run before main reaches the cleanup work.
        contextRef = null
        postMain { close() }
    }

    internal fun close() {
        val stops = synchronized(cleanup) {
            closed = true
            services = null
            cleanup.toList().also { cleanup.clear() }
        }
        finishSamples()
        permissions = null
        launch = null
        for (stop in stops) runCatching { stop() }
        frameCallbacks.clear()
        if (frameScheduled && !dispatchingFrame) {
            frameScheduled = false
            cancelFrame(choreographerCallback)
        }
        lastFrameNanos = 0L
        for (r in timers.values) removeCallbacks(r)
        timers.clear()
        contextRef = null
    }

    private fun postDelayed(ms: Long, runnable: Runnable) {
        val hook = postDelayedHook
        if (hook != null) hook(ms, runnable) else mainHandler.postDelayed(runnable, ms)
    }

    private fun removeCallbacks(runnable: Runnable) {
        val hook = removeCallbacksHook
        if (hook != null) hook(runnable) else mainHandler.removeCallbacks(runnable)
    }

    private fun scheduleFrame(cb: Choreographer.FrameCallback) {
        val hook = scheduleFrameHook
        if (hook != null) hook(cb) else Choreographer.getInstance().postFrameCallback(cb)
    }

    private fun cancelFrame(cb: Choreographer.FrameCallback) {
        val hook = cancelFrameHook
        if (hook != null) hook(cb) else Choreographer.getInstance().removeFrameCallback(cb)
    }

    private fun ensureFrameLoop() {
        if (!closed && !paused && !dispatchingFrame && !frameScheduled && frameCallbacks.isNotEmpty()) {
            frameScheduled = true
            lastFrameNanos = 0L
            scheduleFrame(choreographerCallback)
        }
    }

    private fun removeFrame(id: Long) {
        frameCallbacks.remove(id)
        if (!dispatchingFrame && frameCallbacks.isEmpty() && frameScheduled) {
            frameScheduled = false
            cancelFrame(choreographerCallback)
            lastFrameNanos = 0L
        }
    }
}

/**
 * Event emitter passed to each [ExactNativeInstance], matching `scene/tables/scene.json`
 * `native_events` wire ordinals (`LLP 1024`). Safe to call from worker threads as well as the
 * main UI thread: all emissions marshal onto the main UI thread before queuing into the session.
 */
class ExactNativeEvents internal constructor(
    private val emit: (wireKind: Int, value: String) -> Unit,
    private val onIntrinsicSize: (widthDp: Float, heightDp: Float, firstBaselineDp: Float?) -> Unit,
) {
    fun press() = emit(WIRE_ACTIVATE, "")
    fun change(value: String) = emit(WIRE_CONTROL_CHANGE, value)
    fun hover(over: Boolean) = emit(if (over) WIRE_HOVER_ENTER else WIRE_HOVER_LEAVE, "")
    fun focus() = emit(WIRE_FOCUS, "")
    fun blur() = emit(WIRE_BLUR, "")
    fun key(chord: String) = emit(WIRE_KEY, chord)
    fun submit() = emit(WIRE_SUBMIT, "")
    fun load() = emit(WIRE_LOAD, "")
    fun message(text: String) = emit(WIRE_MESSAGE, text)

    /** Dispatch the typed event declared by module.contract. Record payloads use JSONObject. */
    fun event(name: String, vararg args: Any?) {
        val values = org.json.JSONArray()
        for (arg in args) values.put(arg ?: org.json.JSONObject.NULL)
        message(org.json.JSONObject().put("exact:event", name).put("args", values).toString())
    }

    /** The natural size of the view. It clears a first baseline that an earlier call gave. */
    fun intrinsicSize(widthDp: Float, heightDp: Float) = onIntrinsicSize(widthDp, heightDp, null)

    /**
     * The natural size of the view and the distance from its top to the baseline of its first line
     * of text. A row with `align-items="baseline"` puts that baseline on the one of its other text.
     */
    fun intrinsicSize(widthDp: Float, heightDp: Float, firstBaseline: Float) =
        onIntrinsicSize(widthDp, heightDp, firstBaseline)

    internal companion object {
        const val WIRE_ACTIVATE = 0
        const val WIRE_FOCUS = 4
        const val WIRE_BLUR = 5
        const val WIRE_KEY = 6
        const val WIRE_HOVER_ENTER = 7
        const val WIRE_HOVER_LEAVE = 8
        const val WIRE_CONTROL_CHANGE = 20
        const val WIRE_LOAD = 21
        const val WIRE_MESSAGE = 22
        const val WIRE_SUBMIT = 23

        /** What a view sends on its own, also while another page covers it. */
        val REPORTS = WIRE_LOAD..WIRE_MESSAGE
    }
}

/** Base class for an app-owned Android native view instance (`modules/<slug>/android/`). */
abstract class ExactNativeInstance(val events: ExactNativeEvents) {
    /**
     * Marks an instance that draws above everything Exact draws in its window. Text, images and
     * controls show through its transparent parts. Use it only for a view with nothing after it
     * on the page, because it also covers what comes later.
     */
    interface WindowOverlay

    abstract val view: ExactNativeView
    abstract fun setProps(props: Map<String, String>)

    /**
     * The colours that the page gives this view: whether its `color-scheme` is dark, and its
     * `accent-color`, or null where the app sets none and the accent is that of the system.
     * Called on the main thread before the view is first shown and after every change of either.
     */
    open fun setColors(dark: Boolean, accent: Int?) {}

    /**
     * Called on the main thread for this accepted mount only. Return the value of the type that
     * module.contract gives after `->`. The result of any other command is ignored.
     */
    open fun command(name: String, arguments: Map<String, Any?>): Any? {
        throw UnsupportedOperationException("Unimplemented view command")
    }
    open fun destroy() {}
}

/**
 * Factory registering one custom hyphenated tag on an [ExactModule].
 * Fails loudly (`P13`) if `firstFrame = true` is requested, as Android does not yet implement
 * synchronous first-frame barrier deferral.
 */
class ExactNativeFactory(
    val firstFrame: Boolean = false,
    separateSurface: Boolean = false,
    private val builder: (ExactModule, Map<String, String>, ExactNativeEvents) -> ExactNativeInstance,
) {
    init {
        require(!firstFrame) { "ExactNativeFactory.firstFrame is not supported on Android" }
    }
    internal var requiresSeparateSurface: () -> Boolean = { separateSurface }
        private set

    internal fun create(
        module: ExactModule,
        props: Map<String, String>,
        events: ExactNativeEvents,
    ): ExactNativeInstance = builder(module, props, events)

    companion object {
        /** Bind a public tag to its package's own module, initialized only when mounted. */
        fun bind(provider: Lazy<ExactModule>, name: String) = ExactNativeFactory { _, props, events ->
            val owner = provider.value
            owner.views.getValue(name).create(owner, props, events)
        }.apply {
            requiresSeparateSurface = { provider.value.views.getValue(name).requiresSeparateSurface() }
        }

        inline fun <reified M : ExactModule> of(
            firstFrame: Boolean = false,
            separateSurface: Boolean = false,
            crossinline make: (M, Map<String, String>, ExactNativeEvents) -> ExactNativeInstance,
        ): ExactNativeFactory = ExactNativeFactory(firstFrame, separateSurface) { module, props, events ->
            val typed = module as? M
                ?: throw IllegalStateException("ExactNativeFactory expected ${M::class.java.name}, got ${module::class.java.name}")
            make(typed, props, events)
        }
    }
}

/**
 * Base class for a Kotlin view provider in `modules/<slug>/android/`.
 *
 * The generated registry references `fun exactModule(context: ExactModuleContext): ExactModule`
 * in the provider package. Operations use their generated suspending signatures.
 */
abstract class ExactModule(val context: ExactModuleContext) {
    val androidContext: Context
        get() = context.requireAndroidContext()

    open val views: Map<String, ExactNativeFactory> = emptyMap()
    open fun destroy() {}
}
