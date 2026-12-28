package exact.modules.exact_app_icon

import android.app.Activity
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Bundle

/** The launcher alias that shows the app's own icon. That of another icon ends with its name. */
private const val OWN = "exact.android.AppIcon"

// The build appends `ICONS`, the names in app.json, and `RETIRED`, the names of earlier releases.

private fun alias(context: Context, name: String?) =
    ComponentName(context, if (name == null) OWN else "$OWN.$name")

private fun enabled(context: Context, name: String) =
    context.packageManager.getComponentEnabledSetting(alias(context, name)) ==
        PackageManager.COMPONENT_ENABLED_STATE_ENABLED

/** The name of the icon that the launcher shows, or null for the app's own. */
internal fun chosenIcon(context: Context) = ICONS.firstOrNull { enabled(context, it) }

/** Enables the alias of [name] before it disables the others, so the launcher always has an icon. */
internal fun showIcon(context: Context, name: String?) {
    val names = ICONS + RETIRED
    // The manifest of an app without other icons has no alias.
    if (names.isEmpty()) return
    fun set(icon: String?, state: Int) = context.packageManager
        .setComponentEnabledSetting(alias(context, icon), state, PackageManager.DONT_KILL_APP)
    set(name, PackageManager.COMPONENT_ENABLED_STATE_ENABLED)
    if (name != null) set(null, PackageManager.COMPONENT_ENABLED_STATE_DISABLED)
    for (other in names) {
        if (other != name && enabled(context, other)) set(other, PackageManager.COMPONENT_ENABLED_STATE_DISABLED)
    }
}

/**
 * The target of every launcher alias. It starts the app's activity in the app's own task and ends,
 * so a task never depends on an alias that a later choice disables.
 */
class LauncherActivity : Activity() {
    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        // Firebase starts the launcher entry with the data of a message, so the extras stay.
        startActivity(
            Intent(intent).setPackage(null).setClassName(this, "exact.android.ExactActivity")
                .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
        )
        finish()
        if (RETIRED.any { enabled(this, it) }) showIcon(this, chosenIcon(this))
    }
}
