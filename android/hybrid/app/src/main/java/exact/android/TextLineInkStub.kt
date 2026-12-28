@file:Suppress("NOTHING_TO_INLINE", "UNUSED_PARAMETER")
package exact.android

import android.graphics.Canvas
import android.graphics.Paint
import android.text.Layout
import android.text.SpannableStringBuilder
import android.text.Spanned
import java.nio.ByteBuffer
import java.util.TreeMap

internal const val LINE_INKS = false
internal typealias LineInkNode = LanguageNode
internal typealias LineInks = IntRange

internal inline val SceneNode.lineInks: LineInks? get() = null
internal inline val LineInks?.plain get() = 3
internal inline fun SceneNode.readLineInks(buf: ByteBuffer) {}
internal inline fun SceneNode.inked(text: CharSequence): CharSequence = text
internal inline val CharSequence.styled get() = this is Spanned
internal inline fun SpannableStringBuilder.inkLines(run: SceneNode, start: Int, background: Int) {}
internal inline fun SceneState.runLineInks(node: SceneNode): TreeMap<Int, LineInks?>? = null
internal inline fun Layout.drawInked(canvas: Canvas) = draw(canvas)
internal inline fun Canvas.drawInkedLines(
    inks: LineInks?, left: Float, right: Float, underline: Float, through: Float, thickness: Float, paint: Paint,
    draw: () -> Unit,
) = draw()
internal inline fun Canvas.drawInkedLine(
    node: SceneNode, x: Float, baseline: Float, width: Float, paint: Paint, draw: () -> Unit,
) = draw()
