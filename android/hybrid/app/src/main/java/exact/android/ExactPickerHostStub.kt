@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.app.Activity
import android.content.Context
import java.nio.ByteBuffer

internal const val DATE_PICKERS = false
typealias ExactPickerHost = Any

internal fun SceneState.clearPickers(hardReset: Boolean) {}
internal fun SceneState.removePicker(id: Int) {}
internal fun SceneState.readPicker(node: SceneNode, buf: ByteBuffer, timed: Boolean) {}
internal fun SceneState.dismissPicker() {}
internal fun SceneState.isPicker(id: Int) = false
internal fun SceneState.showPicker(activity: Activity, id: Int, generation: Int, dark: Boolean, commit: (String) -> Unit) = false
internal fun SceneState.reconcilePicker() {}
internal fun ExactActivity.namePickers() {}
internal fun SceneState.turnPicker(context: Context) {}
