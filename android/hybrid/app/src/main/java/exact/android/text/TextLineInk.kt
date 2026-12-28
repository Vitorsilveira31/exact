package exact.android

import android.graphics.Canvas
import android.graphics.Paint
import android.text.Layout
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.text.TextPaint
import android.text.style.CharacterStyle
import java.nio.ByteBuffer
import java.util.TreeMap
import kotlin.math.max
import kotlin.math.roundToInt

internal const val LINE_INKS = true

/** The colours of the lines of a text. Zero is a line in the colour of the letters, which their paint draws. */
internal data class LineInks(val underline: Int, val through: Int)

open class LineInkNode : LanguageNode() {
    internal var lineInks: LineInks? = null
}

/** The lines that the paint of the letters draws, as in bits 2 and 3 of the text's flags. */
internal val LineInks?.plain: Int
    get() = this?.let { (if (it.underline == 0) 1 else 0) or (if (it.through == 0) 2 else 0) } ?: 3

/** Read what follows the language of a text. Bit 4 of the alignment announces it. */
internal fun SceneNode.readLineInks(buf: ByteBuffer) {
    lineInks = if (textAlign and 0x10 != 0) LineInks(buf.int, buf.int) else null
    textAlign = textAlign and 0xF
}

/**
 * Two colours cannot be on one paint, so each line is drawn alone, in a pass that hides the letters.
 * The backgrounds of the runs go below a coloured underline, so they have a pass of their own too.
 */
private enum class Pass { ALL, BACKGROUNDS, UNDERLINE, LETTERS, THROUGH }

private class LineInkSpan(private val inks: LineInks?, val onBackground: Boolean) : CharacterStyle() {
    var pass = Pass.ALL

    fun ink(pass: Pass) = when (pass) {
        Pass.UNDERLINE -> inks?.underline ?: 0
        Pass.THROUGH -> inks?.through ?: 0
        else -> 0
    }

    override fun updateDrawState(paint: TextPaint) {
        if (pass == Pass.ALL) return
        if (pass != Pass.BACKGROUNDS) paint.bgColor = 0
        if (pass == Pass.LETTERS) return
        paint.color = 0
        paint.isUnderlineText = false
        paint.isStrikeThruText = false
        // Hidden letters would still cast a blurred shadow.
        paint.clearShadowLayer()
        paint.underlineColor = ink(pass)
        paint.underlineThickness = paint.underlineThickness()
        if (pass == Pass.THROUGH) {
            // The platform draws a line in a colour of its own at the underline's place from the shifted baseline.
            paint.baselineShift += (paint.strikeThruPosition - paint.underlinePosition).roundToInt()
        }
    }
}

/** Mark the text of [run] from [start] with the colours of its lines. It stands on [background]. */
internal fun SpannableStringBuilder.inkLines(run: SceneNode, start: Int, background: Int) {
    if (start < length) setSpan(LineInkSpan(run.lineInks, background != 0), start, length, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
}

/** The text of a label, marked with the colours of its lines. The runs of a paragraph have marks of their own. */
internal fun SceneNode.inked(text: CharSequence): CharSequence =
    if (lineInks == null || children.isNotEmpty()) text
    else SpannableStringBuilder.valueOf(text).also { it.inkLines(this, 0, 0) }

/** Whether a laid out text has more than the marks of [inked], which leave its lines as they are. */
internal val CharSequence.styled: Boolean
    get() = this is Spanned && getSpans(0, length, Any::class.java).any { it !is LineInkSpan }

/** Draw a laid out text over its coloured underlines and below the coloured lines through it. */
internal fun Layout.drawInked(canvas: Canvas) {
    val text = text as? Spanned ?: return draw(canvas)
    val spans = text.getSpans(0, text.length, LineInkSpan::class.java)
    fun draw(pass: Pass) {
        for (span in spans) span.pass = pass
        if (INLINE_ATOMS) text.hidePills(pass != Pass.ALL && pass != Pass.LETTERS)
        draw(canvas)
        for (span in spans) span.pass = Pass.ALL
        if (INLINE_ATOMS) text.hidePills(false)
    }
    val underlined = spans.any { it.ink(Pass.UNDERLINE) != 0 }
    val apart = underlined && spans.any { it.onBackground }
    if (apart) draw(Pass.BACKGROUNDS)
    if (underlined) draw(Pass.UNDERLINE)
    draw(if (apart) Pass.LETTERS else Pass.ALL)
    if (spans.any { it.ink(Pass.THROUGH) != 0 }) draw(Pass.THROUGH)
}

/** The colours of the lines of each run, under the UTF-8 offset where the run ends in the glyphs' source. */
internal fun SceneState.runLineInks(text: SceneNode): TreeMap<Int, LineInks?>? {
    val inks = TreeMap<Int, LineInks?>()
    var end = 0
    fun add(run: SceneNode) {
        end += run.text.encodeToByteArray().size
        inks[end] = run.lineInks
    }
    if (text.children.isEmpty()) add(text) else textRuns(text, accessible = false) { run, _ -> add(run) }
    return inks.takeIf { it.values.any { ink -> ink != null } }
}

/** Draw the lines of one straight piece of text around its letters, which [draw] draws with [paint]. */
internal inline fun Canvas.drawInkedLines(
    inks: LineInks?, left: Float, right: Float, underline: Float, through: Float, thickness: Float, paint: Paint,
    draw: () -> Unit,
) {
    if (inks != null) drawLine(inks.underline, left, underline, right, thickness, paint)
    draw()
    if (inks != null) drawLine(inks.through, left, through, right, thickness, paint)
}

/** [paint] also has the shadow of the text, which falls from its lines too. */
internal fun Canvas.drawLine(color: Int, left: Float, top: Float, right: Float, thickness: Float, paint: Paint) {
    if (color == 0) return
    val letters = paint.color
    paint.color = color
    drawRect(left, top, right, top + thickness, paint)
    paint.color = letters
}

/** Draw the coloured lines of a text on one line, where the platform draws those in the colour of the letters. */
internal inline fun Canvas.drawInkedLine(
    node: SceneNode, x: Float, baseline: Float, width: Float, paint: Paint, draw: () -> Unit,
) = drawInkedLines(
    node.lineInks, x, x + width, baseline + paint.underlinePosition, baseline + paint.strikeThruPosition,
    paint.underlineThickness(), paint, draw,
)

internal fun Paint.underlineThickness() = max(1f, underlineThickness)
