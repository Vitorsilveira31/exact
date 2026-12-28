@file:Suppress("UNUSED_PARAMETER")
package exact.android

import android.content.Context
import android.view.View

internal const val OPTION_LINES = false

internal inline fun hasLines(choices: Choices) = false
internal inline fun showRows(
    context: Context, anchor: View, choices: Choices, direction: Int,
    noinline choose: (Int) -> Unit, noinline closed: () -> Unit,
): () -> Unit = error("This app has no option with a second line.")
