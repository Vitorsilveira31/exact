package exact.android

import android.content.SharedPreferences

internal const val ROOT_SETTINGS = true

internal fun createApp(plan: ByteArray, preferences: SharedPreferences): Long =
    SettingsNative(preferences).createApp(plan)

internal class SettingsNative(private val preferences: SharedPreferences) {
    external fun createApp(plan: ByteArray): Long

    // A null argument reads. A persisted optional value is the JSON string "null". No state takes
    // an empty text, so a saved value that is too long or not a text reads as one.
    fun setting(key: String, value: String?, limit: Int): String? {
        if (value != null) {
            // Publish to other windows now and schedule the disk write on Android's writer.
            preferences.edit().putString(key, value).apply()
            return null
        }
        return try {
            preferences.getString(key, null)?.let { if (it.length <= limit) it else "" }
        } catch (_: ClassCastException) {
            ""
        }
    }
}
