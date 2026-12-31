package dev.exact.c23

import android.graphics.Bitmap
import android.graphics.Canvas
import android.view.ContextThemeWrapper
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup
import android.view.inputmethod.EditorInfo
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ScrollView
import capture.SurfaceCapture
import exact.android.ExactModuleContext
import exact.android.ExactNativeEvents
import exact.local.item_code.normalize
import exact.local.item_entry.exactModule
import kotlin.coroutines.Continuation
import kotlin.coroutines.EmptyCoroutineContext
import kotlin.coroutines.startCoroutine
import org.json.JSONObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.annotation.Config
import org.robolectric.annotation.GraphicsMode

/** Compare only the item entry and its submission against the original Android modules. */
@RunWith(RobolectricTestRunner::class)
@Config(manifest = Config.NONE, sdk = [35], qualifiers = SurfaceCapture.QUALIFIERS)
@GraphicsMode(GraphicsMode.Mode.NATIVE)
class ShopEntry {
    @Test fun itemEntry() {
        SurfaceCapture.prepareGestures()
        val activity = Robolectric.buildActivity(Main::class.java)
        val main = activity.get()
        main.connections = Main.Connections { error("Unexpected HTTP request") }
        main.sockets = Streams.Factory { error("Unexpected socket") }
        activity.setup()
        val theme = ContextThemeWrapper(main, android.R.style.Theme_DeviceDefault_Light_NoActionBar)
        val context = ExactModuleContext(androidContext = theme)
        val entered = mutableListOf<String>()
        val events = ExactNativeEvents({ kind, payload ->
            assertEquals(ExactNativeEvents.WIRE_MESSAGE, kind)
            val event = JSONObject(payload)
            assertEquals("entered", event.getString("exact:event"))
            entered.add(event.getJSONArray("args").getString(0))
        }, { _, _, _ -> })
        val module = exactModule(context)
        val item = module.views.getValue("item-entry").create(module, mapOf("prompt" to "Enter item code"), events)
        try {
            val content = main.findViewById<ViewGroup>(android.R.id.content)
            val page = content.getChildAt(0) as ScrollView
            SurfaceCapture.layout(page)
            Widgets.tap(page, "tab-search")
            val original = item.view as LinearLayout
            // Both fields must be attached for Android to draw them in the same window state.
            val width = SurfaceCapture.WIDTH - 2 * 16
            content.addView(original, width, 44)
            val actual = checkNotNull(ShopFixture.entry(page))
            fun compare(state: String): Bitmap {
                Widgets.frames(2)
                SurfaceCapture.layout(page)
                Widgets.resize(original, width, 44)
                assertTrue(actual.isShown && original.isShown)
                val expected = bitmap(original)
                assertTrue(state, expected.sameAs(bitmap(actual)))
                return expected
            }
            val empty = compare("empty item code")
            val field = original.getChildAt(0) as EditText
            assertEquals(field.inputType, actual.field.inputType)
            assertEquals(field.imeOptions, actual.field.imeOptions)
            assertEquals(field.hint.toString(), actual.field.hint.toString())
            fun checkSubmission(raw: String) {
                assertEquals(raw, entered.single())
                val read: suspend () -> String = { normalize(context, entered.single()) }
                var result: String? = null
                read.startCoroutine(Continuation(EmptyCoroutineContext) { result = it.getOrThrow() })
                assertEquals(checkNotNull(result), Widgets.label(page, "search-input"))
                entered.clear()
            }
            val code = "  jkt-12  "
            field.setText(code)
            actual.field.setText(code)
            assertFalse(empty.sameAs(compare("typed item code")))
            assertTrue(entered.isEmpty())
            assertEquals("", Widgets.label(page, "search-input"))
            field.onEditorAction(EditorInfo.IME_ACTION_SEARCH)
            actual.field.onEditorAction(EditorInfo.IME_ACTION_SEARCH)
            checkSubmission(code)

            // The Contract hides item-entry while a search query is present.
            assertFalse(actual.isShown)
            page.findViewWithTag<EditText>("search-input").setText("")
            SurfaceCapture.layout(page)
            assertTrue(actual.isShown)
            val mixed = "  café-ß-42  "
            field.setText(mixed)
            actual.field.setText(mixed)
            assertTrue(entered.isEmpty())
            assertEquals("", Widgets.label(page, "search-input"))
            assertTrue(original.getChildAt(1).performClick())
            assertTrue(actual.getChildAt(1).performClick())
            checkSubmission(mixed)

            page.findViewWithTag<EditText>("search-input").setText("")
            SurfaceCapture.layout(page)
            assertTrue(actual.isShown)
            // Kotlin trims the boundary separators but preserves U+FEFF.
            val separated = "\u001c\ufefféa\u00a0\u202f\u001f"
            field.setText(separated)
            actual.field.setText(separated)
            for (action in listOf(KeyEvent.ACTION_DOWN, KeyEvent.ACTION_UP)) {
                assertTrue(field.dispatchKeyEvent(KeyEvent(action, KeyEvent.KEYCODE_ENTER)))
                assertTrue(actual.field.dispatchKeyEvent(KeyEvent(action, KeyEvent.KEYCODE_ENTER)))
                if (action == KeyEvent.ACTION_DOWN) {
                    assertTrue(entered.isEmpty())
                    assertEquals("", Widgets.label(page, "search-input"))
                }
            }
            checkSubmission(separated)
        } finally {
            item.destroy()
            context.close()
            activity.pause().stop().destroy()
        }
    }

    private fun bitmap(view: View): Bitmap =
        Bitmap.createBitmap(view.width, view.height, Bitmap.Config.ARGB_8888).also { view.draw(Canvas(it)) }
}
