package dev.exact.widgets

import android.annotation.TargetApi
import android.app.AlarmManager
import android.app.PendingIntent
import android.appwidget.AppWidgetManager
import android.appwidget.AppWidgetProviderInfo
import android.content.BroadcastReceiver
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.Handler
import android.os.HandlerThread
import android.os.Looper
import android.os.Parcel
import android.os.SystemClock
import android.util.Log
import android.util.SizeF
import android.widget.RemoteViews
import org.json.JSONArray
import org.json.JSONObject
import java.io.File
import java.security.MessageDigest
import java.util.concurrent.atomic.AtomicBoolean

/**
 * The `:widgets` process's one worker (LLP 1126.003 D5): every refresh and render runs on its thread, in order, so a
 * request that arrives while a kind refreshes is served by another refresh after it, never by the earlier read. A
 * broadcast's work is bounded by [DEADLINE] from its receipt: a timer on the main thread finishes the broadcast then if
 * the worker has not.
 */
@TargetApi(31)
internal object Widgets {
    private const val TAG = "exact-widgets"

    /** A broadcast's whole budget, inside Android's 10 seconds. */
    private const val DEADLINE = 8_000L

    /** A refresh's budget from a warm process (WidgetKit's), and the first after a cold start, which loads the library. */
    private const val WARM = 900L
    private const val COLD = 3_000L

    /** The lead under which a render's alarm is set at its instant rather than halfway ([approach]). */
    private const val LAST_LEAD = 60_000.0

    /** The content margin a side, in dp, which the entry is laid out inside (D3). */
    const val INSET = 16f

    private val thread = HandlerThread("exact-widgets").apply { start() }
    private val worker = Handler(thread.looper)
    private val main = Handler(Looper.getMainLooper())
    private var warm = false

    /** Refresh [kind] (when [refresh]) and render [ids] of it (every placement when null), then finish [pending]. */
    fun request(
        context: Context,
        kind: String,
        refresh: Boolean,
        ids: IntArray?,
        pending: BroadcastReceiver.PendingResult?,
        publishPreview: Boolean = false,
    ) {
        enqueue(context, kind, pending) { app ->
            if (publishPreview) updatePreview(app, kind)
            run(app, kind, refresh, ids)
        }
    }

    /** Publish an Android 15+ generated picker preview for [kind] (no-op below API 35 or when unchanged). */
    fun publishPreview(context: Context, kind: String, pending: BroadcastReceiver.PendingResult?) {
        if (Build.VERSION.SDK_INT < 35) {
            pending?.finish()
            return
        }
        enqueue(context, kind, pending) { app -> updatePreview(app, kind) }
    }

    private fun enqueue(
        context: Context,
        kind: String,
        pending: BroadcastReceiver.PendingResult?,
        work: (Context) -> Unit,
    ) {
        val app = context.applicationContext
        val done = AtomicBoolean(false)
        val finish = Runnable { if (done.compareAndSet(false, true)) pending?.finish() }
        main.postDelayed(finish, DEADLINE)
        val received = SystemClock.elapsedRealtime()
        worker.post {
            try {
                if (SystemClock.elapsedRealtime() - received < DEADLINE) work(app)
            } catch (e: Throwable) {
                Log.e(TAG, "widget $kind", e)
            } finally {
                main.removeCallbacks(finish)
                finish.run()
            }
        }
    }

    private fun run(context: Context, kind: String, refresh: Boolean, ids: IntArray?) {
        val provider = providerOf(context, kind) ?: return
        val manager = AppWidgetManager.getInstance(context)
        val allPlaced = manager.getAppWidgetIds(ComponentName(context, provider))
        if (allPlaced.isEmpty()) {
            cancelAlarm(context, kind)
            return
        }
        val placed = ids?.filter { it in allPlaced }?.toIntArray() ?: allPlaced
        if (placed.isEmpty()) return

        val store = Store(context, kind)
        val row = Row.of(context, kind)
        val genDir = Store.deliveredGeneration(context)
        val genKey = Store.generationKey(genDir)
        val now = System.currentTimeMillis().toDouble()

        // Group placements by canonical configuration JSON so identical configs share one refresh.
        val groups = LinkedHashMap<String?, MutableList<Int>>()
        for (id in placed) {
            val saved = Store.configuration(context, id)?.let { runCatching { JSONObject(it) }.getOrNull() }
            val canonical = row?.canonicalize(saved)
            groups.getOrPut(canonical) { ArrayList() }.add(id)
        }

        var earliestDue = Double.POSITIVE_INFINITY
        var earliestInstant = Double.POSITIVE_INFINITY

        try {
            for ((canonical, groupIds) in groups) {
                val configKey = Store.configKey(canonical)
                val outcome = resolveTimeline(context, store, kind, canonical, configKey, genDir, genKey, refresh, now)
                earliestDue = minOf(earliestDue, outcome.due)
                outcome.timeline?.next(now)?.let { earliestDue = minOf(earliestDue, it) }

                val showUnavailable = outcome.timeline == null &&
                    (row?.requiresSecrets == true || outcome.storeGeneration == null || (outcome.storeGeneration > 0L && outcome.refreshFailed))
                for (id in groupIds) {
                    try {
                        if (showUnavailable) {
                            manager.updateAppWidget(id, Inflater.unavailable(context, links(context, kind, provider, id).open()))
                        } else {
                            render(context, manager, kind, provider, row, id, canonical, genDir, outcome.timeline, now)
                                ?.let { earliestInstant = minOf(earliestInstant, it) }
                        }
                    } catch (e: Exception) {
                        Log.w(TAG, "widget $kind #$id: $e")
                    }
                }
            }
        } finally {
            val wake = minOf(earliestDue, approach(earliestInstant, now))
            alarm(context, kind, wake)
        }
    }

    private class TimelineOutcome(
        val timeline: Timeline?,
        val due: Double,
        val storeGeneration: Long?,
        val refreshFailed: Boolean,
    )

    private fun resolveTimeline(
        context: Context,
        store: Store,
        kind: String,
        canonicalConfig: String?,
        configKey: String,
        genDir: File?,
        genKey: String,
        refresh: Boolean,
        now: Double,
    ): TimelineOutcome {
        var storeGen = Store.storeGeneration(context)
        val cached = store.timeline(configKey, genKey, storeGen)
        val cachedDue = store.due(configKey, genKey, storeGen)
        if (!refresh && cached != null && cachedDue > now) {
            return TimelineOutcome(cached, cachedDue, storeGen, refreshFailed = false)
        }

        val budget = if (warm) WARM else COLD
        warm = true
        val deadline = SystemClock.elapsedRealtime() + budget
        var lastError: String? = null

        // Retry once if the app wrote to its store while our refresh ran (matching WidgetTimelineCache.resolveAcrossWrites).
        for (attempt in 0..1) {
            val before = Store.storeGeneration(context)
            val remaining = (deadline - SystemClock.elapsedRealtime()).coerceAtLeast(100L)
            val answer = Native.timeline(
                dir(context),
                kind.toByteArray(),
                canonicalConfig?.toByteArray(),
                genDir?.absolutePath?.toByteArray(),
                now,
                remaining,
            ).decodeToString()
            val after = Store.storeGeneration(context)
            storeGen = after
            if (before != after) {
                if (attempt == 0 && SystemClock.elapsedRealtime() < deadline) continue
                lastError = "store changed during refresh"
                break
            }
            try {
                val admitted = Timeline.admit(answer)
                val nextDue = admitted.refreshDue(now)
                if (after != null) {
                    store.keep(configKey, genKey, after, admitted, nextDue)
                    if (Store.storeGeneration(context) != after) {
                        if (attempt == 0 && SystemClock.elapsedRealtime() < deadline) continue
                        lastError = "store changed after refresh"
                        break
                    }
                }
                return TimelineOutcome(admitted, nextDue, after, refreshFailed = false)
            } catch (e: IllegalArgumentException) {
                lastError = e.message ?: "invalid timeline"
                break
            }
        }

        if (lastError != null) Log.w(TAG, "widget $kind: refresh: $lastError")
        val retryAt = now + Timeline.RETRY
        store.retry(configKey, genKey, storeGen, retryAt)
        val reusable = store.timeline(configKey, genKey, storeGen)
        return TimelineOutcome(reusable, retryAt, storeGen, refreshFailed = true)
    }

    /** Publish an Android 15+ generated preview in the system widget picker, respecting rate limits via a persisted stamp. */
    private fun updatePreview(context: Context, kind: String) {
        if (Build.VERSION.SDK_INT < 35) return
        val provider = providerOf(context, kind) ?: return
        val row = Row.of(context, kind) ?: return
        val genDir = Store.deliveredGeneration(context)
        val genKey = Store.generationKey(genDir)
        val locales = context.resources.configuration.locales.toLanguageTags()
        val stamp = "${Store.cohort(context)}|$genKey|$locales|${row.preview.hashCode()}"
        if (Store.previewStamp(context, kind) == stamp) return

        val previewSize = SizeF(row.defaultWidthDp, row.defaultHeightDp)
        val contentW = maxOf(1f, previewSize.width - 2 * INSET)
        val contentH = maxOf(1f, previewSize.height - 2 * INSET)
        val now = System.currentTimeMillis().toDouble()
        val canonical = row.canonicalize(null)
        val answer = JSONObject(
            Native.render(
                dir(context),
                kind.toByteArray(),
                row.preview.toByteArray(),
                canonical?.toByteArray(),
                genDir?.absolutePath?.toByteArray(),
                floatArrayOf(contentW, contentH),
                now,
                context.resources.configuration.fontScale,
            ).decodeToString(),
        )
        if (answer.has("error")) return
        val rendered = answer.getJSONArray("sizes")
        if (rendered.length() == 0) return
        val appId = answer.optString("appId").ifEmpty { null }
        val root = Node.parse(rendered.getJSONObject(0).getJSONObject("root"))
        val assetRoots = genDir?.let { listOf(it) } ?: emptyList()
        val views = try {
            inflateWithinBudget(
                context, links(context, kind, provider, 0), now, SystemClock.elapsedRealtime(),
                appId, listOf(previewSize), listOf(root), assetRoots = assetRoots,
            )
        } catch (_: Unsupported) {
            return
        } ?: return
        val published = runCatching {
            AppWidgetManager.getInstance(context).setWidgetPreview(
                ComponentName(context, provider),
                AppWidgetProviderInfo.WIDGET_CATEGORY_HOME_SCREEN,
                views,
            )
        }.getOrDefault(false)
        if (published) Store.recordPreviewStamp(context, kind, stamp)
    }

    /** When to wake for a render due at [instant]. Android lets an inexact alarm run up to three quarters of its lead
     * late, so one set far ahead of a countdown's end would leave the countdown below zero for minutes (D6). Until the
     * instant is within [LAST_LEAD], the alarm is set halfway there and set again when it runs; the last one is then at
     * most 45 seconds late. */
    internal fun approach(instant: Double, now: Double): Double =
        if (instant - now > LAST_LEAD) now + (instant - now) / 2 else instant

    /** Render placement [id] from [timeline]'s current entry (the preview without one); when the render next changes
     * by itself (a countdown's instant), or null. */
    private fun render(
        context: Context,
        manager: AppWidgetManager,
        kind: String,
        provider: String,
        row: Row?,
        id: Int,
        canonicalConfig: String?,
        genDir: File?,
        timeline: Timeline?,
        now: Double,
    ): Double? {
        val sizes = sizes(manager, id)
        val props = timeline?.current(now)?.props ?: row?.preview
        val flat = FloatArray(sizes.size * 2) { i ->
            maxOf(0f, (if (i % 2 == 0) sizes[i / 2].width else sizes[i / 2].height) - 2 * INSET)
        }
        val answer = JSONObject(
            Native.render(
                dir(context),
                kind.toByteArray(),
                props?.toByteArray(),
                canonicalConfig?.toByteArray(),
                genDir?.absolutePath?.toByteArray(),
                flat,
                now,
                context.resources.configuration.fontScale,
            ).decodeToString(),
        )
        if (answer.has("error")) {
            Log.w(TAG, "widget $kind: render: ${answer.getString("error")}")
            return null
        }
        val rendered = answer.getJSONArray("sizes")
        val appId = answer.optString("appId").ifEmpty { null }
        val elapsed = SystemClock.elapsedRealtime()
        val links = links(context, kind, provider, id)
        val roots = List(rendered.length()) { i -> Node.parse(rendered.getJSONObject(i).getJSONObject("root")) }
        val next = roots.mapNotNull { changes(it, now) }.minOrNull()
        val keyguard = isKeyguard(manager, id)
        val assetRoots = genDir?.let { listOf(it) } ?: emptyList()
        val views = try {
            inflateWithinBudget(
                context, links, now, elapsed, appId, sizes, roots,
                assetRoots = assetRoots, keyguard = keyguard,
            )
        } catch (e: Unsupported) {
            Log.w(TAG, "widget $kind: ${e.message}")
            return null
        } ?: run {
            Log.w(TAG, "widget $kind: views stayed past $MAX_BYTES bytes even at minimum bitmap scale")
            return null
        }
        try {
            manager.updateAppWidget(id, views)
        } catch (e: RuntimeException) {
            Log.w(TAG, "widget $kind #$id: updateAppWidget: $e")
            return null
        }
        return next
    }

    /** Conservative bitmap memory ceiling across all size variants in one update (below AppWidgetService's 6*W*H cap). */
    internal fun maxBitmapMemoryBytes(context: Context): Long {
        val dm = context.resources.displayMetrics
        val displayCap = 4L * dm.widthPixels.toLong() * dm.heightPixels.toLong()
        return minOf(displayCap, MAX_BITMAP_MEMORY_BYTES).coerceAtLeast(MIN_BITMAP_MEMORY_BYTES)
    }

    /** Inflate all size variants, stepping bitmap scale down if the combined parcel or total bitmap memory exceeds limits. */
    internal fun inflateWithinBudget(
        context: Context,
        links: Links,
        now: Double,
        elapsed: Long,
        appId: String?,
        sizes: List<SizeF>,
        roots: List<Node>,
        maxBytes: Int = MAX_BYTES,
        maxBitmapBytes: Long = maxBitmapMemoryBytes(context),
        assetRoots: List<File> = emptyList(),
        keyguard: Boolean = false,
    ): RemoteViews? {
        val density = context.resources.displayMetrics.density
        val start = density.coerceAtMost(3f)
        val scales = buildList {
            add(start)
            for (step in floatArrayOf(2f, 1.5f, 1f, 0.75f, 0.5f)) {
                if (step < start - 0.05f) add(step)
            }
        }
        for (scale in scales) {
            val budget = Painter.Budget(maxBitmapBytes)
            val variants = LinkedHashMap<SizeF, RemoteViews>()
            for (i in roots.indices) {
                variants[sizes[i]] = Inflater(
                    context, links, now, elapsed,
                    bitmapScale = scale, appId = appId, assetRoots = assetRoots, bitmapBudget = budget, keyguard = keyguard,
                ).widget(roots[i], INSET)
            }
            val views = if (variants.size == 1) variants.values.first() else RemoteViews(variants)
            if (budget.totalBytes <= maxBitmapBytes && parcelBytes(views) <= maxBytes) return views
            budget.recycleAll()
        }
        return null
    }

    internal fun parcelBytes(views: RemoteViews): Int =
        Parcel.obtain().let { p -> views.writeToParcel(p, 0); p.dataSize().also { p.recycle() } }

    /** The earliest instant a countdown, relative time, or interval progress in [node] changes by itself (D6). */
    internal fun changes(node: Node, now: Double): Double? {
        val intervalNext = node.progress?.let { p ->
            val start = p.start
            val end = p.end
            if (start != null && end != null && end > start && end > now) {
                if (now < start) start
                else minOf(end, now + maxOf(30_000.0, (end - start) / 20.0))
            } else null
        }
        return listOfNotNull(
            node.time?.datetime?.takeIf { node.time.format == "countdown" && it > now },
            node.time?.takeIf { it.format == "relative" }?.let { now + 60_000.0 },
            intervalNext,
            node.children.mapNotNull { changes(it, now) }.minOrNull(),
        ).minOrNull()
    }

    private fun isKeyguard(manager: AppWidgetManager, id: Int): Boolean {
        val category = manager.getAppWidgetOptions(id).getInt(
            AppWidgetManager.OPTION_APPWIDGET_HOST_CATEGORY,
            AppWidgetProviderInfo.WIDGET_CATEGORY_HOME_SCREEN,
        )
        return category == AppWidgetProviderInfo.WIDGET_CATEGORY_KEYGUARD
    }

    /** The placement's sizes in dp (`OPTION_APPWIDGET_SIZES`, else the portrait and landscape sizes), at most 16. */
    private fun sizes(manager: AppWidgetManager, id: Int): List<SizeF> {
        val options = manager.getAppWidgetOptions(id)
        @Suppress("DEPRECATION")
        val listed = options.getParcelableArrayList<SizeF>(AppWidgetManager.OPTION_APPWIDGET_SIZES).orEmpty()
        if (listed.isNotEmpty()) return listed.distinct().take(16)
        val minW = options.getInt(AppWidgetManager.OPTION_APPWIDGET_MIN_WIDTH)
        val maxW = options.getInt(AppWidgetManager.OPTION_APPWIDGET_MAX_WIDTH)
        val minH = options.getInt(AppWidgetManager.OPTION_APPWIDGET_MIN_HEIGHT)
        val maxH = options.getInt(AppWidgetManager.OPTION_APPWIDGET_MAX_HEIGHT)
        if (minW == 0 || minH == 0) return listOf(SizeF(110f, 110f))
        return listOf(SizeF(minW.toFloat(), maxH.toFloat()), SizeF(maxW.toFloat(), minH.toFloat())).distinct()
    }

    /** A placement's taps (D6): built-in widget actions or app links, each uniquely identified so PendingIntents never collide. */
    internal fun links(context: Context, kind: String, provider: String, id: Int): Links = object : Links {
        private fun activity(data: Uri?, identifier: String): PendingIntent {
            val intent = Intent(Intent.ACTION_VIEW)
                .setClassName(context, "dev.exact.app.MainActivity")
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_SINGLE_TOP)
                .setIdentifier(identifier)
            if (data != null) intent.data = data else intent.action = Intent.ACTION_MAIN
            return PendingIntent.getActivity(context, 0, intent, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
        }

        override fun open() = activity(null, "exact-widget:$kind:$id:open")

        override fun link(href: String, index: Int): PendingIntent = when (href) {
            "exact-widget:refresh" -> {
                val intent = Intent(Provider.ACTION_FORCE_REFRESH)
                    .setClassName(context, provider)
                    .putExtra(AppWidgetManager.EXTRA_APPWIDGET_IDS, intArrayOf(id))
                    .setIdentifier("exact-widget:$kind:$id:$index:refresh")
                PendingIntent.getBroadcast(context, 0, intent, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
            }
            "exact-widget:configure" -> {
                val intent = Intent(context, Configure::class.java)
                    .putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, id)
                    .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
                    .setIdentifier("exact-widget:$kind:$id:$index:configure")
                PendingIntent.getActivity(context, 0, intent, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
            }
            else -> activity(Uri.parse(href), "exact-widget:$kind:$id:$index:$href")
        }
    }

    private fun alarmIntent(context: Context, kind: String, provider: String): PendingIntent {
        val intent = Intent(Provider.ACTION_TICK)
            .setClassName(context, provider)
            .setData(Uri.parse("exact-widget:$kind"))
        return PendingIntent.getBroadcast(context, 0, intent, PendingIntent.FLAG_IMMUTABLE or PendingIntent.FLAG_UPDATE_CURRENT)
    }

    /** One alarm per kind, at the earliest render or refresh due; cancels when no finite wake is needed. */
    internal fun alarm(context: Context, kind: String, at: Double) {
        val provider = providerOf(context, kind) ?: return
        val alarms = context.getSystemService(AlarmManager::class.java) ?: return
        val pending = alarmIntent(context, kind, provider)
        if (!at.isFinite() || at <= 0.0) {
            alarms.cancel(pending)
            return
        }
        alarms.set(AlarmManager.RTC, at.toLong(), pending)
    }

    /** Cancel any scheduled tick alarm for [kind]. */
    fun cancelAlarm(context: Context, kind: String) {
        val provider = providerOf(context, kind) ?: return
        val alarms = context.getSystemService(AlarmManager::class.java) ?: return
        alarms.cancel(alarmIntent(context, kind, provider))
    }

    /** The provider class of [kind], as the app's manifest names it (`dev.exact.widget.kind` meta-data). */
    fun providerOf(context: Context, kind: String): String? =
        AppWidgetManager.getInstance(context).getInstalledProvidersForPackage(context.packageName, null)
            .firstOrNull { Provider.kindOf(context, it.provider.className) == kind }?.provider?.className

    private fun dir(context: Context): ByteArray {
        android.system.Os.setenv("XDG_CACHE_HOME", context.cacheDir.absolutePath, true)
        android.system.Os.setenv("EXACT_PACKAGE", context.packageName, true)
        Native.assets(context.assets)
        return context.filesDir.absolutePath.toByteArray()
    }

    /** Half the binder's 1 MB transaction (D2). */
    private const val MAX_BYTES = 500_000
    private const val MAX_BITMAP_MEMORY_BYTES = 6L * 1024L * 1024L
    private const val MIN_BITMAP_MEMORY_BYTES = 1024L * 1024L
}

/**
 * Per-configuration timeline cache, store-revision tracker, delivered OTA generation pointer, preview rate-limit
 * stamp, and placement configurations under `noBackupFilesDir/exact-widgets`.
 *
 * Each kind retains at most [MAX_CONFIGS] configuration timelines (matching Apple's `WidgetTimelineCache`), and
 * immediately expires any timeline written before the latest store revision so account changes never linger.
 */
internal class Store(private val context: Context, private val kind: String) {
    private val timelinesDir = File(root(context), "timelines/${hex(kind)}").apply { mkdirs() }

    private fun file(configKey: String) = File(timelinesDir, "$configKey.json")

    private fun read(configKey: String, expectedGenKey: String, storeGen: Long?): JSONObject? {
        if (storeGen == null) return null
        val target = file(configKey)
        val obj = runCatching { JSONObject(target.readText()) }.getOrNull() ?: return null
        if (obj.optString("cohort") != cohort(context) || obj.optString("generation") != expectedGenKey) {
            target.delete()
            return null
        }
        val savedStoreGen = obj.optLong("storeGeneration", -1L)
        if (savedStoreGen < storeGen) {
            target.delete()
            return null
        }
        if (savedStoreGen != storeGen) return null
        return obj
    }

    fun timeline(configKey: String, expectedGenKey: String, storeGen: Long?): Timeline? =
        read(configKey, expectedGenKey, storeGen)
            ?.optJSONArray("timeline")
            ?.let { runCatching { Timeline.admit(it.toString()) }.getOrNull() }

    fun due(configKey: String, expectedGenKey: String, storeGen: Long?): Double =
        read(configKey, expectedGenKey, storeGen)?.optDouble("due", 0.0) ?: 0.0

    fun keep(configKey: String, expectedGenKey: String, storeGen: Long, timeline: Timeline, due: Double) {
        val payload = JSONObject()
            .put("cohort", cohort(context))
            .put("generation", expectedGenKey)
            .put("storeGeneration", storeGen)
            .put("savedAt", System.currentTimeMillis())
            .put("due", due)
            .put("timeline", JSONArray(timeline.json()))
        writeAtomic(file(configKey), payload.toString())
        evictOldest(keepName = "$configKey.json")
    }

    fun retry(configKey: String, expectedGenKey: String, storeGen: Long?, due: Double) {
        if (storeGen == null) return
        val existing = read(configKey, expectedGenKey, storeGen)
            ?: JSONObject()
                .put("cohort", cohort(context))
                .put("generation", expectedGenKey)
                .put("storeGeneration", storeGen)
        existing.put("savedAt", System.currentTimeMillis()).put("due", due)
        writeAtomic(file(configKey), existing.toString())
        evictOldest(keepName = "$configKey.json")
    }

    private fun evictOldest(keepName: String) {
        val files = timelinesDir.listFiles { f -> f.isFile && f.name.endsWith(".json") && !f.name.startsWith(".") }
            ?: return
        if (files.size <= MAX_CONFIGS) return
        val ordered = files.filter { it.name != keepName }.sortedBy { f ->
            runCatching { JSONObject(f.readText()).optLong("savedAt", f.lastModified()) }.getOrDefault(f.lastModified())
        }
        for (old in ordered.take(files.size - MAX_CONFIGS)) old.delete()
    }

    companion object {
        /** Maximum distinct configurations cached per widget kind (matching Apple's WidgetTimelineCache.kept). */
        const val MAX_CONFIGS = 8

        internal fun root(context: Context) = File(context.noBackupFilesDir, "exact-widgets").apply { mkdirs() }

        fun cohort(context: Context): String {
            val info = context.packageManager.getPackageInfo(context.packageName, 0)
            return "${info.longVersionCode}-${info.lastUpdateTime}"
        }

        /** Current monotonic store revision written by the app; 0 if absent, null if corrupt/unreadable. */
        fun storeGeneration(context: Context): Long? {
            val file = File(root(context), "store-generation")
            if (!file.exists()) return 0L
            return runCatching { file.readText().trim().toLong() }.getOrNull()
        }

        /** Verified delivered OTA generation directory if published by this exact APK cohort, else null (embedded). */
        fun deliveredGeneration(context: Context): File? {
            val file = File(root(context), "generation.json")
            if (!file.exists()) return null
            val obj = runCatching { JSONObject(file.readText()) }.getOrNull() ?: return null
            if (obj.optString("apk") != cohort(context)) return null
            val dir = obj.optString("dir").takeIf { it.isNotEmpty() }?.let(::File) ?: return null
            return dir.takeIf { it.isDirectory }
        }

        fun generationKey(genDir: File?): String =
            if (genDir == null) "embedded" else "gen-${sha256(genDir.absolutePath)}"

        fun configKey(canonicalConfig: String?): String =
            if (canonicalConfig == null) "default" else sha256(canonicalConfig)

        fun previewStamp(context: Context, kind: String): String? =
            runCatching { File(root(context), "preview-${hex(kind)}.txt").readText() }.getOrNull()

        fun recordPreviewStamp(context: Context, kind: String, stamp: String) =
            writeAtomic(File(root(context), "preview-${hex(kind)}.txt"), stamp)

        fun clearKind(context: Context, kind: String) {
            File(root(context), "timelines/${hex(kind)}").deleteRecursively()
            File(root(context), "preview-${hex(kind)}.txt").delete()
        }

        private fun configurationFile(dir: File, id: Int) = File(dir, "configuration-$id.json")

        private fun configurationFile(context: Context, id: Int) = configurationFile(root(context), id)

        fun configuration(context: Context, id: Int): String? = runCatching { configurationFile(context, id).readText() }.getOrNull()

        fun configure(context: Context, id: Int, choices: JSONObject) =
            writeAtomic(configurationFile(context, id), choices.toString())

        fun forget(context: Context, id: Int) { configurationFile(context, id).delete() }

        /** Remap restored configurations in parallel through temporary files so overlapping shifts and cycles never
         * clobber a source waiting to move. */
        fun move(context: Context, old: IntArray, new: IntArray) {
            val pairs = old.zip(new)
            if (pairs.isEmpty()) return
            val dir = root(context)
            val token = java.util.UUID.randomUUID().toString()
            val staged = ArrayList<Pair<File, Int>>()
            val clear = ArrayList<Int>()
            val keep = HashSet<Int>()
            for ((index, pair) in pairs.withIndex()) {
                val (from, to) = pair
                if (from == to) {
                    keep += to
                    continue
                }
                val temp = File(dir, ".configuration-restore-$token-$index.tmp")
                if (configurationFile(dir, from).renameTo(temp)) {
                    staged += temp to to
                } else {
                    clear += to
                }
            }
            val targets = staged.map { it.second }.toSet()
            for (to in clear) {
                if (to !in targets && to !in keep) configurationFile(dir, to).delete()
            }
            for ((temp, to) in staged) {
                val target = configurationFile(dir, to)
                if (!temp.renameTo(target)) {
                    target.delete()
                    if (!temp.renameTo(target)) temp.delete()
                }
            }
        }

        private fun writeAtomic(target: File, text: String) {
            target.parentFile?.mkdirs()
            val temp = File(target.parentFile, ".${target.name}.${System.nanoTime()}.tmp")
            temp.writeText(text)
            if (!temp.renameTo(target)) {
                target.delete()
                if (!temp.renameTo(target)) temp.delete()
            }
        }

        private fun hex(text: String): String =
            text.toByteArray(Charsets.UTF_8).joinToString("") { "%02x".format(it) }

        private fun sha256(text: String): String =
            MessageDigest.getInstance("SHA-256").digest(text.toByteArray(Charsets.UTF_8))
                .joinToString("") { "%02x".format(it) }
    }
}
