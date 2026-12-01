package dev.exact.canvas

import android.app.Activity
import android.appwidget.AppWidgetManager
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.os.FileObserver
import android.os.Handler
import android.os.Looper
import android.system.Os
import java.io.File

/**
 * Coordinates home-screen widget updates, OTA generation publication, API 35+ preview refreshes, and in-app pinning
 * without linking `:widgets` into `:canvas`: every interaction crosses the process boundary via [AppWidgetManager] and
 * explicit broadcasts, so widgetless APKs carry zero `:widgets` code or runtime work.
 */
object WidgetNotify {
    private const val ACTION_REFRESH_PREVIEWS = "dev.exact.widgets.REFRESH_PREVIEWS"
    private const val DEBOUNCE_MS = 500L
    private const val IN_IGNORED = 0x00008000

    private val main = Handler(Looper.getMainLooper())
    private var pending: Runnable? = null
    private var observer: FileObserver? = null
    @Volatile private var cachedHasWidgets: Boolean? = null
    private val configured = java.util.concurrent.atomic.AtomicBoolean(false)

    /** Reset process-wide caches in Robolectric unit tests. */
    internal fun resetForTests() {
        cachedHasWidgets = null
        configured.set(false)
        observer?.stopWatching()
        observer = null
        pending?.let { main.removeCallbacks(it) }
        pending = null
    }

    /** Whether this APK declares at least one home-screen widget provider (Android 12+), cached per process. */
    fun hasWidgets(context: Context): Boolean {
        cachedHasWidgets?.let { return it }
        val present = if (Build.VERSION.SDK_INT < 31) {
            false
        } else {
            val manager = context.getSystemService(AppWidgetManager::class.java)
            manager?.getInstalledProvidersForPackage(context.packageName, null)?.isNotEmpty() == true
        }
        cachedHasWidgets = present
        return present
    }

    /**
     * Expose the widget state directory and APK cohort to `exact-painted`, watch for atomic store/storage/generation
     * updates while the app runs, and ask `:widgets` to publish API 35+ picker previews once per process.
     * No-op when the APK has no widgets.
     */
    internal fun configure(app: Context) {
        if (!hasWidgets(app)) return
        if (!configured.compareAndSet(false, true)) return
        val dir = File(app.noBackupFilesDir, "exact-widgets").apply { mkdirs() }
        Os.setenv("EXACT_WIDGET_STATE_DIR", dir.absolutePath, true)
        val info = app.packageManager.getPackageInfo(app.packageName, 0)
        Os.setenv("EXACT_WIDGET_APK_COHORT", "${info.longVersionCode}-${info.lastUpdateTime}", true)
        watch(app.applicationContext, dir)
        refreshPreviews(app.applicationContext)
    }

    private fun watch(app: Context, dir: File) {
        if (observer != null || Build.VERSION.SDK_INT < 29) return
        val mask = FileObserver.MOVED_TO or FileObserver.DELETE or FileObserver.DELETE_SELF or FileObserver.MOVE_SELF
        val watcher = object : FileObserver(dir, mask) {
            override fun onEvent(event: Int, path: String?) {
                if ((event and (DELETE_SELF or MOVE_SELF or IN_IGNORED)) != 0) {
                    val self = this
                    main.post {
                        if (observer !== self) return@post
                        self.stopWatching()
                        observer = null
                        if (dir.mkdirs() || dir.isDirectory) watch(app, dir)
                    }
                    return
                }
                when (path) {
                    "store-generation" -> debounced(app)
                    "generation.json" -> now(app, refreshPreviews = true)
                }
            }
        }
        watcher.startWatching()
        observer = watcher
    }

    /** Schedule a coalesced widget update 500 ms after the last store, storage, or content-index write. */
    fun debounced(context: Context) {
        if (!hasWidgets(context)) return
        val app = context.applicationContext
        main.post {
            pending?.let { main.removeCallbacks(it) }
            val task = Runnable {
                pending = null
                broadcastUpdate(app, refreshPreviews = false)
            }
            pending = task
            main.postDelayed(task, DEBOUNCE_MS)
        }
    }

    /** Immediately flush any pending debounced update and ask placed widgets to refresh. */
    fun now(context: Context, refreshPreviews: Boolean = false) {
        if (!hasWidgets(context)) return
        val app = context.applicationContext
        main.post {
            pending?.let { main.removeCallbacks(it) }
            pending = null
            broadcastUpdate(app, refreshPreviews)
        }
    }

    /** Ask `:widgets` to publish or update Android 15+ generated widget picker previews. */
    fun refreshPreviews(context: Context) {
        if (Build.VERSION.SDK_INT < 35) return
        val manager = context.getSystemService(AppWidgetManager::class.java) ?: return
        for (info in manager.getInstalledProvidersForPackage(context.packageName, null)) {
            context.sendBroadcast(Intent(ACTION_REFRESH_PREVIEWS).setComponent(info.provider))
        }
    }

    /** Request the default launcher to pin widget [kind] to the home screen. Throws if unsupported or unknown. */
    internal fun pin(activity: Activity, kind: String) {
        if (Build.VERSION.SDK_INT < 31 || kind.isEmpty()) {
            throw IllegalStateException("widget pinning unavailable")
        }
        val manager = activity.getSystemService(AppWidgetManager::class.java)
            ?: throw IllegalStateException("AppWidgetManager unavailable")
        if (!manager.isRequestPinAppWidgetSupported) {
            throw IllegalStateException("launcher does not support widget pinning")
        }
        val provider = manager.getInstalledProvidersForPackage(activity.packageName, null)
            .firstOrNull { info ->
                runCatching {
                    activity.packageManager.getReceiverInfo(info.provider, PackageManager.GET_META_DATA)
                        .metaData?.getString("dev.exact.widget.kind") == kind
                }.getOrDefault(false)
            }?.provider ?: throw IllegalStateException("no widget provider for kind $kind")
        if (!manager.requestPinAppWidget(provider, null, null)) {
            throw IllegalStateException("launcher declined widget pin for $kind")
        }
    }

    internal fun broadcastUpdate(context: Context, refreshPreviews: Boolean) {
        if (Build.VERSION.SDK_INT < 31) return
        val manager = context.getSystemService(AppWidgetManager::class.java) ?: return
        for (info in manager.getInstalledProvidersForPackage(context.packageName, null)) {
            if (refreshPreviews && Build.VERSION.SDK_INT >= 35) {
                context.sendBroadcast(Intent(ACTION_REFRESH_PREVIEWS).setComponent(info.provider))
            }
            val ids = manager.getAppWidgetIds(info.provider)
            if (ids.isEmpty()) continue
            context.sendBroadcast(
                Intent(AppWidgetManager.ACTION_APPWIDGET_UPDATE)
                    .setComponent(info.provider)
                    .putExtra(AppWidgetManager.EXTRA_APPWIDGET_IDS, ids),
            )
        }
    }
}
