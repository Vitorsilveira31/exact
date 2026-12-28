package exact.android

import android.view.Menu

internal const val OPTION_GROUPS = true

/** Each group is a section of the menu under a disabled row with its label, and so are the options between groups. */
internal fun Menu.addSections(choices: Choices, title: (Choice) -> CharSequence) {
    var section = 0
    choices.options.forEachIndexed { index, choice ->
        if (choice.isHeading || choice.endsGroup) section++
        // The end of a group has no row.
        if (!choice.endsGroup) add(section, index, index, title(choice)).isEnabled = choice.enabled
    }
    setGroupDividerEnabled(true)
    for (group in 0..section) setGroupCheckable(group, true, true)
    choices.options.forEachIndexed { index, choice ->
        if (choice.isHeading) findItem(index)?.isCheckable = false
    }
    // The menu clears a check only within a section. This is the only check in it, and a press closes it.
    findItem(choices.selected)?.isChecked = true
}
