package exact.android

import android.app.Activity
import android.text.Spanned
import android.text.style.LocaleSpan
import android.view.View
import android.view.ViewGroup
import android.view.accessibility.AccessibilityEvent
import android.view.accessibility.AccessibilityManager
import android.view.accessibility.AccessibilityNodeInfo
import exact.android.images.ImageStore
import java.nio.ByteBuffer
import java.nio.ByteOrder
import org.junit.After
import org.junit.Assert.assertEquals
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.util.ReflectionHelpers

/** What a screen reader gets of an element beside its name. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "w400dp-h800dp-mdpi")
class DescriptionTest {
    private val controller = Robolectric.buildActivity(Activity::class.java).setup()
    private val activity = controller.get()
    private val scene = SceneState()
    private val images = ImageStore(activity, activity.assets, HttpTransport({ error("No HTTP") }, false), { it }) {}
    private val page = FieldScrollLayout(activity)
    private val canvas = ExactCanvasView(
        activity, scene, TextMeasurer(1f), images, ExactVectorRenderer(activity.assets), ExactThemeState(),
        { _, _, _ -> }, { _, _ -> }, { _, _, _, _, _ -> }, {},
    )
    private val fields = ExactFieldHost(
        activity, activity.packageName, page, scene, canvas, onDispatchText = { _, _, _, _, _, _ -> },
        onDispatchEnd = { _, _, _, _, _, _ -> }, onDispatchFocus = { _, _, _, _ -> },
    )

    init {
        scene.roots = intArrayOf(1)
        node(1, 0, KIND_BOX).height = 700f
        page.addView(canvas)
        activity.setContentView(page)
        controller.windowFocusChanged(true)
    }

    @After fun finish() {
        images.shutdown()
        controller.pause().stop().destroy()
    }

    private fun node(id: Int, parent: Int, kind: Int, change: SceneNode.() -> Unit = {}) = SceneNode(id).apply {
        parentId = parent
        this.kind = kind
        width = 400f
        height = 40f
        y = 50f * (id - 2).coerceAtLeast(0)
        change()
        scene.nodes[id] = this
        scene.nodes[parent]?.let { it.children += id }
    }

    private fun update() {
        scene.revision++
        scene.axTopologyChanged = true
        canvas.onSceneUpdated()
        fields.sync(darkMode = false)
        shadowOf(activity.mainLooper).idle()
    }

    private fun info(id: Int): AccessibilityNodeInfo =
        checkNotNull(canvas.accessibilityNodeProvider.createAccessibilityNodeInfo(id))

    @Test
    fun aDescriptionLeavesTheNameAndTheHintOfAControlAlone() {
        val button = node(2, 1, KIND_BUTTON) { label = "Subscribe"; flags = FLAG_PRESSABLE }
        val field = node(3, 1, KIND_FIELD) { label = "Your name"; placeholder = "Name" }
        scene.editableIds.add(3)
        for (words in listOf("Free Sent daily", "Free Sent weekly", "")) {
            button.description = words
            field.description = words
            update()
            val input = fields.bindings.getValue(3).view.createAccessibilityNodeInfo()
            for (info in listOf(info(2), input)) assertEquals(words, info.tooltipText?.toString().orEmpty())
            assertEquals("Subscribe", info(2).contentDescription.toString())
            assertEquals("Your name", input.contentDescription.toString())
            assertEquals("Name", input.hintText.toString())
        }
        button.description = "Free"
        button.reset(2)
        assertEquals("", button.description)
    }

    @Test
    fun aDescriptionIsReadFromTheSceneAndLeavesTheNextRecord() {
        val button = node(2, 1, KIND_BUTTON)
        val words = "Größe".toByteArray()
        val next = 0x26.toByte()
        val sent = ByteBuffer.allocate(64).order(ByteOrder.LITTLE_ENDIAN)
        sent.put(0x2c).putInt(words.size).put(words).put(next).flip()
        scene.readDescription(button, sent)
        assertEquals("Größe", button.description)
        assertEquals(next, sent.get(sent.position()))
        scene.readDescription(button, sent)
        assertEquals("", button.description)
        assertEquals(next, sent.get())
    }

    @Test
    fun aFieldTellsThatItsDescriptionChanged() {
        val manager = activity.getSystemService(AccessibilityManager::class.java)
        shadowOf(manager).setEnabled(true)
        val field = node(2, 1, KIND_FIELD) { label = "Email"; description = "Required" }
        scene.editableIds.add(2)
        update()
        fun told(): Int {
            val before = shadowOf(manager).sentAccessibilityEvents.size
            update()
            return shadowOf(manager).sentAccessibilityEvents.drop(before).count {
                it.className == "android.widget.EditText" && it.eventType == AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED
            }
        }
        assertEquals(0, told())
        field.description = "Needs an @"
        assertEquals(1, told())
        assertEquals(0, told())
        field.language = "de"
        assertEquals(1, told())
        field.description = ""
        assertEquals(1, told())
    }

    /** The words come from the platform's own controls, which the stubs of the JVM tests only imitate. */
    @Test
    @Config(sdk = [36])
    fun aStateHasThePlatformsWords() {
        val control = node(2, 1, KIND_BUTTON) { label = "One"; flags = FLAG_PRESSABLE }
        val words = listOf(ROLE_CHECKBOX, ROLE_SWITCH, ROLE_RADIO).associateWith { role ->
            control.role = role
            listOf(0, FLAG_AX_CHECKED).map {
                control.flags = FLAG_PRESSABLE or it
                update()
                info(2).stateDescription?.toString()
            }
        }
        assertEquals(
            mapOf(
                ROLE_CHECKBOX to listOf("not checked", "checked"),
                ROLE_SWITCH to listOf("OFF", "ON"),
                ROLE_RADIO to listOf("not selected", "selected"),
            ),
            words,
        )
    }

    /** The parts of a text that have a language, which TalkBack reads with its voice. */
    private fun voices(words: CharSequence?): Map<String, String> {
        val text = words as? Spanned ?: return emptyMap()
        return text.getSpans(0, text.length, LocaleSpan::class.java).associate {
            text.substring(text.getSpanStart(it), text.getSpanEnd(it)) to checkNotNull(it.locale).toLanguageTag()
        }
    }

    @Test
    fun liveEventsKeepTheLanguageOfEachRun() = checkLiveEvent(scoped = false)

    @Test
    fun scopedLiveEventsKeepTheLanguageOfEachRun() = checkLiveEvent(scoped = true)

    private fun checkLiveEvent(scoped: Boolean) {
        shadowOf(activity.getSystemService(AccessibilityManager::class.java)).setEnabled(true)
        // Robolectric keeps the window hidden, which suspends announcements.
        ReflectionHelpers.callInstanceMethod<Unit>(
            ReflectionHelpers.callInstanceMethod<Any>(canvas.rootView, "getViewRootImpl"),
            "handleAppVisibility", ReflectionHelpers.ClassParameter.from(Boolean::class.javaPrimitiveType, true),
        )
        val said = mutableListOf<CharSequence>()
        page.accessibilityDelegate = object : View.AccessibilityDelegate() {
            override fun onRequestSendAccessibilityEvent(host: ViewGroup, child: View, event: AccessibilityEvent): Boolean {
                if (event.eventType == AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED) said.addAll(event.text)
                return true
            }
        }
        node(2, 1, KIND_TEXT)
        val region = scene.nodes.getValue(if (scoped) 1 else 2)
        region.flags = FLAG_AX_LIVE_POLITE
        if (scoped) node(6, 1, KIND_TEXT) { text = "Muted"; flags = FLAG_AX_LIVE_OFF }
        val start = node(3, 2, KIND_TEXT) { text = "Read "; language = "en" }
        val city = node(4, 2, KIND_TEXT) { text = "東京"; language = "ja" }
        val end = node(5, 2, KIND_TEXT) { text = " aloud."; language = "en" }
        update()
        said.clear()
        city.text = "大阪"
        update()
        assertEquals(listOf("Read 大阪 aloud."), said.map { it.toString() })
        val expected = mapOf("Read " to "en", "大阪" to "ja", " aloud." to "en")
        assertEquals(expected, voices(said.single()))
        if (scoped) assertEquals(expected, voices(info(CanvasAccessibility.scopedLiveVirtualId(region.id)).text))

        said.clear()
        for (run in listOf(start, city, end)) run.language = ""
        city.text = "this"
        update()
        assertEquals("Read this aloud.", said.single().toString())
        assertEquals(emptyMap<String, String>(), voices(said.single()))
    }

    @Test
    fun aTextIsSpokenInItsLanguageUntilTheRowGetsAnother() {
        val plain = node(2, 1, KIND_TEXT) { text = "Read 東京 aloud."; language = "en" }
        val sentence = node(3, 1, KIND_TEXT)
        node(4, 3, KIND_TEXT) { text = "Read "; language = "en" }
        node(5, 3, KIND_TEXT) { text = "東京"; language = "ja" }
        val end = node(6, 3, KIND_TEXT) { text = " aloud." }
        update()
        assertEquals(mapOf("Read 東京 aloud." to "en"), voices(info(2).text))
        assertEquals(mapOf("Read " to "en", "東京" to "ja"), voices(info(sentence.id).text))
        assertEquals("Read 東京 aloud.", info(sentence.id).text.toString())

        end.language = "fr-CA"
        for ((language, voice) in listOf("ko" to mapOf("Read 東京 aloud." to "ko"), "" to emptyMap())) {
            plain.language = language
            update()
            assertEquals(voice, voices(info(2).text))
            assertEquals("Read 東京 aloud.", info(2).text.toString())
        }
        assertEquals("fr-CA", voices(info(sentence.id).text)[" aloud."])

        plain.language = "ja"
        plain.reset(2)
        plain.apply { parentId = 1; kind = KIND_TEXT; width = 400f; height = 40f; text = "Next" }
        update()
        assertEquals(emptyMap<String, String>(), voices(info(2).text))
    }

    @Test
    fun aNameAndADescriptionAreSpokenInTheirLanguages() {
        val composed = node(2, 1, KIND_BUTTON) { flags = FLAG_PRESSABLE; language = "en" }
        node(3, 2, KIND_TEXT) { text = "Open"; language = "en"; y = 0f; width = 100f }
        val city = node(4, 2, KIND_TEXT) { text = "東京"; language = "ja"; y = 0f; x = 100f; width = 100f }
        val named = node(5, 1, KIND_BUTTON) { label = "Tokio"; flags = FLAG_PRESSABLE; language = "de"; description = "Eine Stadt" }
        node(6, 1, KIND_FIELD) { label = "Stadt"; language = "de"; description = "Pflichtfeld" }
        scene.editableIds.add(6)
        update()
        fun name(info: AccessibilityNodeInfo) = info.contentDescription ?: info.text
        assertEquals("Open 東京", name(info(composed.id)).toString())
        assertEquals(mapOf("Open" to "en", "東京" to "ja"), voices(name(info(composed.id))))
        assertEquals("Tokio", name(info(named.id)).toString())
        val input = fields.bindings.getValue(6).view.createAccessibilityNodeInfo()
        assertEquals("Stadt", input.contentDescription.toString())
        for ((info, name, description) in listOf(Triple(info(named.id), "Tokio", "Eine Stadt"), Triple(input, "Stadt", "Pflichtfeld"))) {
            assertEquals(mapOf(name to "de"), voices(info.contentDescription))
            assertEquals(mapOf(description to "de"), voices(info.tooltipText))
        }

        city.language = "zh-Hans"
        named.language = ""
        update()
        assertEquals(mapOf("Open" to "en", "東京" to "zh-Hans"), voices(name(info(composed.id))))
        assertEquals(emptyMap<String, String>(), voices(info(named.id).contentDescription))
        assertEquals(emptyMap<String, String>(), voices(info(named.id).tooltipText))
    }
}
