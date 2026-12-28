package exact.android

import android.app.Activity
import android.appwidget.AppWidgetManager
import android.appwidget.AppWidgetProviderInfo
import android.content.ComponentName
import android.content.Intent
import android.content.res.Configuration
import android.graphics.Rect
import android.os.Looper
import android.view.View
import android.view.ViewGroup
import android.widget.EditText
import android.widget.ListView
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.RuntimeEnvironment
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config

private const val WIDGET = 7

@RunWith(RobolectricTestRunner::class)
@Config(sdk = [31, 35], manifest = Config.NONE, qualifiers = "w400dp-h800dp-port-mdpi")
class WidgetConfigureTest {
    private val app = RuntimeEnvironment.getApplication()
    private val provider = ComponentName(app, "exact.android.ExactWidget_61")
    private val opening = Intent().putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, WIDGET)
    private val stored get() = savedChoices(app, "a", WIDGET)

    init {
        val info = AppWidgetProviderInfo().also { it.provider = provider }
        shadowOf(AppWidgetManager.getInstance(app)).addBoundWidget(WIDGET, info)
        write("country.rows", """[{"id":"no","title":"Norway"},{"id":"fr","title":"France"}]""")
        write("city.rows", """[{"id":"oslo","title":"Oslo","within":"no"},{"id":"alesund","title":"Ålesund","description":"North","within":"no"},{"id":"paris","title":"Paris","within":"fr"}]""")
    }

    private fun write(name: String, text: String) = assertTrue(replaceFile(widgetFile(app, name), text))

    private fun open() = Robolectric.buildActivity(WidgetConfigure::class.java, opening).setup()

    private fun <T : View> Activity.find(type: Class<T>): T {
        fun all(view: View): Sequence<View> = sequence {
            yield(view)
            if (view is ViewGroup) for (at in 0 until view.childCount) yieldAll(all(view.getChildAt(at)))
        }
        return type.cast(all(window.decorView).first(type::isInstance))!!
    }

    private val Activity.list get() = find(ListView::class.java)
    private val Activity.search get() = find(EditText::class.java)
    private val Activity.rows get() = List(list.adapter.count) { list.adapter.getItem(it).toString() }

    private fun Activity.pick(row: String) {
        val at = rows.indexOf(row)
        list.performItemClick(null, at, at.toLong())
        shadowOf(Looper.getMainLooper()).idle()
    }

    @Test
    fun thePersonChoosesOneAfterTheOther() {
        val activity = open().get()
        assertEquals(listOf("Norway", "France"), activity.rows)
        activity.pick("Norway")
        assertEquals(listOf("Oslo", "Ålesund\nNorth"), activity.rows)
        activity.pick("Oslo")
        assertEquals(View.GONE, activity.search.visibility)
        assertEquals("the default is chosen", 0, activity.list.checkedItemPosition)
        assertTrue(stored.isEmpty())
        activity.pick("Fahrenheit")
        assertEquals(mapOf("land" to "no", "city" to "oslo", "unit" to "f"), stored)
        assertTrue(activity.isFinishing)
        val result = shadowOf(activity)
        assertEquals(Activity.RESULT_OK, result.resultCode)
        assertEquals(WIDGET, result.resultIntent.getIntExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, 0))
        assertEquals(provider, shadowOf(app).broadcastIntents.last().component)
        // The choice can change later.
        assertEquals(0, open().get().list.checkedItemPosition)
    }

    @Test
    @Suppress("DEPRECATION")
    fun aRowThatIsGoneStaysOnlyInItsCountry() {
        assertTrue(saveChoices(app, "a", WIDGET, mapOf("land" to "no", "city" to "bergen", "unit" to "c")))
        val activity = open().get()
        activity.pick("Norway")
        assertEquals(listOf("City", "Oslo", "Ålesund\nNorth"), activity.rows)
        activity.onBackPressed()
        activity.pick("France")
        assertEquals(listOf("Paris"), activity.rows)
    }

    @Test
    fun anEmptyListSaysSo() {
        write("country.rows", """[{"id":"se","title":"Sweden"}]""")
        val activity = open().get()
        fun says(text: String): Boolean {
            val found = ArrayList<View>()
            activity.window.decorView.findViewsWithText(found, text, View.FIND_VIEWS_WITH_TEXT)
            return found.any { it.visibility == View.VISIBLE }
        }
        assertFalse(says("Nothing found."))
        activity.search.setText("x")
        assertTrue(says("Nothing found."))
        activity.search.setText("")
        assertFalse(says("Nothing found."))
        activity.pick("Sweden")
        assertTrue(activity.rows.isEmpty())
        assertTrue(says("Nothing found."))
    }

    @Test
    fun theSearchStartsWhereTheTitleDoes() {
        val activity = open().get()
        val search = activity.search
        val heading = (search.parent as ViewGroup).getChildAt(0)
        // The field's own background is inset.
        val inset = Rect().also(search.background::getPadding)
        assertEquals(heading.left + heading.paddingLeft, search.left + inset.left)
    }

    @Test
    fun aRotationKeepsTheSearchAndItsRows() {
        val controller = open()
        controller.get().pick("Norway")
        controller.get().search.setText("alesund")
        assertEquals(listOf("Ålesund\nNorth"), controller.get().rows)
        val before = controller.get()
        val wide = Configuration(before.resources.configuration).apply { orientation = Configuration.ORIENTATION_LANDSCAPE }
        controller.configurationChange(wide)
        val after = controller.get()
        assertTrue(before !== after)
        assertEquals("alesund", after.search.text.toString())
        assertEquals(listOf("Ålesund\nNorth"), after.rows)
        after.pick("Ålesund\nNorth")
        after.pick("Celsius")
        assertEquals("alesund", stored["city"])
    }

    @Test
    @Suppress("DEPRECATION")
    fun leavingStoresNothing() {
        val activity = open().get()
        activity.pick("France")
        activity.onBackPressed()
        assertEquals(listOf("Norway", "France"), activity.rows)
        activity.onBackPressed()
        assertTrue(activity.isFinishing)
        assertEquals(Activity.RESULT_CANCELED, shadowOf(activity).resultCode)
        assertEquals(WIDGET, shadowOf(activity).resultIntent.getIntExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, 0))
        assertTrue(stored.isEmpty())
    }

    @Test
    fun aWidgetOfAnotherAppIsRefused() {
        opening.putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, WIDGET + 1)
        val activity = open().get()
        assertTrue(activity.isFinishing)
        assertEquals(Activity.RESULT_CANCELED, shadowOf(activity).resultCode)
    }
}
