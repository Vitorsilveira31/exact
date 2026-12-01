package dev.exact.canvas

import android.appwidget.AppWidgetManager
import android.appwidget.AppWidgetProviderInfo
import android.content.ComponentName
import android.content.Context
import android.os.Looper
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows
import org.robolectric.annotation.Config
import java.io.File
import java.time.Duration

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [34])
class WidgetNotifyTest {
    private val context: Context = RuntimeEnvironment.getApplication()

    @Test
    fun widgetless_app_reports_no_widgets_and_creates_no_state_directory() {
        WidgetNotify.resetForTests()
        val dir = File(context.noBackupFilesDir, "exact-widgets")
        dir.deleteRecursively()
        assertFalse(WidgetNotify.hasWidgets(context))
        WidgetNotify.configure(context)
        assertFalse("widgetless APK leaves no exact-widgets dir", dir.exists())
        WidgetNotify.debounced(context)
        WidgetNotify.now(context)
        Shadows.shadowOf(Looper.getMainLooper()).idleFor(Duration.ofSeconds(1))
        assertTrue(Shadows.shadowOf(RuntimeEnvironment.getApplication()).broadcastIntents.isEmpty())
    }

    @Test
    fun debounced_coalesces_bursts_and_now_flushes_immediately_for_placed_widgets() {
        WidgetNotify.resetForTests()
        val manager = AppWidgetManager.getInstance(context)
        val shadowManager = Shadows.shadowOf(manager)
        val provider = ComponentName(context.packageName, "dev.exact.app.ExactWidget_74657374")
        val info = AppWidgetProviderInfo().apply { this.provider = provider }
        shadowManager.addInstalledProvidersForProfile(null, info)
        shadowManager.addBoundWidget(42, info)
        val shadowApp = Shadows.shadowOf(RuntimeEnvironment.getApplication())
        shadowApp.clearBroadcastIntents()

        assertTrue(WidgetNotify.hasWidgets(context))
        WidgetNotify.debounced(context)
        WidgetNotify.debounced(context)
        WidgetNotify.debounced(context)
        Shadows.shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(200))
        assertEquals(0, shadowApp.broadcastIntents.size)

        Shadows.shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(400))
        assertEquals(1, shadowApp.broadcastIntents.size)
        assertEquals(AppWidgetManager.ACTION_APPWIDGET_UPDATE, shadowApp.broadcastIntents[0].action)
        assertEquals(provider, shadowApp.broadcastIntents[0].component)

        shadowApp.clearBroadcastIntents()
        WidgetNotify.debounced(context)
        WidgetNotify.now(context)
        Shadows.shadowOf(Looper.getMainLooper()).idleFor(Duration.ofMillis(10))
        assertEquals(1, shadowApp.broadcastIntents.size)
        // Waiting past debounce window fires no second broadcast.
        Shadows.shadowOf(Looper.getMainLooper()).idleFor(Duration.ofSeconds(1))
        assertEquals(1, shadowApp.broadcastIntents.size)
    }

    @Test
    fun pin_refuses_cleanly_when_kind_is_missing_or_pinning_unsupported() {
        val activity = Robolectric.buildActivity(OpenUrlTest.Links::class.java).get()
        assertThrows(IllegalStateException::class.java) {
            WidgetNotify.pin(activity, "missing-kind")
        }
    }
}
