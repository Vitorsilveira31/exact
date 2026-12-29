package exact.android

import android.icu.text.BreakIterator
import android.os.LocaleList
import android.text.Spannable
import android.text.SpannableString
import android.text.Spanned
import android.text.TextPaint
import android.text.style.LocaleSpan
import android.widget.EditText
import java.nio.ByteBuffer
import java.util.Locale
import java.util.concurrent.ConcurrentHashMap

internal const val TEXT_LANGUAGE = true

open class LanguageNode : AtomNode() {
    /** The tag of the nearest `lang`, or an empty string for the system's choice. */
    var language: String = ""
}

/** Read what follows the style of a text. Bit 5 of the alignment announces it. */
internal fun SceneNode.readLanguage(buf: ByteBuffer, scene: SceneState) {
    language = if (textAlign and 0x20 != 0) scene.readUtf8(buf) else ""
    textAlign = textAlign and 0x1F
}

private fun Spannable.speak(language: String, start: Int, end: Int) {
    if (language.isEmpty() || start == end) return
    setSpan(LocaleSpan(Locale.forLanguageTag(language)), start, end, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
}

/** Give the text in an editor the glyphs of a label in the same language. */
internal fun EditText.speak(language: String) {
    val locales = if (language.isEmpty()) LocaleList.getDefault() else LocaleList(Locale.forLanguageTag(language))
    if (textLocales != locales) textLocales = locales
}

/** The words of a node with its language, which chooses the voice of TalkBack. */
internal fun SceneNode.spoken(words: CharSequence): CharSequence =
    if (language.isEmpty()) words else SpannableString(words).also { it.speak(language, 0, it.length) }

/** Words from several nodes, each part in the language of its node. */
private class SpokenParts {
    val words = StringBuilder()
    private val parts = ArrayList<Triple<String, Int, Int>>()

    /** The words from [start] are those of [node]. */
    fun end(node: SceneNode, start: Int) {
        if (node.language.isNotEmpty()) parts.add(Triple(node.language, start, words.length))
    }

    fun text(): CharSequence = if (parts.isEmpty()) words.toString() else SpannableString(words).also {
        for ((language, start, end) in parts) it.speak(language, start, end)
    }
}

/** A text with the language of each of its runs. */
internal fun SceneState.spokenText(node: SceneNode): CharSequence {
    if (!INLINE_PARAGRAPHS || node.children.isEmpty()) return node.spoken(node.text)
    val parts = SpokenParts()
    textRuns(node, accessible = true) { run, _ ->
        parts.words.append(run.text)
        parts.end(run, parts.words.length - run.text.length)
    }
    return parts.text()
}

/** The name that the texts in a node give it, each in its own language. */
internal fun SceneState.spokenName(
    node: SceneNode, skipNestedLive: Boolean, transformFor: (Int) -> GestureController.TransformState?,
): CharSequence {
    val parts = SpokenParts()
    descendantText(node, parts.words, skipNestedLive, name = true, transformFor, parts::end)
    return parts.text()
}

/** Resolve the runs at delivery so a queued announcement uses the current languages. */
internal fun SceneState.spokenLiveText(
    node: SceneNode, text: String, transformFor: (Int) -> GestureController.TransformState?,
): CharSequence {
    if (node.children.isEmpty()) return node.spoken(text)
    val parts = SpokenParts()
    descendantText(node, parts.words, skipNestedLive = true, transformFor = transformFor, said = parts::end)
    return if (parts.words.isEmpty()) node.spoken(text) else parts.text().trim()
}

/** Gives the texts of each language a measurer, whose paints have the locale of that language. */
abstract class LanguageMeasurer {
    private var locale: Locale? = null
    private var breaks = HashMap<Locale, Breaks>()

    // The owner thread measures and the UI thread draws.
    private val languages = ConcurrentHashMap<String, TextMeasurer>()

    private class Breaks(locale: Locale) {
        val iterator: BreakIterator = BreakIterator.getLineInstance(locale)
        var text: CharSequence? = null
    }

    internal fun speak(paint: TextPaint) {
        locale?.let { paint.textLocale = it }
    }

    internal fun inLanguage(tag: String): TextMeasurer {
        val own = this as TextMeasurer
        if (tag.isEmpty() || locale != null) return own
        return languages.getOrPut(tag) {
            TextMeasurer(own.density, own.fonts, own.tier2Shaper).also {
                (it as LanguageMeasurer).locale = Locale.forLanguageTag(tag)
                (it as LanguageMeasurer).breaks = breaks
            }
        }
    }

    /**
     * Where [text] may break next after [from], or [BreakIterator.DONE]. As in StaticLayout, the
     * language of each run decides about the breaks inside the run and at its end.
     */
    internal fun breakAfter(text: CharSequence, paint: TextPaint, from: Int): Int {
        var at = from
        while (at < text.length) {
            val end = text.nextInlineChange(at)
            val locale = (text.inlinePaintAt(at) ?: paint).textLocale
            val rules = breaks.getOrPut(locale) { Breaks(locale) }
            if (rules.text !== text) {
                rules.iterator.setText(text)
                rules.text = text
            }
            val next = rules.iterator.following(at)
            if (next != BreakIterator.DONE && next <= end) return next
            at = end
        }
        return BreakIterator.DONE
    }
}
