package dev.exact.canvas

import android.app.Notification
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.Color
import android.graphics.ImageDecoder
import android.graphics.drawable.Icon
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.os.ParcelFileDescriptor
import android.util.Log
import org.json.JSONArray
import org.json.JSONObject
import org.xmlpull.v1.XmlPullParser
import java.io.ByteArrayOutputStream
import java.io.File
import java.nio.ByteBuffer
import java.nio.file.Files
import java.util.UUID
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import kotlin.math.roundToInt

/**
 * The app's live activities on Android (LLP 1126 D13): each one an ongoing notification that asks to be promoted to a
 * Live Update ([Live Updates](https://developer.android.com/develop/ui/views/notifications/live-update)). What a
 * notification shows is the activity's `android` mapping in `app.json`, which the bake checked and the build wrote as
 * `res/raw/exact_activities.json` (`reach.androidActivities`): title, text, subText, Android 16 `ProgressStyle`
 * (progress, indeterminate, segments, points, tracker/start/end icons, styledByProgress), Android 17 `MetricStyle`
 * (with formatted fallback pre-37), status-bar chip, countdown/elapsed chronometer, deep-link tap URL, up to 3
 * interactive actions, category, lock-screen visibility, small/large icons, immediate dismissal tracking, and optional
 * direct FCM push handling (`push: true`).
 *
 * The host's sends come as requests (kind 24, [Requests]) on the main thread, `{"ticket", "command", "args"}` as the
 * runner wrote them, or `{"enumerate": true}`. Each send is answered by its ticket, `{"ticket", "status", "body": {"id"}}`
 * or `{"ticket", "status": 400, "error"}`, and then the activities the shade shows are listed, as Apple's arm answers
 * and lists (`host/apple/activityarm/ActivityArm.swift`).
 *
 * The activity's id is its notification's tag, so the list is read again from
 * [NotificationManager.getActiveNotifications] after the process is made again, and an activity the person dismissed
 * is gone from it: a later send to it is refused, so it is never posted again. Its kind rides in the notification's
 * extras; its state, which may hold fields the mapping does not show, is kept in the app's private preferences, since
 * a notification listener reads every extra.
 *
 * Each activity is an app group of its own, keyed by its id, with a summary, so the system does not bundle several
 * activities into one notification whose collapsed rows drop their progress and time: AOSP bundles an app's
 * notifications outside an app group once two are shown, and from Android 16 a group without its summary as well.
 * AOSP's shade shows a group of one child as that child and dismisses the summary with a dismissed child; a Live
 * Update may be a group child, though never a summary (LLP 1126 D13).
 *
 * `notify` and `cancel` reach the shade a few main-thread turns later. A send is answered once the shade shows what it
 * did, and until then the send's own post is the activity's, so a send that follows at once neither misses a start
 * nor revives an end. Direct FCM pushes (`handlePush`) hand off to the main thread so all `pending` and shade
 * transitions stay serialized on one thread and settle cleanly.
 */
object Activities {
    private const val TAG = "ExactActivities"
    /** Every activity's notification id; its tag tells them apart. */
    private const val ID = 0x61637476
    /** Every activity's group summary's id, tagged as its activity is. */
    private const val SUMMARY = ID + 1
    private const val KIND = "dev.exact.activity.kind"
    private const val SHAPE = "dev.exact.activity.shape"
    private const val ENDED = "dev.exact.activity.ended"
    private const val STALE = "dev.exact.activity.stale"
    /** When the activity started, which orders the list as ActivityKit's is: an update moves a notification's post time. */
    private const val STARTED = "dev.exact.activity.started"
    /** Each post's own mark, by which [settle] knows the shade shows it. */
    private const val POST = "dev.exact.activity.post"
    /** The preferences that keep each activity's state by id. */
    private const val STATES = "exact.activities"
    /** How often, and how many times, [settle] reads the shade again. */
    private const val SHOWN_MS = 25L
    private const val SHOWN_TRIES = 40
    /** How long an activity ended with the `default` policy stays, as iOS keeps one on the Lock Screen. */
    private const val KEPT_MS = 4 * 60 * 60 * 1000L
    /** Maximum UTF-8 byte length of a pushed activity state JSON payload (matches bake's 4 KB envelope cap). */
    private const val MAX_PUSH_STATE_BYTES = 4096
    /** Maximum UTF-8 byte length decoded when reading an `app:/` image into memory for `ImageDecoder`. */
    private const val MAX_ICON_BYTES = 8 * 1024 * 1024
    /** Maximum number of segments accepted for a single `ProgressStyle` bar. */
    private const val MAX_SEGMENTS = 64
    private const val MAX_SEGMENT_LENGTH = 1_000_000.0
    private const val PUSH_HANDOFF_SECONDS = 8L

    private const val ACTION_DISMISSED = "dev.exact.activity.DISMISSED"
    private const val ACTION_DISMISS = "dev.exact.activity.DISMISS"
    private const val EXTRA_ID = "dev.exact.activity.id"
    /** Unique per-start token guarding against stale dismiss broadcasts across restarts or reused explicit IDs. */
    private const val INSTANCE = "dev.exact.activity.instance"

    @Volatile var application: Context? = null
    private val main by lazy { Handler(Looper.getMainLooper()) }

    /** A send's post, or its cancel when [extras] is null, that the shade may not show yet. Main thread only. */
    private class Pending(val mark: Long, val extras: Bundle?)
    private val pending = HashMap<String, Pending>()

    /** Lists again when the next stale date or kept end passes. */
    private val deadline = Runnable { application?.let { report(it) } }

    /** Cached `symbol -> drawable resId` map loaded once from `res/xml/exact_shortcut_symbols.xml`. */
    @Volatile private var symbolCache: Map<String, Int>? = null

    /** Bounded main-thread cache for static manifest `assets/...` and `symbol:` icons, keyed by active asset root. */
    private val iconCache = object : LinkedHashMap<String, Icon>(16, 0.75f, true) {
        override fun removeEldestEntry(eldest: MutableMap.MutableEntry<String, Icon>?): Boolean = size > 32
    }

    /** Cached active generation's `kind -> shape` map from `plans/activities.json`, keyed by file stamp. */
    private var shapeCacheStamp: String? = null
    private var shapeCache: Map<String, String> = emptyMap()

    /** Cached active generation's `activities/<kind>.schema.json`, keyed by file stamp. */
    private val schemaCache = HashMap<String, Pair<String, JSONObject>>()

    /** Cached reflection handle for Android 16.1+ `Notification.Builder.setRequestPromotedOngoing(boolean)`. */
    private val requestPromotedMethod by lazy {
        runCatching {
            Notification.Builder::class.java.getMethod("setRequestPromotedOngoing", Boolean::class.javaPrimitiveType)
        }.getOrNull()
    }

    class Action(
        val title: String,
        val url: String? = null,
        val urlField: String? = null,
        val dismiss: Boolean = false,
        val icon: String? = null,
    )

    class Row(
        val kind: String,
        val channel: String,
        val title: String,
        val text: String? = null,
        val progress: String? = null,
        val chip: String? = null,
        val time: String? = null,
        val subText: String? = null,
        val indeterminate: String? = null,
        val segments: String? = null,
        val points: String? = null,
        val metrics: String? = null,
        val url: String? = null,
        val largeIcon: String? = null,
        val category: String? = null,
        val chronometer: String = "auto",
        val visibility: String = "private",
        val styledByProgress: Boolean = true,
        val icon: String? = null,
        val trackerIcon: String? = null,
        val startIcon: String? = null,
        val endIcon: String? = null,
        val actions: List<Action> = emptyList(),
        val push: Boolean = false,
    )

    @Volatile internal var rows: Map<String, Row>? = null

    private fun rows(context: Context): Map<String, Row> = rows ?: run {
        val id = context.resources.getIdentifier("exact_activities", "raw", context.packageName)
        val text = if (id == 0) "[]" else context.resources.openRawResource(id).bufferedReader().use { it.readText() }
        val list = JSONArray(text)
        (0 until list.length()).associate { i ->
            val row = list.getJSONObject(i)
            val android = row.getJSONObject("android")
            val field = { key: String -> android.optNonEmptyString(key) }
            val kind = row.getString("kind")
            val actionsArray = android.optJSONArray("actions")
            val actions = if (actionsArray == null) emptyList() else List(minOf(3, actionsArray.length())) { j ->
                val a = actionsArray.getJSONObject(j)
                Action(
                    title = a.getString("title"),
                    url = a.optNonEmptyString("url"),
                    urlField = a.optNonEmptyString("urlField"),
                    dismiss = a.optBoolean("dismiss", false),
                    icon = a.optNonEmptyString("icon"),
                )
            }
            kind to Row(
                kind = kind,
                channel = android.optNonEmptyString("channel") ?: Channels.DEFAULT,
                title = android.getString("title"),
                text = field("text"),
                progress = field("progress"),
                chip = field("chip"),
                time = field("when"),
                subText = field("subText"),
                indeterminate = field("indeterminate"),
                segments = field("segments"),
                points = field("points"),
                metrics = field("metrics"),
                url = field("url"),
                largeIcon = field("largeIcon"),
                category = field("category"),
                chronometer = android.optNonEmptyString("chronometer") ?: "auto",
                visibility = android.optNonEmptyString("visibility") ?: "private",
                styledByProgress = android.optBoolean("styledByProgress", true),
                icon = field("icon"),
                trackerIcon = field("trackerIcon"),
                startIcon = field("startIcon"),
                endIcon = field("endIcon"),
                actions = actions,
                push = row.optBoolean("push", false),
            )
        }.also { rows = it }
    }

    private class Refused(message: String) : Exception(message)

    /** A request of the host's, on the main thread. */
    fun request(body: String) {
        val context = application ?: run { Log.w(TAG, "no application for an activity request"); return }
        val request = JSONObject(body)
        if (request.optBoolean("enumerate")) return report(context)
        val ticket = request.getLong("ticket")
        try {
            val args = request.getJSONArray("args")
            val id = when (val command = request.getString("command")) {
                "startActivity" -> start(context, args.getString(0), args.getJSONObject(1))
                "updateActivity" -> update(context, args.getString(0), args.getJSONObject(1), args.optNullable(2) as? String, (args.optNullable(3) as? Number)?.toLong())
                "endActivity" -> end(context, args.getString(0), args.getJSONObject(1), args.opt(2))
                else -> throw Refused("unknown activity send $command")
            }
            settle(context, ticket, id, pending.getValue(id).mark, SHOWN_TRIES)
        } catch (e: Exception) {
            // A refusal of ours, or the platform's: a permission revoked or a channel deleted mid-call.
            Exact.activities(JSONObject().put("ticket", ticket).put("status", 400).put("error", if (e is Refused) e.message else "$e").toString())
            report(context)
        }
    }

    /**
     * Handle a direct FCM data-only push message targeting an Android Live Update (`exact_activity`: `start`, `update`,
     * or `end`). Only activities declared with `"push": true` are admitted. Parses and bounds-checks the payload on the
     * caller thread, then executes state mutations and shade settling strictly on the main thread. Returns true when
     * consumed.
     */
    fun handlePush(context: Context, data: Map<String, String>): Boolean {
        val command = data["exact_activity"]?.takeIf { it.isNotEmpty() } ?: return false
        if (command != "start" && command != "update" && command != "end") return true
        val id = data["id"]?.takeIf(::isSafeActivityId) ?: return true
        val rawState = data["state"]
        val parsedState = if (rawState != null) {
            if (rawState.toByteArray(Charsets.UTF_8).size > MAX_PUSH_STATE_BYTES) return true
            runCatching { JSONObject(rawState) }.getOrNull() ?: return true
        } else {
            if (command != "end") return true
            null
        }
        val app = context.applicationContext
        val work = Runnable {
            runCatching { executePushOnMain(app, command, id, data, parsedState) }
        }
        if (Looper.myLooper() == Looper.getMainLooper()) {
            work.run()
        } else {
            val done = CountDownLatch(1)
            val posted = main.post {
                try {
                    work.run()
                } finally {
                    done.countDown()
                }
            }
            if (posted) {
                try {
                    done.await(PUSH_HANDOFF_SECONDS, TimeUnit.SECONDS)
                } catch (_: InterruptedException) {
                    Thread.currentThread().interrupt()
                }
            }
        }
        return true
    }

    private fun executePushOnMain(
        app: Context,
        command: String,
        id: String,
        data: Map<String, String>,
        parsedState: JSONObject?,
    ) {
        val rawPolicy = data["policy"] ?: "default"
        val policy: Any = rawPolicy.toLongOrNull() ?: rawPolicy
        val immediateEndNow = command == "end" && parsedState == null &&
            (policy == "immediate" || (policy is Number && policy.toLong() <= System.currentTimeMillis()))
        // Stateless immediate end uses no assets or schemas; always allow cancelling a live notification.
        if (immediateEndNow) {
            val (row, _) = existing(app, id)
            if (!row.push) return
            val mark = System.nanoTime()
            pending[id] = Pending(mark, null)
            cancel(app, id)
            forget(app, id)
            settlePush(app, id, mark, SHOWN_TRIES)
            return
        }
        val presenterLive = Exact.live && (Exact.owner?.booted != false)
        val assetRoot = AssetRoot.resolveRoot(app, presenterLive = presenterLive)
        if (assetRoot === AssetRoot.ResolvedRoot.Unknown) return
        val pushShape = data["shape"]?.takeIf { it.isNotEmpty() }
        when (command) {
            "start" -> {
                val state = parsedState ?: return
                val kind = data["kind"]?.takeIf { it.isNotEmpty() } ?: return
                val row = rows(app)[kind] ?: return
                if (!row.push) return
                // Refuse to hijack or overwrite any existing or in-flight activity with the same tag.
                if (pending.containsKey(id) || active(app, id) != null) return
                val expectedShape = expectedShape(app, kind, assetRoot)
                if (expectedShape != null && pushShape != null && pushShape != expectedShape) return
                if (!conformsActivitySchema(app, kind, state, assetRoot)) return
                start(app, kind, state, explicitId = id, shape = expectedShape ?: pushShape, assetRoot = assetRoot)
            }
            "update" -> {
                val state = parsedState ?: return
                val (row, extras) = existing(app, id)
                if (!row.push) return
                val expectedShape = extras.getString(SHAPE) ?: expectedShape(app, row.kind, assetRoot)
                if (expectedShape != null && pushShape != null && pushShape != expectedShape) return
                if (!conformsActivitySchema(app, row.kind, state, assetRoot)) return
                val alert = data["alert"]?.takeIf { it.isNotEmpty() }
                val stale = data["stale"]?.toLongOrNull()
                update(app, id, state, alert, stale, assetRoot)
            }
            "end" -> {
                val (row, extras) = existing(app, id)
                if (!row.push) return
                val state = parsedState ?: states(app).getString(id, null)?.let {
                    runCatching { JSONObject(it) }.getOrNull()
                } ?: return
                if (parsedState != null) {
                    val expectedShape = extras.getString(SHAPE) ?: expectedShape(app, row.kind, assetRoot)
                    if (expectedShape != null && pushShape != null && pushShape != expectedShape) return
                    if (!conformsActivitySchema(app, row.kind, state, assetRoot)) return
                }
                end(app, id, state, policy, assetRoot)
            }
            else -> return
        }
        val mark = pending[id]?.mark ?: return
        settlePush(app, id, mark, SHOWN_TRIES)
    }

    /** Receives swipe-away (`deleteIntent`) and explicit dismiss action buttons to clean up immediately. */
    class DismissReceiver : BroadcastReceiver() {
        override fun onReceive(context: Context, intent: Intent) {
            val id = intent.getStringExtra(EXTRA_ID) ?: return
            val app = context.applicationContext
            val dismissedInstance = intent.getStringExtra(INSTANCE)
            if (!dismissedInstance.isNullOrEmpty()) {
                val liveInstance = pending[id]?.extras?.getString(INSTANCE)
                    ?: active(app, id)?.notification?.extras?.getString(INSTANCE)
                if (!liveInstance.isNullOrEmpty() && liveInstance != dismissedInstance) return
            }
            when (intent.action) {
                ACTION_DISMISS -> {
                    val mark = System.nanoTime()
                    pending[id] = Pending(mark, null)
                    cancel(app, id)
                    forget(app, id)
                    settlePush(app, id, mark, SHOWN_TRIES)
                }
                ACTION_DISMISSED -> {
                    val mark = System.nanoTime()
                    pending[id] = Pending(mark, null)
                    manager(app).cancel(id, SUMMARY)
                    forget(app, id)
                    settlePush(app, id, mark, SHOWN_TRIES)
                }
            }
        }
    }

    /**
     * Answer [ticket] once the shade shows [id]'s post [mark], or no longer shows [id] for a cancel, then list. A
     * later send to [id] settles this one. A post the shade has not shown after [SHOWN_TRIES] reads is refused, and a
     * start's is cancelled, so no notification outlives an id the app never received.
     */
    private fun settle(context: Context, ticket: Long, id: String, mark: Long, tries: Int) {
        val own = pending[id]?.takeIf { it.mark == mark }
        val posted = active(context, id)
        val shown = own == null || if (own.extras == null) posted == null else posted?.notification?.extras?.getLong(POST) == mark
        if (!shown && tries > 0) {
            main.postDelayed({ settle(context, ticket, id, mark, tries - 1) }, SHOWN_MS)
            return
        }
        if (own != null) pending.remove(id)
        val reply = JSONObject().put("ticket", ticket)
        if (shown || own.extras == null) reply.put("status", 200).put("body", JSONObject().put("id", id))
        else {
            if (posted == null) {
                cancel(context, id)
                forget(context, id)
            }
            reply.put("status", 400).put("error", "Android did not show activity $id's notification")
        }
        Exact.activities(reply.toString())
        report(context)
    }

    /** Ticket-less settle pass for FCM push updates and dismiss actions so `pending` never leaks. Main thread only. */
    private fun settlePush(context: Context, id: String, mark: Long, tries: Int) {
        val own = pending[id]?.takeIf { it.mark == mark }
        val posted = active(context, id)
        val shown = own == null || if (own.extras == null) posted == null else posted?.notification?.extras?.getLong(POST) == mark
        if (!shown && tries > 0) {
            main.postDelayed({ settlePush(context, id, mark, tries - 1) }, SHOWN_MS)
            return
        }
        if (own != null) {
            pending.remove(id)
            if (!shown && own.extras != null && posted == null) {
                cancel(context, id)
                forget(context, id)
            }
        }
        if (application != null && Exact.live) report(context)
    }

    /** In front again, or the shade closed over the app: the person may have dismissed an activity or changed what
     * Settings allows. */
    fun resumed() {
        val context = application ?: return
        if (rows(context).isNotEmpty()) report(context)
    }

    private fun JSONArray.optNullable(i: Int): Any? = if (i >= length() || isNull(i)) null else get(i)

    private fun JSONObject.optNullable(key: String): Any? = if (!has(key) || isNull(key)) null else get(key)

    private fun JSONObject.optNonEmptyString(key: String): String? =
        (optNullable(key) as? String)?.takeIf { it.isNotEmpty() }

    private fun isSafeActivityId(id: String): Boolean =
        id.isNotEmpty() && id.length <= 128 && id.all {
            it in 'A'..'Z' || it in 'a'..'z' || it in '0'..'9' || it == '.' || it == '_' || it == ':' || it == '-'
        }

    private fun isSafeAppPath(url: String): Boolean =
        url.startsWith("/") && !url.startsWith("//") && url.any { !it.isWhitespace() } &&
            url.none { it.isISOControl() || it == '\u2028' || it == '\u2029' }

    private fun manager(context: Context) = context.getSystemService(NotificationManager::class.java)!!

    private fun states(context: Context) = context.getSharedPreferences(STATES, Context.MODE_PRIVATE)

    private fun forget(context: Context, id: String) = states(context).edit().remove(id).apply()

    private fun active(context: Context, id: String) = manager(context).activeNotifications.firstOrNull { it.id == ID && it.tag == id }

    /** The summary first: Android cancels a summary's children with it, so the shade never shows it alone. */
    private fun cancel(context: Context, id: String) = manager(context).run {
        cancel(id, SUMMARY)
        cancel(id, ID)
    }

    private fun start(
        context: Context,
        kind: String,
        state: JSONObject,
        explicitId: String? = null,
        shape: String? = null,
        assetRoot: AssetRoot.ResolvedRoot = AssetRoot.resolveRoot(context, presenterLive = true),
    ): String {
        val row = rows(context)[kind] ?: throw Refused("activity $kind has no android mapping in app.json's live_activities")
        check(row, state)
        val manager = manager(context)
        if (!manager.areNotificationsEnabled()) throw Refused("notifications are off for this app: ask with requestNotificationPermission() first, or the person turns them on in Settings")
        if (manager.getNotificationChannel(row.channel) == null) Channels.ensure(context)
        if (manager.getNotificationChannel(row.channel)?.importance == NotificationManager.IMPORTANCE_NONE) throw Refused("the person turned off channel ${row.channel} in Settings")
        val id = explicitId ?: UUID.randomUUID().toString()
        val now = System.currentTimeMillis()
        val instance = UUID.randomUUID().toString()
        val resolvedShape = shape ?: expectedShape(context, kind, assetRoot)
        post(context, row, id, now, now, instance, state, alert = null, ended = null, stale = null, first = true, shape = resolvedShape, assetRoot = assetRoot)
        return id
    }

    private fun update(
        context: Context,
        id: String,
        state: JSONObject,
        alert: String?,
        stale: Long?,
        assetRoot: AssetRoot.ResolvedRoot = AssetRoot.resolveRoot(context, presenterLive = true),
    ): String {
        val (row, extras) = existing(context, id)
        check(row, state)
        if (extras.getLong(ENDED, 0) != 0L) throw Refused("activity $id has ended")
        post(
            context,
            row,
            id,
            System.currentTimeMillis(),
            extras.getLong(STARTED),
            extras.getString(INSTANCE),
            state,
            alert = alert,
            ended = null,
            stale = stale,
            first = false,
            shape = extras.getString(SHAPE),
            assetRoot = assetRoot,
        )
        return id
    }

    private fun end(
        context: Context,
        id: String,
        state: JSONObject,
        policy: Any?,
        assetRoot: AssetRoot.ResolvedRoot = AssetRoot.resolveRoot(context, presenterLive = true),
    ): String {
        val (row, extras) = existing(context, id)
        check(row, state)
        val now = System.currentTimeMillis()
        val until = when {
            policy == "immediate" -> now
            policy == "default" -> now + KEPT_MS
            policy is Number -> policy.toLong()
            else -> throw Refused("dismissal policy is immediate, default, or Unix milliseconds")
        }
        if (until > now) {
            post(
                context,
                row,
                id,
                now,
                extras.getLong(STARTED),
                extras.getString(INSTANCE),
                state,
                alert = null,
                ended = until,
                stale = null,
                first = false,
                shape = extras.getString(SHAPE),
                assetRoot = assetRoot,
            )
        } else {
            pending[id] = Pending(System.nanoTime(), null)
            cancel(context, id)
            forget(context, id)
        }
        return id
    }

    /** [id]'s row and its post's extras: this process's latest send to it, else the shade's. */
    private fun existing(context: Context, id: String): Pair<Row, Bundle> {
        val sent = pending[id]
        if (sent != null && sent.extras == null) throw Refused("activity $id has ended")
        val extras = sent?.extras ?: active(context, id)?.notification?.extras
            ?: throw Refused("no activity $id: it ended, or the person dismissed it")
        val kind = extras.getString(KIND)
        val row = rows(context)[kind] ?: throw Refused("activity $id's kind $kind has no android mapping")
        return row to extras
    }

    /** Read the active generation's baked shape digest for [kind] from `plans/activities.json` when available. */
    private fun expectedShape(context: Context, kind: String, assetRoot: AssetRoot.ResolvedRoot): String? {
        val file = AssetRoot.materializeFrom(context, assetRoot, "plans/activities.json") ?: return null
        val stamp = "${file.path}:${file.lastModified()}:${file.length()}"
        if (shapeCacheStamp != stamp) {
            shapeCacheStamp = stamp
            shapeCache = runCatching {
                val arr = JSONArray(file.readText())
                buildMap {
                    for (i in 0 until arr.length()) {
                        val obj = arr.optJSONObject(i) ?: continue
                        val k = obj.optNonEmptyString("kind") ?: continue
                        val s = obj.optNonEmptyString("shape") ?: continue
                        put(k, s)
                    }
                }
            }.getOrDefault(emptyMap())
        }
        return shapeCache[kind]
    }

    /** Validate a pushed state against the active generation's `activities/<kind>.schema.json` when present. */
    private fun conformsActivitySchema(context: Context, kind: String, state: JSONObject, assetRoot: AssetRoot.ResolvedRoot): Boolean {
        val file = AssetRoot.materializeFrom(context, assetRoot, "activities/$kind.schema.json") ?: return true
        val stamp = "${file.path}:${file.lastModified()}:${file.length()}"
        val cached = schemaCache[kind]
        val schema = if (cached != null && cached.first == stamp) {
            cached.second
        } else {
            runCatching { JSONObject(file.readText()) }.getOrNull()?.also { schemaCache[kind] = stamp to it }
        } ?: return false
        return conformsSchema(state, schema)
    }

    private fun conformsSchema(value: Any?, schema: JSONObject): Boolean {
        val anyOf = schema.optJSONArray("anyOf")
        if (anyOf != null) {
            return (0 until anyOf.length()).any { i ->
                anyOf.optJSONObject(i)?.let { conformsSchema(value, it) } == true
            }
        }
        return when (schema.optNonEmptyString("type")) {
            "null" -> value == null || value === JSONObject.NULL
            "boolean" -> value is Boolean
            "number" -> value is Number && value.toDouble().isFinite()
            "string" -> {
                if (value !is String) return false
                val enumValues = schema.optJSONArray("enum") ?: return true
                (0 until enumValues.length()).any { enumValues.optString(it) == value }
            }
            "array" -> {
                if (value !is JSONArray) return false
                val itemSchema = schema.optJSONObject("items") ?: return true
                (0 until value.length()).all { i ->
                    val elem = if (value.isNull(i)) null else value.get(i)
                    conformsSchema(elem, itemSchema)
                }
            }
            "object" -> {
                if (value !is JSONObject) return false
                val props = schema.optJSONObject("properties") ?: JSONObject()
                val req = schema.optJSONArray("required")
                if (req != null) {
                    for (i in 0 until req.length()) {
                        val key = req.optString(i)
                        if (!value.has(key)) return false
                    }
                }
                val allowExtra = schema.optBoolean("additionalProperties", true)
                val keys = value.keys()
                while (keys.hasNext()) {
                    val key = keys.next()
                    val propSchema = props.optJSONObject(key)
                    if (propSchema == null) {
                        if (!allowExtra) return false
                        continue
                    }
                    val propVal = if (value.isNull(key)) null else value.get(key)
                    if (!conformsSchema(propVal, propSchema)) return false
                }
                true
            }
            else -> false
        }
    }

    /** The state has each field [row] shows, of the type the bake checked against the declared shape. */
    private fun check(row: Row, state: JSONObject) {
        if (state.optNullable(row.title) !is String) throw Refused("activity ${row.kind}'s state has no string ${row.title}, which its notification's title shows")
        val stringFields = listOfNotNull(row.text, row.subText, row.chip, row.url, row.largeIcon) + row.actions.mapNotNull { it.urlField }
        for (field in stringFields) {
            if (!state.has(field)) throw Refused("activity ${row.kind}'s state has no field $field")
            val value = state.optNullable(field) ?: continue
            if (value !is String) throw Refused("activity ${row.kind}'s $field is not a string")
        }
        for (field in listOfNotNull(row.progress, row.time)) {
            if (!state.has(field)) throw Refused("activity ${row.kind}'s state has no field $field")
            val value = state.optNullable(field) ?: continue
            if (value !is Number) throw Refused("activity ${row.kind}'s $field is not a number")
        }
        row.indeterminate?.let { field ->
            if (!state.has(field)) throw Refused("activity ${row.kind}'s state has no field $field")
            val value = state.optNullable(field)
            if (value != null && value !is Boolean) throw Refused("activity ${row.kind}'s $field is not a boolean")
        }
        for (field in listOfNotNull(row.segments, row.points, row.metrics)) {
            if (!state.has(field)) throw Refused("activity ${row.kind}'s state has no field $field")
            val value = state.optNullable(field) ?: continue
            if (value !is JSONArray) throw Refused("activity ${row.kind}'s $field is not a list")
        }
    }

    private class SegmentSpec(val length: Int, val color: Int?)
    private class PointSpec(val position: Double, val color: Int?)
    private class MetricSpec(val label: String, val value: String)

    /**
     * Post [id]'s notification at [now]: ongoing and asking for promotion while it is live, an ordinary one that times
     * out once it has [ended]. Its first post alerts as its channel does, and an update only with an [alert], as
     * ActivityKit's. Its group's [summary] follows its [first] post and precedes its end.
     */
    private fun post(
        context: Context,
        row: Row,
        id: String,
        now: Long,
        started: Long,
        instance: String?,
        state: JSONObject,
        alert: String?,
        ended: Long?,
        stale: Long?,
        first: Boolean,
        shape: String? = null,
        assetRoot: AssetRoot.ResolvedRoot = AssetRoot.resolveRoot(context, presenterLive = true),
    ) {
        val text = { field: String? -> field?.let { state.optNullable(it) as? String } }
        val number = { field: String? -> field?.let { state.optNullable(it) as? Number }?.toDouble()?.takeIf { it.isFinite() } }
        val bool = { field: String? -> field?.let { state.optNullable(it) as? Boolean } }
        val mark = System.nanoTime()
        val extras = Bundle().apply {
            putString(KIND, row.kind)
            if (!shape.isNullOrEmpty()) putString(SHAPE, shape)
            putLong(STARTED, started)
            if (!instance.isNullOrEmpty()) putString(INSTANCE, instance)
            putLong(POST, mark)
            if (ended != null) putLong(ENDED, ended)
            if (stale != null) putLong(STALE, stale)
            if (ended == null) putBoolean(Notification.EXTRA_REQUEST_PROMOTED_ONGOING, true)
        }
        val smallIcon = icon(context, row.icon)
        val builder = Notification.Builder(context, row.channel)
            .setSmallIcon(smallIcon)
            .setContentTitle(text(row.title))
            .setContentIntent(tapIntent(context, id, text(row.url)))
            .setDeleteIntent(dismissBroadcast(context, id, ACTION_DISMISSED, "delete", instance))
            .setOngoing(ended == null)
            .setOnlyAlertOnce(alert == null)
            .setVisibility(visibilityOf(row.visibility))
            .setGroup(id)
            .addExtras(extras)
        if (ended == null && Build.VERSION.SDK_INT >= 36) {
            // EXTRA_REQUEST_PROMOTED_ONGOING (inlined compile-time string) and setRequestPromotedOngoing are API 36.1+,
            // and Android 16.0 SystemUI reads the extra directly.
            requestPromotedMethod?.let { runCatching { it.invoke(builder, true) } }
        }
        text(row.subText)?.let { builder.setSubText(it) }
        text(row.largeIcon)?.takeIf { !it.startsWith("symbol:") }?.let { iconFromSpec(context, it, maxPx = 192, assetRoot = assetRoot)?.let(builder::setLargeIcon) }

        val body = text(row.text)
        val progress = number(row.progress)
        val isIndeterminate = bool(row.indeterminate) == true
        val segments = parseSegments(row.segments?.let { state.optNullable(it) as? JSONArray })
        val points = parsePoints(row.points?.let { state.optNullable(it) as? JSONArray })
        val metrics = parseMetrics(row.metrics?.let { state.optNullable(it) as? JSONArray })
        val hasProgress = progress != null || isIndeterminate || segments.isNotEmpty()

        val resolvedCategory = categoryOf(row.category) ?: if (hasProgress) Notification.CATEGORY_PROGRESS else Notification.CATEGORY_STATUS
        builder.setCategory(resolvedCategory)

        body?.let { builder.setContentText(it) }
        alert?.let { builder.setTicker(it) }
        if (ended != null) builder.setTimeoutAfter(ended - now)

        // Chronometer / countdown time display.
        if (row.chronometer == "none") {
            builder.setShowWhen(false)
        } else {
            number(row.time)?.toLong()?.let { at ->
                when (row.chronometer) {
                    "countdown" -> builder.setWhen(at).setShowWhen(true)
                        .setUsesChronometer(ended == null && at > now)
                        .setChronometerCountDown(true)
                    "elapsed" -> builder.setWhen(at).setShowWhen(true)
                        .setUsesChronometer(ended == null && at <= now)
                        .setChronometerCountDown(false)
                    else -> builder.setWhen(at).setShowWhen(true)
                        .setUsesChronometer(ended == null)
                        .setChronometerCountDown(at > now)
                }
            }
        }

        if (hasProgress) {
            applyProgress(context, builder, row, progress, isIndeterminate, segments, points, assetRoot)
        } else if (metrics.isNotEmpty()) {
            applyMetrics(builder, body, metrics)
        } else if (body != null) {
            builder.setStyle(Notification.BigTextStyle().bigText(body))
        }

        if (Build.VERSION.SDK_INT >= 36 && ended == null) {
            text(row.chip)?.let { builder.setShortCriticalText(it) }
        }

        // Up to 3 interactive action buttons (deep-link or immediate dismiss).
        for ((index, action) in row.actions.take(3).withIndex()) {
            val actionPending = if (action.dismiss) {
                dismissBroadcast(context, id, ACTION_DISMISS, "action/$index", instance)
            } else {
                val targetUrl = action.url ?: text(action.urlField) ?: continue
                if (!isSafeAppPath(targetUrl)) continue
                tapIntent(context, id, targetUrl, "action/$index", requireUrl = true) ?: continue
            }
            val actionIcon = action.icon?.takeIf { it.startsWith("symbol:") }?.let { iconFromSpec(context, it, maxPx = 48, assetRoot = assetRoot) }
            builder.addAction(Notification.Action.Builder(actionIcon, action.title, actionPending).build())
        }

        if (ended != null) summary(context, row.channel, id, smallIcon, text(row.title), ended, now)
        manager(context).notify(id, ID, builder.build())
        states(context).edit().putString(id, state.toString()).apply()
        pending[id] = Pending(mark, extras)
        if (first) summary(context, row.channel, id, smallIcon, text(row.title), null, now)
    }

    private fun applyProgress(
        context: Context,
        builder: Notification.Builder,
        row: Row,
        progress: Double?,
        indeterminate: Boolean,
        segments: List<SegmentSpec>,
        points: List<PointSpec>,
        assetRoot: AssetRoot.ResolvedRoot,
    ) {
        if (Build.VERSION.SDK_INT >= 36) {
            val style = Notification.ProgressStyle().setStyledByProgress(row.styledByProgress)
            if (indeterminate) {
                style.setProgressIndeterminate(true)
            } else {
                val max = if (segments.isNotEmpty()) {
                    segments.sumOf { it.length.toLong() }.coerceIn(1L, Int.MAX_VALUE.toLong()).toInt()
                } else {
                    100
                }
                if (segments.isNotEmpty()) {
                    style.setProgressSegments(segments.map { seg ->
                        Notification.ProgressStyle.Segment(seg.length).apply {
                            seg.color?.let { setColor(it) }
                        }
                    })
                }
                if (points.isNotEmpty()) {
                    style.setProgressPoints(points.map { pt ->
                        val pos = (pt.position.coerceIn(0.0, 1.0) * max).roundToInt().coerceIn(0, max)
                        Notification.ProgressStyle.Point(pos).apply {
                            pt.color?.let { setColor(it) }
                        }
                    })
                }
                val fraction = (progress ?: 0.0).coerceIn(0.0, 1.0)
                style.setProgress((fraction * max).roundToInt().coerceIn(0, max))
            }
            row.trackerIcon?.let { iconFromSpec(context, it, maxPx = 96, assetRoot = assetRoot)?.let(style::setProgressTrackerIcon) }
            row.startIcon?.let { iconFromSpec(context, it, maxPx = 96, assetRoot = assetRoot)?.let(style::setProgressStartIcon) }
            row.endIcon?.let { iconFromSpec(context, it, maxPx = 96, assetRoot = assetRoot)?.let(style::setProgressEndIcon) }
            builder.setStyle(style)
        } else {
            if (indeterminate) {
                builder.setProgress(0, 0, true)
            } else {
                val percent = ((progress ?: 0.0).coerceIn(0.0, 1.0) * 100).roundToInt()
                builder.setProgress(100, percent, false)
            }
        }
    }

    /** Android 17 `Notification.MetricStyle` when available on API 37+, falling back to formatted text on API 31–36. */
    private fun applyMetrics(builder: Notification.Builder, body: String?, metrics: List<MetricSpec>) {
        if (Build.VERSION.SDK_INT >= 37) {
            val style = Notification.MetricStyle()
            for (m in metrics.take(3)) {
                style.addMetric(Notification.Metric(Notification.Metric.FixedText(m.value), m.label))
            }
            builder.setStyle(style)
            return
        }
        val formatted = metrics.joinToString(" · ") { "${it.label}: ${it.value}" }
        val combined = if (body.isNullOrEmpty()) formatted else "$body\n$formatted"
        if (body.isNullOrEmpty()) builder.setContentText(formatted)
        builder.setStyle(Notification.BigTextStyle().bigText(combined))
    }

    private fun parseSegments(array: JSONArray?): List<SegmentSpec> {
        if (array == null) return emptyList()
        return buildList {
            for (i in 0 until array.length()) {
                if (size >= MAX_SEGMENTS) break
                val obj = array.optJSONObject(i) ?: continue
                val len = obj.optDouble("length", 0.0)
                if (!len.isFinite() || len <= 0.0) continue
                val color = obj.optNonEmptyString("color")?.let(::parseColor)
                add(SegmentSpec(len.coerceAtMost(MAX_SEGMENT_LENGTH).roundToInt().coerceAtLeast(1), color))
            }
        }
    }

    private fun parsePoints(array: JSONArray?): List<PointSpec> {
        if (array == null) return emptyList()
        return buildList {
            for (i in 0 until array.length()) {
                val obj = array.optJSONObject(i) ?: continue
                val pos = obj.optDouble("position", Double.NaN)
                if (!pos.isFinite() || pos < 0.0) continue
                val color = obj.optNonEmptyString("color")?.let(::parseColor)
                add(PointSpec(pos, color))
            }
        }
    }

    private fun parseMetrics(array: JSONArray?): List<MetricSpec> {
        if (array == null) return emptyList()
        return buildList {
            for (i in 0 until array.length()) {
                val obj = array.optJSONObject(i) ?: continue
                val label = obj.optNonEmptyString("label") ?: continue
                val value = obj.optNonEmptyString("value") ?: continue
                add(MetricSpec(label, value))
            }
        }
    }

    private fun parseColor(raw: String): Int? = runCatching { Color.parseColor(raw) }.getOrNull()

    private fun visibilityOf(name: String): Int = when (name) {
        "public" -> Notification.VISIBILITY_PUBLIC
        "secret" -> Notification.VISIBILITY_SECRET
        else -> Notification.VISIBILITY_PRIVATE
    }

    private fun categoryOf(name: String?): String? = when (name) {
        "progress" -> Notification.CATEGORY_PROGRESS
        "navigation" -> Notification.CATEGORY_NAVIGATION
        "status" -> Notification.CATEGORY_STATUS
        "transport" -> Notification.CATEGORY_TRANSPORT
        "workout" -> if (Build.VERSION.SDK_INT >= 31) Notification.CATEGORY_WORKOUT else Notification.CATEGORY_STATUS
        "stopwatch" -> if (Build.VERSION.SDK_INT >= 31) Notification.CATEGORY_STOPWATCH else Notification.CATEGORY_STATUS
        "location_sharing" -> if (Build.VERSION.SDK_INT >= 31) Notification.CATEGORY_LOCATION_SHARING else Notification.CATEGORY_STATUS
        "call" -> Notification.CATEGORY_CALL
        "event" -> Notification.CATEGORY_EVENT
        "reminder" -> Notification.CATEGORY_REMINDER
        "service" -> Notification.CATEGORY_SERVICE
        else -> null
    }

    private fun tapIntent(
        context: Context,
        id: String,
        url: String?,
        suffix: String = "tap",
        requireUrl: Boolean = false,
    ): PendingIntent? {
        val intent = if (!url.isNullOrEmpty() && isSafeAppPath(url)) {
            Activations.intent(context, "activities", "navigate", JSONArray(), url)
        } else if (requireUrl) {
            return null
        } else {
            context.packageManager.getLaunchIntentForPackage(context.packageName) ?: return null
        }
        intent.setIdentifier("activity:$id/$suffix")
        return PendingIntent.getActivity(context, 0, intent, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
    }

    private fun dismissBroadcast(context: Context, id: String, action: String, suffix: String, instance: String?): PendingIntent {
        val intent = Intent(context, DismissReceiver::class.java)
            .setAction(action)
            .putExtra(EXTRA_ID, id)
            .apply { if (!instance.isNullOrEmpty()) putExtra(INSTANCE, instance) }
            .setIdentifier("activity:$id/$suffix/${instance.orEmpty()}")
        return PendingIntent.getBroadcast(context, 0, intent, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
    }

    private fun icon(context: Context, symbolSpec: String? = null): Int =
        symbolSpec?.let { symbolDrawable(context, it) }
            ?: context.resources.getIdentifier("exact_notification", "drawable", context.packageName).takeIf { it != 0 }
            ?: context.applicationInfo.icon

    private fun iconFromSpec(context: Context, spec: String, maxPx: Int, assetRoot: AssetRoot.ResolvedRoot): Icon? {
        if (spec.startsWith("symbol:")) {
            val resId = symbolDrawable(context, spec) ?: return null
            return Icon.createWithResource(context, resId)
        }
        val clean = spec.removePrefix("/")
        val rootPath = AssetRoot.rootDir(context, assetRoot)?.path
        val cacheKey = if (clean.startsWith("assets/") && rootPath != null) "$rootPath|$clean|$maxPx" else null
        if (cacheKey != null) iconCache[cacheKey]?.let { return it }
        val bmp = decodeAssetOrAppImage(context, spec, maxPx, assetRoot) ?: return null
        val icon = Icon.createWithBitmap(bmp)
        if (cacheKey != null) iconCache[cacheKey] = icon
        return icon
    }

    private fun decodeAssetOrAppImage(context: Context, spec: String, maxPx: Int, assetRoot: AssetRoot.ResolvedRoot): Bitmap? {
        if (spec.isEmpty() || '\u0000' in spec || '\\' in spec) return null
        val clean = spec.removePrefix("/")
        return runCatching {
            when {
                clean.startsWith("assets/") -> {
                    if (clean.split('/').any { it.isEmpty() || it == ".." || it == "." }) return null
                    // Resolve strictly inside the active generation (never fall back to APK assets under OTA).
                    val file = AssetRoot.materializeFrom(context, assetRoot, clean) ?: return null
                    if (!file.isFile || Files.isSymbolicLink(file.toPath())) return null
                    decodeScaled(ImageDecoder.createSource(file), maxPx)
                }
                spec.startsWith("app:/") -> {
                    // Use the app's confined Rust reader (O_NOFOLLOW, active appId, and agent scratch isolation).
                    val pfd = try { Native.openApp(spec) } catch (_: LinkageError) { null } ?: return null
                    val bytes = readBoundedBytes(pfd, MAX_ICON_BYTES) ?: return null
                    decodeScaled(ImageDecoder.createSource(ByteBuffer.wrap(bytes)), maxPx)
                }
                else -> null
            }
        }.getOrNull()
    }

    private fun readBoundedBytes(pfd: ParcelFileDescriptor, maxBytes: Int): ByteArray? =
        ParcelFileDescriptor.AutoCloseInputStream(pfd).use { input ->
            val out = ByteArrayOutputStream()
            val buf = ByteArray(8192)
            var total = 0
            while (true) {
                val read = input.read(buf)
                if (read <= 0) break
                total += read
                if (total > maxBytes) return null
                out.write(buf, 0, read)
            }
            out.toByteArray()
        }

    private fun decodeScaled(source: ImageDecoder.Source, maxPx: Int): Bitmap =
        ImageDecoder.decodeBitmap(source) { decoder, info, _ ->
            decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
            val w = info.size.width
            val h = info.size.height
            if (w > maxPx || h > maxPx) {
                val scale = minOf(maxPx.toFloat() / w, maxPx.toFloat() / h)
                decoder.setTargetSize((w * scale).roundToInt().coerceAtLeast(1), (h * scale).roundToInt().coerceAtLeast(1))
            }
        }

    /** Resolve `symbol:<name>` against the APK's generated `xml/exact_shortcut_symbols` lookup table. */
    private fun symbolDrawable(context: Context, spec: String): Int? {
        val raw = spec.removePrefix("symbol:").takeIf { it.isNotEmpty() } ?: return null
        val map = symbolCache ?: loadSymbols(context).also { symbolCache = it }
        val normalized = if (raw.startsWith("sf/")) raw else raw.replace('.', '-').replace('_', '-')
        return map[raw] ?: map[normalized] ?: map[normalized.removeSuffix("-fill")]
    }

    private fun loadSymbols(context: Context): Map<String, Int> {
        val xmlId = context.resources.getIdentifier("exact_shortcut_symbols", "xml", context.packageName)
        if (xmlId == 0) return emptyMap()
        val out = HashMap<String, Int>()
        runCatching {
            val parser = context.resources.getXml(xmlId)
            try {
                var event = parser.eventType
                while (event != XmlPullParser.END_DOCUMENT) {
                    if (event == XmlPullParser.START_TAG && parser.name == "symbol") {
                        val name = parser.getAttributeValue(null, "name")
                        val drawable = parser.getAttributeResourceValue(null, "drawable", 0)
                        if (!name.isNullOrEmpty() && drawable != 0) out[name] = drawable
                    }
                    event = parser.next()
                }
            } finally {
                parser.close()
            }
        }
        return out
    }

    /**
     * Post [id]'s group summary: ongoing while the activity is live, and once it has [ended] timing out no later than
     * the activity, since Android cancels a summary's children with it. An update leaves it, since Android sheds an
     * app's updates beyond five a second. It is the group's, not the send's: a refusal of it leaves the activity to
     * the system's bundle, and the send stands.
     */
    private fun summary(context: Context, channel: String, id: String, smallIcon: Int, title: CharSequence?, ended: Long?, now: Long) {
        val summary = Notification.Builder(context, channel)
            .setSmallIcon(smallIcon)
            .setContentTitle(title)
            .setContentIntent(tapIntent(context, id, null, "summary"))
            .setGroup(id)
            .setGroupSummary(true)
            .setGroupAlertBehavior(Notification.GROUP_ALERT_CHILDREN)
            .setOngoing(ended == null)
        if (ended != null) summary.setTimeoutAfter(ended - now)
        try {
            manager(context).notify(id, SUMMARY, summary.build())
        } catch (e: RuntimeException) {
            Log.w(TAG, "activity $id's group summary: $e")
        }
    }

    /** List what the shade shows, by [Exact.activities], and wait for the next deadline: an activity reads `promoted`
     * when its posted notification carries `FLAG_PROMOTED_ONGOING`, the system's word, not the request's. */
    private fun report(context: Context) {
        val now = System.currentTimeMillis()
        val states = states(context)
        val list = JSONArray()
        var next = Long.MAX_VALUE
        val active = manager(context).activeNotifications
        val shown = active.filter { posted ->
            val tag = posted.tag
            posted.id == ID && tag != null && (pending[tag] == null || pending[tag]?.extras != null)
        }
        shown.sortedBy { it.notification.extras.getLong(STARTED) }.forEach { posted ->
            val extras = posted.notification.extras
            val kind = extras.getString(KIND) ?: return@forEach
            val stale = extras.getLong(STALE, 0)
            val ended = extras.getLong(ENDED, 0)
            for (at in listOf(stale, ended)) if (at > now) next = minOf(next, at)
            val state = when {
                ended != 0L -> "ended"
                stale != 0L && stale <= now -> "stale"
                else -> "active"
            }
            val promoted = Build.VERSION.SDK_INT >= 36 && posted.notification.flags and Notification.FLAG_PROMOTED_ONGOING != 0
            // An end's summary update the system shed, which a completed progress is not, would outlive the activity.
            val head = active.firstOrNull { it.id == SUMMARY && it.tag == posted.tag }?.notification
            if (ended > now && head != null && head.flags and Notification.FLAG_ONGOING_EVENT != 0)
                summary(context, posted.notification.channelId, posted.tag, icon(context, rows(context)[kind]?.icon), extras.getCharSequence(Notification.EXTRA_TITLE), ended, now)
            list.put(JSONObject().put("id", posted.tag).put("kind", kind).put("state", states.getString(posted.tag, null) ?: "null")
                .put("activityState", state).put("token", JSONObject.NULL).put("promoted", promoted))
        }
        // The state and summary of an activity the shade no longer shows, nor a send of this process is about to.
        val kept = shown.mapTo(HashSet()) { it.tag } + pending.keys
        states.all.keys.filter { it !in kept }.takeIf { it.isNotEmpty() }?.let { gone -> states.edit().apply { gone.forEach { remove(it) } }.apply() }
        active.filter { it.id == SUMMARY && it.tag != null && it.notification.group == it.tag && it.tag !in kept }
            .forEach { manager(context).cancel(it.tag, SUMMARY) }
        main.removeCallbacks(deadline)
        if (next != Long.MAX_VALUE) main.postDelayed(deadline, next - now + 1)
        val canPostPromoted = Build.VERSION.SDK_INT >= 36 && runCatching { manager(context).canPostPromotedNotifications() }.getOrDefault(false)
        Exact.activities(
            JSONObject()
                .put("activities", list)
                .put("frequentPushesEnabled", false)
                .put("canPostPromotedNotifications", canPostPromoted)
                .toString(),
        )
    }
}
