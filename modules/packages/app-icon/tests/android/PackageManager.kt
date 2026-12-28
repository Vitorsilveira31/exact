package android.content.pm

import android.content.ComponentName

/** The launcher entries of an installed app, whose manifest enables only the app's own icon. */
class PackageManager {
    companion object {
        const val COMPONENT_ENABLED_STATE_DEFAULT = 0
        const val COMPONENT_ENABLED_STATE_ENABLED = 1
        const val COMPONENT_ENABLED_STATE_DISABLED = 2
        const val DONT_KILL_APP = 1
        const val PERMISSION_GRANTED = 0
        private const val OWN = "exact.android.AppIcon"
    }

    private val states = mutableMapOf(OWN to 0, "$OWN.paper" to 0, "$OWN.Night" to 0, "$OWN.linen" to 0)
    val shown get() = states.filter { (name, state) -> state == 1 || state == 0 && name == OWN }.keys

    fun getComponentEnabledSetting(component: ComponentName) = states.getValue(component.name)

    fun setComponentEnabledSetting(component: ComponentName, state: Int, flags: Int) {
        check(component.name in states) { "the manifest has no ${component.name}" }
        check(flags == DONT_KILL_APP) { "a choice of icon stops the app" }
        states[component.name] = state
        check(shown.isNotEmpty()) { "the app left the launcher" }
    }
}
