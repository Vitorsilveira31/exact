@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.view.Menu

internal const val OPTION_GROUPS = false

internal inline fun Menu.addSections(choices: Choices, title: (Choice) -> CharSequence) {}
