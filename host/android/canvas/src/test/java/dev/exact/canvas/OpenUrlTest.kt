package dev.exact.canvas

import android.content.ActivityNotFoundException
import android.content.ComponentName
import android.content.Intent
import android.content.IntentFilter
import android.provider.Settings
import org.junit.Assert.assertEquals
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.annotation.Implementation
import org.robolectric.annotation.Implements

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [33, 35], manifest = Config.NONE, shadows = [OpenUrlTest.Host::class])
class OpenUrlTest {
    @Implements(Native::class, isInAndroidSdk = false)
    class Host {
        companion object {
            val answers = mutableListOf<Pair<Int, String?>>()
            @JvmStatic @Implementation fun __staticInitializer__() {}
            @JvmStatic @Implementation fun answer(id: Int, value: String?) { answers.add(id to value) }
        }
    }

    class Links : ExactActivity() {
        var last: Intent? = null
        var failActions = HashSet<String>()
        override fun startActivity(intent: Intent) {
            if (intent.action in failActions) throw SecurityException("blocked by OEM")
            last = intent
            when (intent.data?.scheme) {
                "missing" -> throw ActivityNotFoundException()
                "private" -> throw SecurityException()
            }
        }
    }

    private fun openWord(id: Int, url: String): IntArray {
        val bytes = url.toByteArray()
        val payload = IntArray((bytes.size + 3) / 4)
        bytes.forEachIndexed { i, b -> payload[i / 4] = payload[i / 4] or ((b.toInt() and 255) shl (8 * (i % 4))) }
        return intArrayOf(Requests.OPEN, id, 1 + payload.size, bytes.size) + payload
    }

    @Test fun openAnswersEachIntentOnceEvenWithoutAnActivity() {
        val activity = Robolectric.buildActivity(Links::class.java).get()
        val requests = Requests(activity)
        Host.answers.clear()
        requests.perform(openWord(1, "DeMo:///links?q=a+b&encoded=%2B"))
        assertEquals(Intent.ACTION_VIEW, activity.last?.action)
        assertEquals(false, activity.last?.hasCategory(Intent.CATEGORY_BROWSABLE))
        assertEquals("demo:///links?q=a+b&encoded=%2B", activity.last?.dataString)
        requests.perform(openWord(2, "missing:one"))
        requests.perform(openWord(3, "private:two"))
        Requests.detached(openWord(4, "demo:three"))
        requests.perform(openWord(5, "sms:5550100"))
        assertEquals(Intent.ACTION_SENDTO, activity.last?.action)
        requests.perform(openWord(6, "https://example.com"))
        assertEquals(true, activity.last?.hasCategory(Intent.CATEGORY_BROWSABLE))
        requests.perform(openWord(7, "app-settings:live-updates"))
        assertEquals(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, activity.last?.action)
        assertEquals(listOf(1 to "opened", 2 to "failed", 3 to "failed", 4 to "failed", 5 to "opened", 6 to "opened", 7 to "opened"), Host.answers)
    }

    @Test fun liveUpdatesSettingsPrefersNotificationSettingsAndFallsBackOnSecurityError() {
        val activity = Robolectric.buildActivity(Links::class.java).get()
        val requests = Requests(activity)
        val pm = shadowOf(activity.packageManager)
        val settingsComponent = ComponentName("com.android.settings", "com.android.settings.SettingsActivity")
        pm.addActivityIfNotPresent(settingsComponent)
        pm.addIntentFilterForActivity(
            settingsComponent,
            IntentFilter(Settings.ACTION_APP_NOTIFICATION_SETTINGS).apply { addCategory(Intent.CATEGORY_DEFAULT) },
        )
        Host.answers.clear()
        requests.perform(openWord(10, "app-settings:live-updates"))
        assertEquals(Settings.ACTION_APP_NOTIFICATION_SETTINGS, activity.last?.action)

        // When OEM blocks notification settings with SecurityException, falls back to app details settings.
        activity.failActions.add(Settings.ACTION_APP_NOTIFICATION_SETTINGS)
        requests.perform(openWord(11, "app-settings:live-updates"))
        assertEquals(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, activity.last?.action)
        assertEquals(listOf(10 to "opened", 11 to "opened"), Host.answers)
    }
}
