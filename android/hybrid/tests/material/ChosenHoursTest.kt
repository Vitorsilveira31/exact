package exact.android

import android.provider.Settings
import java.util.Locale
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config

/** The regional format names the hours of Android's own setting, by Android's own patterns.
 * Robolectric has no such patterns for API 29. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [36], manifest = Config.NONE)
class ChosenHoursTest {
    private val language = Locale.getDefault(Locale.Category.FORMAT)

    @After fun restore() = Locale.setDefault(Locale.Category.FORMAT, language)

    @Test fun theFormatLocaleNamesHoursThatTheLocaleDoesNotHave() {
        val app = RuntimeEnvironment.getApplication()
        for ((tag, chosen, expected) in listOf(
            listOf("en-US", null, "en-US"),
            listOf("en-US", "12", "en-US"),
            listOf("en-US", "24", "en-US-u-hc-h23"),
            listOf("de-DE", "24", "de-DE"),
            listOf("de-DE", "12", "de-DE-u-hc-h12"),
            listOf("fr-CA", "24", "fr-CA"),
        )) {
            Locale.setDefault(Locale.Category.FORMAT, Locale.forLanguageTag(tag!!))
            Settings.System.putString(app.contentResolver, Settings.System.TIME_12_24, chosen)
            assertEquals("$tag $chosen", expected, ExactWallClock.sample(app).formatLocale)
            assertEquals("$tag $chosen", expected, OffsetWake.offsetSample(app).formatLocale)
        }
    }
}
