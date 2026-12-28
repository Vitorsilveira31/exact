package exact.android

import android.app.Activity
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Typeface
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.text.StaticLayout
import android.text.TextPaint
import android.text.style.LocaleSpan
import android.widget.FrameLayout
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.Locale
import kotlin.math.ceil
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "en-rUS-xhdpi")
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class LanguageTest {
    private val measurer = PlanTextMeasurer(2f, null, null)

    private fun label(language: String) = SceneNode(1).apply {
        kind = KIND_TEXT
        text = "骨"
        fontSize = 40f
        this.language = language
    }

    private fun picture(paint: TextPaint): Bitmap = Bitmap.createBitmap(100, 120, Bitmap.Config.ARGB_8888).also {
        Canvas(it).drawText("骨", 5f, 90f, paint)
    }

    /** A paint that Android alone set up. */
    private fun native(language: String) = TextPaint(TextPaint.ANTI_ALIAS_FLAG).apply {
        textSize = 80f
        typeface = Typeface.create(Typeface.SANS_SERIF, 400, false)
        color = Color.BLACK
        if (language.isNotEmpty()) textLocale = Locale.forLanguageTag(language)
    }

    /** The same label is reused, and only its language changes. */
    @Test
    fun aLabelHasTheGlyphsThatAndroidPicksForItsLanguage() {
        val label = label("ja")
        val neighbour = measurer.drawPaintFor(label("ko"), Color.BLACK)
        for (language in listOf("ja", "zh-Hans", "", "ja")) {
            label.language = language
            val drawn = picture(measurer.drawPaintFor(label, Color.BLACK))
            assertTrue(language, drawn.sameAs(picture(native(language))))
        }
        assertFalse("the two languages share a glyph", picture(native("ja")).sameAs(picture(native("zh-Hans"))))
        assertEquals("ko", neighbour.textLocale.toLanguageTag())
        label.reset(2)
        assertEquals("", label.language)
    }

    /** An editor is reused, and only its language changes. */
    @Test
    fun aFieldHasTheGlyphsOfALabelInItsLanguage() {
        val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
        val page = FrameLayout(activity)
        activity.setContentView(page)
        val scene = SceneState()
        val nodes = listOf(1 to 0, 2 to FLAG_FIELD_MULTILINE).map { (id, what) ->
            SceneNode(id).apply {
                kind = KIND_FIELD
                flags = FLAG_EDITABLE or what
                width = 200f
                height = 60f
                fontSize = 40f
                text = "骨と骨"
                scene.nodes[id] = this
                scene.editableIds.add(id)
            }
        }
        scene.roots = intArrayOf(1, 2)
        val fields = ExactFieldHost(
            activity, activity.packageName, page, scene, null,
            onDispatchText = { _, _, _, _, _, _ -> }, onDispatchEnd = { _, _, _, _, _, _ -> },
            onDispatchFocus = { _, _, _, _ -> },
        )
        fields.sync(darkMode = false)
        val edits = nodes.map { fields.bindings.getValue(it.id).view }
        edits.forEach { it.setSelection(1, 2) }
        for (language in listOf("ja", "zh-Hans", "", "ja")) {
            nodes.forEach { it.language = language }
            fields.sync(darkMode = false)
            val label = picture(measurer.drawPaintFor(label(language), Color.BLACK))
            for (edit in edits) {
                val paint = TextPaint(edit.paint).apply { color = Color.BLACK }
                assertTrue(language, picture(paint).sameAs(label))
                assertEquals("骨と骨", edit.text.toString())
                assertEquals(1 to 2, edit.selectionStart to edit.selectionEnd)
            }
        }
    }

    @Test
    fun runsOfAParagraphKeepTheirOwnLanguages() {
        val scene = SceneState()
        val paragraph = SceneNode(1).apply { kind = KIND_TEXT; fontSize = 40f; children = intArrayOf(2, 3) }
        for ((id, language) in listOf(2 to "ja", 3 to "zh-Hans")) {
            scene.nodes[id] = label(language).apply { reset(id); kind = KIND_TEXT; text = "骨"; fontSize = 40f; this.language = language }
        }
        val primitives = CanvasPrimitives(2f, measurer, ExactVectorRenderer(RuntimeEnvironment.getApplication().assets), ExactThemeState())
        val drawn = Bitmap.createBitmap(200, 120, Bitmap.Config.ARGB_8888)
        primitives.drawParagraph(Canvas(drawn), scene, paragraph, 200f, Color.BLACK)
        val baseline = checkNotNull(paragraph.cachedLayout).getLineBaseline(0).toFloat()
        val expected = Bitmap.createBitmap(200, 120, Bitmap.Config.ARGB_8888)
        Canvas(expected).apply {
            drawText("骨", 0f, baseline, native("ja"))
            drawText("骨", native("ja").measureText("骨"), baseline, native("zh-Hans"))
        }
        assertTrue(drawn.sameAs(expected))
    }

    private fun run(end: Int, language: String): ByteArray =
        ByteBuffer.allocate(29).order(ByteOrder.LITTLE_ENDIAN).putInt(end).putFloat(40f)
            .putShort(400).putShort(0).put(0).put(0).putFloat(0f).put(bytes(language)).array()

    private fun bytes(language: String) = language.toByteArray().copyOf(11)

    private fun width(text: String, offer: Float, runs: ByteArray?): Float = FloatArray(3).also {
        measurer.measureRuns(text, 40f, 400, 0, false, 0f, 0f, false, offer, 0, it, runs)
    }[0]

    @Test
    fun aTextIsMeasuredInItsLanguage() {
        for (language in listOf("ja", "zh-Hans", "ja")) {
            val width = ceil(native(language).measureText("骨と骨")) / 2f
            for (runs in listOf(bytes(language), run(3, language))) {
                assertEquals(language, width, width("骨と骨", Float.POSITIVE_INFINITY, runs), 0f)
            }
            assertEquals(language, measurer.inLanguage(language).paintFor(40f, 400, 0, false, false, 0f).textLocale.toLanguageTag())
        }
        assertEquals(Locale.getDefault(), measurer.paintFor(40f, 400, 0, false, false, 0f).textLocale)
    }

    @Test
    fun aRunOfAMarkdownTextIsDrawnInTheLanguageOfTheText() {
        val run = ByteBuffer.allocate(28).order(ByteOrder.LITTLE_ENDIAN).putInt(1).putFloat(40f).putInt(400)
        val node = SceneNode(1).also { it.language = "ja" }
        run.rewind()
        assertEquals(Locale.JAPANESE, TextRun(run).paint(node, measurer, Color.BLACK).textLocale)
    }

    /** Japanese lines can begin with a small kana. Lines without a language cannot. */
    @Test
    fun theLongestWordFollowsTheLanguageOfEachRun() {
        val word = "キャッチ"
        fun lines(widthPx: Int, vararg languages: String): List<String> {
            val text = SpannableStringBuilder()
            for (language in languages) {
                val locale = if (language.isEmpty()) Locale.getDefault() else Locale.forLanguageTag(language)
                text.append(word, LocaleSpan(locale), Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
            }
            val layout = StaticLayout.Builder.obtain(text, 0, text.length, native(""), widthPx).build()
            return List(layout.lineCount) { text.substring(layout.getLineStart(it), layout.getLineEnd(it)) }
        }
        val split = listOf("キ", "ャ", "ッ", "チ")
        val whole = listOf("キャッ", "チ")
        for ((languages, breaks) in listOf(
            listOf("ja") to split,
            listOf("") to whole,
            listOf("ja", "") to split + whole,
            listOf("", "ja") to whole + split,
        )) {
            val name = languages.toString()
            val text = word.repeat(languages.size)
            val runs = languages.mapIndexed { at, language -> run((at + 1) * word.length, language) }
            val longest = breaks.maxOf { ceil(native("ja").measureText(it)) }
            assertEquals(name, longest / 2f, width(text, -0f, runs.reduce(ByteArray::plus)), 0f)
            if (languages.size == 1) assertEquals(name, longest / 2f, width(text, -0f, bytes(languages[0])), 0f)
            // Android puts no other word on a line of that width.
            if (languages.size == 1) assertEquals(name, breaks, lines(longest.toInt(), languages[0]))
        }
    }
}
