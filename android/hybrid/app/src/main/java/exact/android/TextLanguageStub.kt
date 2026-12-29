@file:Suppress("UNUSED_PARAMETER")

package exact.android

import android.icu.text.BreakIterator
import android.text.TextPaint
import android.widget.EditText
import java.nio.ByteBuffer

internal const val TEXT_LANGUAGE = false
typealias LanguageNode = AtomNode
typealias LanguageMeasurer = Any

internal var SceneNode.language: String
    get() = ""
    set(_) {}

internal fun SceneNode.readLanguage(buf: ByteBuffer, scene: SceneState) {}
internal fun EditText.speak(language: String) {}
internal fun SceneNode.spoken(words: CharSequence): CharSequence = words
internal fun SceneState.spokenText(node: SceneNode): CharSequence = node.text
internal fun SceneState.spokenLiveText(
    node: SceneNode, text: String, transformFor: (Int) -> GestureController.TransformState?,
): CharSequence = text
internal fun SceneState.spokenName(
    node: SceneNode, skipNestedLive: Boolean, transformFor: (Int) -> GestureController.TransformState?,
): CharSequence = ""
internal fun TextMeasurer.speak(paint: TextPaint) {}
internal fun TextMeasurer.inLanguage(tag: String): TextMeasurer = this
internal fun TextMeasurer.breakAfter(text: CharSequence, paint: TextPaint, from: Int): Int = BreakIterator.DONE
