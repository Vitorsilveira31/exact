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
import android.util.Log
import org.json.JSONArray
import org.json.JSONObject
import org.xmlpull.v1.XmlPullParser
import java.io.File
import java.nio.file.Files
import java.util.UUID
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
 */
object Activities {
    private const val TAG = "ExactActivities"
    /** Every activity's notification id; its tag tells them apart. */
    private const val ID = 0x61637476
    /** Every activity's group summary's id, tagged as its activity is. */
    private const val SUMMARY = ID + 1
    private const val KIND = "dev.exact.activity.kind"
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

    private const val ACTION_DISMISSED = "dev.exact.activity.DISMISSED"
    private const val ACTION_DISMISS = "dev.exact.activity.DISMISS"
    private const val EXTRA_ID = "dev.exact.activity.id"

    var application: Context? = null
    private val main by lazy { Handler(Looper.getMainLooper()) }

    /** A send's post, or its cancel when [extras] is null, that the shade may not show yet. */
    private class Pending(val mark: Long, val extras: Bundle?)
    private val pending = HashMap<String, Pending>()

    /** Lists again when the next stale date or kept end passes. */
    private val deadline = Runnable { application?.let { report(it) } }

    /** Cached `symbol -> drawable resId` map loaded once from `res/xml/exact_shortcut_symbols.xml`. */
    private var symbolCache: Map<String, Int>? = null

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

    internal var rows: Map<String, Row>? = null

    private fun rows(context: Context): Map<String, Row> = rows ?: run {
        val id = context.resources.getIdentifier("exact_activities", "raw", context.packageName)
        val text = if (id == 0) "[]" else context.resources.openRawResource(id).bufferedReader().use { it.readText() }
        val list = JSONArray(text)
        (0 until list.length()).associate { i ->
            val row = list.getJSONObject(i)
            val android = row.getJSONObject("android")
            val field = { key: String -> android.optString(key).takeIf { it.isNotEmpty() } }
            val kind = row.getString("kind")
            val actionsArray = android.optJSONArray("actions")
            val actions = if (actionsArray == null) emptyList() else List(minOf(3, actionsArray.length())) { j ->
                val a = actionsArray.getJSONObject(j)
                Action(
                    title = a.getString("title"),
                    url = a.optString("url").takeIf { it.isNotEmpty() },
                    urlField = a.optString("urlField").takeIf { it.isNotEmpty() },
                    dismiss = a.optBoolean("dismiss", false),
                    icon = a.optString("icon").takeIf { it.isNotEmpty() },
                )
            }
            kind to Row(
                kind = kind,
                channel = android.optString("channel", Channels.DEFAULT),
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
                chronometer = android.optString("chronometer", "auto").ifEmpty { "auto" },
                visibility = android.optString("visibility", "private").ifEmpty { "private" },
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
     * or `end`). Only activities declared with `"push": true` are admitted. Returns true when consumed.
     */
    fun handlePush(context: Context, data: Map<String, String>): Boolean {
        val command = data["exact_activity"]?.takeIf { it.isNotEmpty() } ?: return false
        val app = context.applicationContext
        val state = runCatching { JSONObject(data["state"] ?: return true) }.getOrNull() ?: return true
        runCatching {
            when (command) {
                "start" -> {
                    val kind = data["kind"] ?: return true
                    val row = rows(app)[kind] ?: return true
                    if (!row.push) return true
                    val explicitId = data["id"]?.takeIf { it.isNotEmpty() }
                    start(app, kind, state, explicitId)
                }
                "update" -> {
                    val id = data["id"] ?: return true
                    val (row, _) = existing(app, id)
                    if (!row.push) return true
                    val alert = data["alert"]?.takeIf { it.isNotEmpty() }
                    val stale = data["stale"]?.toLongOrNull()
                    update(app, id, state, alert, stale)
                }
                "end" -> {
                    val id = data["id"] ?: return true
                    val (row, _) = existing(app, id)
                    if (!row.push) return true
                    val rawPolicy = data["policy"] ?: "default"
                    val policy: Any = rawPolicy.toLongOrNull() ?: rawPolicy
                    end(app, id, state, policy)
                }
            }
            if (application != null && Exact.live) {
                main.post { report(app) }
            }
        }
        return true
    }

    /** Receives swipe-away (`deleteIntent`) and explicit dismiss action buttons to clean up immediately. */
    class DismissReceiver : BroadcastReceiver() {
        override fun onReceive(context: Context, intent: Intent) {
            val id = intent.getStringExtra(EXTRA_ID) ?: return
            val app = context.applicationContext
            when (intent.action) {
                ACTION_DISMISS -> {
                    pending.remove(id)
                    cancel(app, id)
                    forget(app, id)
                    if (application != null && Exact.live) main.post { report(app) }
                }
                ACTION_DISMISSED -> {
                    pending.remove(id)
                    manager(app).cancel(id, SUMMARY)
                    forget(app, id)
                    if (application != null && Exact.live) main.post { report(app) }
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

    /** In front again, or the shade closed over the app: the person may have dismissed an activity or changed what
     * Settings allows. */
    fun resumed() {
        val context = application ?: return
        if (rows(context).isNotEmpty()) report(context)
    }

    private fun JSONArray.optNullable(i: Int): Any? = if (i >= length() || isNull(i)) null else get(i)

    private fun JSONObject.optNullable(key: String): Any? = if (!has(key) || isNull(key)) null else get(key)

    private fun manager(context: Context) = context.getSystemService(NotificationManager::class.java)!!

    private fun states(context: Context) = context.getSharedPreferences(STATES, Context.MODE_PRIVATE)

    private fun forget(context: Context, id: String) = states(context).edit().remove(id).apply()

    private fun active(context: Context, id: String) = manager(context).activeNotifications.firstOrNull { it.id == ID && it.tag == id }

    /** The summary first: Android cancels a summary's children with it, so the shade never shows it alone. */
    private fun cancel(context: Context, id: String) = manager(context).run {
        cancel(id, SUMMARY)
        cancel(id, ID)
    }

    private fun start(context: Context, kind: String, state: JSONObject, explicitId: String? = null): String {
        val row = rows(context)[kind] ?: throw Refused("activity $kind has no android mapping in app.json's live_activities")
        check(row, state)
        val manager = manager(context)
        if (!manager.areNotificationsEnabled()) throw Refused("notifications are off for this app: ask with requestNotificationPermission() first, or the person turns them on in Settings")
        if (manager.getNotificationChannel(row.channel) == null) Channels.ensure(context)
        if (manager.getNotificationChannel(row.channel)?.importance == NotificationManager.IMPORTANCE_NONE) throw Refused("the person turned off channel ${row.channel} in Settings")
        val id = explicitId ?: UUID.randomUUID().toString()
        val now = System.currentTimeMillis()
        post(context, row, id, now, now, state, alert = null, ended = null, stale = null, first = true)
        return id
    }

    private fun update(context: Context, id: String, state: JSONObject, alert: String?, stale: Long?): String {
        val (row, extras) = existing(context, id)
        check(row, state)
        if (extras.getLong(ENDED, 0) != 0L) throw Refused("activity $id has ended")
        post(context, row, id, System.currentTimeMillis(), extras.getLong(STARTED), state, alert = alert, ended = null, stale = stale, first = false)
        return id
    }

    private fun end(context: Context, id: String, state: JSONObject, policy: Any?): String {
        val (row, extras) = existing(context, id)
        check(row, state)
        val now = System.currentTimeMillis()
        val until = when {
            policy == "immediate" -> now
            policy == "default" -> now + KEPT_MS
            policy is Number -> policy.toLong()
            else -> throw Refused("dismissal policy is immediate, default, or Unix milliseconds")
        }
        if (until > now) post(context, row, id, now, extras.getLong(STARTED), state, alert = null, ended = until, stale = null, first = false)
        else {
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
    private fun post(context: Context, row: Row, id: String, now: Long, started: Long, state: JSONObject, alert: String?, ended: Long?, stale: Long?, first: Boolean) {
        val text = { field: String? -> field?.let { state.optNullable(it) as? String } }
        val number = { field: String? -> field?.let { state.optNullable(it) as? Number }?.toDouble()?.takeIf { it.isFinite() } }
        val bool = { field: String? -> field?.let { state.optNullable(it) as? Boolean } }
        val mark = System.nanoTime()
        val extras = Bundle().apply {
            putString(KIND, row.kind)
            putLong(STARTED, started)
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
            .setDeleteIntent(dismissBroadcast(context, id, ACTION_DISMISSED, "delete"))
            .setOngoing(ended == null)
            .setOnlyAlertOnce(alert == null)
            .setVisibility(visibilityOf(row.visibility))
            .setGroup(id)
            .addExtras(extras)
        if (ended == null && Build.VERSION.SDK_INT >= 36) {
            // Android 16.1+ formalizes promotion via setRequestPromotedOngoing; 16.0 uses EXTRA_REQUEST_PROMOTED_ONGOING.
            requestPromotedMethod?.let { runCatching { it.invoke(builder, true) } }
        }
        text(row.subText)?.let { builder.setSubText(it) }
        text(row.largeIcon)?.let { decodeLargeIcon(context, it)?.let { bmp -> builder.setLargeIcon(bmp) } }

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
        number(row.time)?.toLong()?.let { at ->
            when (row.chronometer) {
                "none" -> builder.setShowWhen(false)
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

        if (hasProgress) {
            applyProgress(context, builder, row, progress, isIndeterminate, segments, points)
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
                dismissBroadcast(context, id, ACTION_DISMISS, "action/$index")
            } else {
                val targetUrl = action.url ?: text(action.urlField) ?: continue
                if (targetUrl.isEmpty()) continue
                tapIntent(context, id, targetUrl, "action/$index") ?: continue
            }
            val actionIcon = action.icon?.let { iconFromSpec(context, it, maxPx = 48) }
            builder.addAction(Notification.Action.Builder(actionIcon, action.title, actionPending).build())
        }

        states(context).edit().putString(id, state.toString()).apply()
        pending[id] = Pending(mark, extras)
        if (ended != null) summary(context, row.channel, id, smallIcon, text(row.title), ended, now)
        manager(context).notify(id, ID, builder.build())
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
    ) {
        if (Build.VERSION.SDK_INT >= 36) {
            val style = Notification.ProgressStyle().setStyledByProgress(row.styledByProgress)
            if (indeterminate) {
                style.setProgressIndeterminate(true)
            } else {
                val max = if (segments.isNotEmpty()) segments.sumOf { it.length }.coerceAtLeast(1) else 100
                if (segments.isNotEmpty()) {
                    style.setProgressSegments(segments.map { seg ->
                        Notification.ProgressStyle.Segment(seg.length).apply {
                            seg.color?.let { setColor(it) }
                        }
                    })
                }
                if (points.isNotEmpty()) {
                    style.setProgressPoints(points.map { pt ->
                        val rawPos = if (segments.isEmpty() && pt.position in 0.0..1.0) pt.position * max else pt.position
                        Notification.ProgressStyle.Point(rawPos.roundToInt().coerceIn(0, max)).apply {
                            pt.color?.let { setColor(it) }
                        }
                    })
                }
                val fraction = (progress ?: 0.0).coerceIn(0.0, 1.0)
                style.setProgress((fraction * max).roundToInt().coerceIn(0, max))
            }
            row.trackerIcon?.let { iconFromSpec(context, it, maxPx = 96)?.let(style::setProgressTrackerIcon) }
            row.startIcon?.let { iconFromSpec(context, it, maxPx = 96)?.let(style::setProgressStartIcon) }
            row.endIcon?.let { iconFromSpec(context, it, maxPx = 96)?.let(style::setProgressEndIcon) }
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
            val applied = runCatching {
                val styleClass = Class.forName("android.app.Notification\$MetricStyle")
                val metricClass = Class.forName("android.app.Notification\$MetricStyle\$Metric")
                val style = styleClass.getDeclaredConstructor().newInstance() as Notification.Style
                val addMetric = styleClass.getMethod("addMetric", metricClass)
                val metricCtor = metricClass.getConstructor(CharSequence::class.java, CharSequence::class.java)
                for (m in metrics) {
                    addMetric.invoke(style, metricCtor.newInstance(m.label, m.value))
                }
                builder.setStyle(style)
                true
            }.getOrDefault(false)
            if (applied) return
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
                val obj = array.optJSONObject(i) ?: continue
                val len = obj.optDouble("length", 0.0)
                if (!len.isFinite() || len <= 0.0) continue
                val color = obj.optString("color").takeIf { it.isNotEmpty() }?.let { parseColor(it) }
                add(SegmentSpec(len.roundToInt().coerceAtLeast(1), color))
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
                val color = obj.optString("color").takeIf { it.isNotEmpty() }?.let { parseColor(it) }
                add(PointSpec(pos, color))
            }
        }
    }

    private fun parseMetrics(array: JSONArray?): List<MetricSpec> {
        if (array == null) return emptyList()
        return buildList {
            for (i in 0 until array.length()) {
                val obj = array.optJSONObject(i) ?: continue
                val label = obj.optString("label")
                val value = obj.optString("value")
                if (label.isEmpty() || value.isEmpty()) continue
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
        "workout" -> if (Build.VERSION.SDK_INT >= 33) Notification.CATEGORY_WORKOUT else Notification.CATEGORY_STATUS
        "stopwatch" -> if (Build.VERSION.SDK_INT >= 33) Notification.CATEGORY_STOPWATCH else Notification.CATEGORY_STATUS
        "location_sharing" -> if (Build.VERSION.SDK_INT >= 33) Notification.CATEGORY_LOCATION_SHARING else Notification.CATEGORY_STATUS
        "call" -> Notification.CATEGORY_CALL
        "event" -> Notification.CATEGORY_EVENT
        "reminder" -> Notification.CATEGORY_REMINDER
        "service" -> Notification.CATEGORY_SERVICE
        else -> null
    }

    private fun tapIntent(context: Context, id: String, url: String?, suffix: String = "tap"): PendingIntent? {
        val intent = if (!url.isNullOrEmpty()) {
            Activations.intent(context, "activities", "navigate", JSONArray(), url)
        } else {
            context.packageManager.getLaunchIntentForPackage(context.packageName) ?: return null
        }
        intent.setIdentifier("activity:$id/$suffix")
        return PendingIntent.getActivity(context, 0, intent, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
    }

    private fun dismissBroadcast(context: Context, id: String, action: String, suffix: String): PendingIntent {
        val intent = Intent(context, DismissReceiver::class.java)
            .setAction(action)
            .putExtra(EXTRA_ID, id)
            .setIdentifier("activity:$id/$suffix")
        return PendingIntent.getBroadcast(context, 0, intent, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
    }

    private fun icon(context: Context, symbolSpec: String? = null): Int =
        symbolSpec?.let { symbolDrawable(context, it) }
            ?: context.resources.getIdentifier("exact_notification", "drawable", context.packageName).takeIf { it != 0 }
            ?: context.applicationInfo.icon

    private fun iconFromSpec(context: Context, spec: String, maxPx: Int): Icon? {
        if (spec.startsWith("symbol:")) {
            val resId = symbolDrawable(context, spec) ?: return null
            return Icon.createWithResource(context, resId)
        }
        val bmp = decodeAssetOrAppImage(context, spec, maxPx) ?: return null
        return Icon.createWithBitmap(bmp)
    }

    private fun decodeLargeIcon(context: Context, spec: String): Bitmap? =
        decodeAssetOrAppImage(context, spec, maxPx = 192)

    private fun decodeAssetOrAppImage(context: Context, spec: String, maxPx: Int): Bitmap? {
        val clean = spec.removePrefix("/")
        if (clean.isEmpty() || clean.contains('\\') || clean.split('/').any { it == ".." || it == "." }) return null
        return runCatching {
            val source = when {
                spec.startsWith("assets/") -> {
                    val file = AssetRoot.materialize(context, clean)
                    if (file != null && file.isFile && !Files.isSymbolicLink(file.toPath())) {
                        ImageDecoder.createSource(file)
                    } else {
                        val candidate = listOf("app/$clean", clean).firstOrNull { path ->
                            runCatching { context.assets.open(path).close(); true }.getOrDefault(false)
                        } ?: return null
                        ImageDecoder.createSource(context.assets, candidate)
                    }
                }
                spec.startsWith("app:/") -> {
                    val rest = spec.removePrefix("app:/")
                    val slash = rest.indexOf('/')
                    if (slash <= 0) return null
                    val space = rest.substring(0, slash)
                    val rel = rest.substring(slash + 1)
                    if (rel.isEmpty() || rel.split('/').any { it == ".." || it == "." }) return null
                    val base = when (space) {
                        "data" -> File(context.filesDir, "data/exact")
                        "cache" -> File(context.cacheDir, "exact")
                        "tmp" -> File(context.cacheDir, "exact")
                        else -> return null
                    }
                    // Resolve inside the app's own data/cache/temporary tree without following symlinks.
                    val sub = if (space == "tmp") "temporary" else space
                    val candidates = base.listFiles()?.map { File(File(it, sub), rel) }.orEmpty()
                    val target = candidates.firstOrNull { f ->
                        f.isFile && !Files.isSymbolicLink(f.toPath()) &&
                            f.canonicalPath.startsWith(base.canonicalPath + File.separator)
                    } ?: return null
                    ImageDecoder.createSource(target)
                }
                else -> return null
            }
            ImageDecoder.decodeBitmap(source) { decoder, info, _ ->
                decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
                val w = info.size.width
                val h = info.size.height
                if (w > maxPx || h > maxPx) {
                    val scale = minOf(maxPx.toFloat() / w, maxPx.toFloat() / h)
                    decoder.setTargetSize((w * scale).roundToInt().coerceAtLeast(1), (h * scale).roundToInt().coerceAtLeast(1))
                }
            }
        }.getOrNull()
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
            var event = parser.eventType
            while (event != XmlPullParser.END_DOCUMENT) {
                if (event == XmlPullParser.START_TAG && parser.name == "symbol") {
                    val name = parser.getAttributeValue(null, "name")
                    val drawable = parser.getAttributeResourceValue(null, "drawable", 0)
                    if (!name.isNullOrEmpty() && drawable != 0) out[name] = drawable
                }
                event = parser.next()
            }
            parser.close()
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
        val shown = active.filter { it.id == ID && it.tag != null }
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
                summary(context, posted.notification.channelId, posted.tag, icon(context), extras.getCharSequence(Notification.EXTRA_TITLE), ended, now)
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
