@file:Suppress("UNUSED_PARAMETER")

package exact.android

import android.view.KeyEvent
import android.view.Window
import java.nio.ByteBuffer

internal const val SHORTCUTS = false

typealias ShortcutActivity = AudioActivity
internal typealias ShortcutOwner = KeyOwner

internal fun SceneState.readShortcuts(node: SceneNode, buf: ByteBuffer) {}
internal fun SceneState.forgetShortcuts(node: SceneNode) {}
internal fun SceneState.pressShortcut(
    window: Window, event: KeyEvent, dialogs: ExactDialogHost, press: (Long, Int, Int) -> Unit,
) = false
