package exact.android

import android.content.Context
import android.provider.Settings
import android.text.format.DateFormat
import java.util.Locale

internal fun formatTag(tag: String, locale: Locale, context: Context?): String {
    val chose = context?.let { Settings.System.getString(it.contentResolver, Settings.System.TIME_12_24) }
    return formatTag(tag, locale, chose) { DateFormat.getBestDateTimePattern(it, "j") }
}

/** The [tag] of [locale], with the hours that a person [chose] ("12" or "24") where its [pattern] has others. */
internal fun formatTag(tag: String, locale: Locale, chose: String?, pattern: (Locale) -> String): String {
    val cycle = when (chose) {
        "12" -> "h12"
        "24" -> "h23"
        else -> return tag
    }
    if (tag.isEmpty() || locale.getUnicodeLocaleType("hc") != null) return tag
    // Quotes hold literal text: fr-CA writes `HH 'h'`.
    val fields = pattern(locale).split('\'').filterIndexed { i, _ -> i % 2 == 0 }.joinToString("")
    val hour = fields.firstOrNull { it in "hKHk" } ?: return tag
    if ((hour == 'h' || hour == 'K') == (cycle == "h12")) return tag
    val chosen = Locale.Builder().setLanguageTag(tag).setUnicodeLocaleKeyword("hc", cycle).build().toLanguageTag()
    // The session refuses a longer tag.
    return if (chosen.length <= 64) chosen else tag
}
