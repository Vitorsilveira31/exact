package exact.android

import android.app.Activity
import android.app.AlertDialog
import android.app.DatePickerDialog
import android.app.TimePickerDialog
import android.content.DialogInterface
import android.content.res.Configuration
import android.os.Build
import android.os.Looper
import android.provider.Settings
import android.view.KeyEvent
import android.widget.TextView
import android.widget.TimePicker
import android.window.OnBackInvokedCallback
import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.time.LocalDate
import java.util.Locale
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotSame
import org.junit.Assert.assertNull
import org.junit.Assert.assertSame
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import org.robolectric.Robolectric
import org.robolectric.RobolectricTestRunner
import org.robolectric.Shadows.shadowOf
import org.robolectric.annotation.Config
import org.robolectric.shadows.ShadowDialog
import org.robolectric.util.ReflectionHelpers

/** The buttons and system dialogs of `input type="time"` and `input type="datetime-local"`. */
@RunWith(RobolectricTestRunner::class)
@Config(sdk = [29, 36], manifest = Config.NONE, qualifiers = "en-rUS")
class TimePickerTest {
    private val activity = Robolectric.buildActivity(Activity::class.java).setup().get()
    private val scene = SceneState()
    private val sent = mutableListOf<String>()

    private fun hours(setting: String) {
        Settings.System.putString(activity.contentResolver, Settings.System.TIME_12_24, setting)
        scene.followReader(activity)
    }

    private fun mount(value: String, dated: Boolean, min: Long? = null, max: Long? = null, step: Int = 0): SceneNode {
        val node = SceneNode(7).apply { kind = KIND_BUTTON; flags = FLAG_PRESSABLE; label = "Reminder"; text = value }
        scene.nodes[node.id] = node
        val record = ByteBuffer.allocate(21).order(ByteOrder.LITTLE_ENDIAN)
        record.put(if (dated) 1 else 0).putLong(min ?: Long.MIN_VALUE).putLong(max ?: Long.MIN_VALUE).putInt(step).flip()
        scene.readPicker(node, record, true)
        assertFalse(record.hasRemaining())
        return node
    }

    private fun press() = assertTrue(scene.showPicker(activity, 7, scene.nodes.getValue(7).generation, false, sent::add))

    private inline fun <reified T : AlertDialog> shown(): T {
        shadowOf(Looper.getMainLooper()).idle()
        return ShadowDialog.getShownDialogs().single { it.isShowing } as T
    }

    private fun nothingShown() {
        shadowOf(Looper.getMainLooper()).idle()
        assertTrue(ShadowDialog.getShownDialogs().none { it.isShowing })
        assertNull(scene.activePicker)
    }

    private fun AlertDialog.ok() = assertTrue(getButton(DialogInterface.BUTTON_POSITIVE).performClick())
    private fun TimePickerDialog.clock(): TimePicker = ReflectionHelpers.getField(this, "mTimePicker")
    private fun TimePickerDialog.time() = clock().run { "$hour:$minute" }
    private fun DatePickerDialog.day() = datePicker.run { "$year-${month + 1}-$dayOfMonth" }

    /** Go back as the system does: through the window's dispatcher from API 33, and with the key before. */
    private fun AlertDialog.goBack() {
        if (Build.VERSION.SDK_INT < 33) {
            for (action in intArrayOf(KeyEvent.ACTION_DOWN, KeyEvent.ACTION_UP)) {
                dispatchKeyEvent(KeyEvent(action, KeyEvent.KEYCODE_BACK))
            }
            return
        }
        val views: Any = ReflectionHelpers.callInstanceMethod(window!!.decorView, "getViewRootImpl")
        val dispatcher: Any = ReflectionHelpers.callInstanceMethod(views, "getOnBackInvokedDispatcher")
        ReflectionHelpers.callInstanceMethod<OnBackInvokedCallback>(dispatcher, "getTopCallback").onBackInvoked()
    }

    // The space before AM differs between Unicode releases.
    private fun plain(text: String) = text.replace(' ', ' ')

    // Robolectric has no localized time patterns before API 31.
    @Test
    @Config(sdk = [36])
    fun a_button_follows_the_reader_between_the_12_and_24_hour_clock() {
        hours("12")
        val node = mount("20:05", false)
        assertEquals("8:05 PM", plain(node.text))
        hours("24")
        assertEquals("20:05", node.text)
        assertEquals("Reminder, 20:05", node.label)
        press()
        assertTrue(shown<TimePickerDialog>().clock().is24HourView)
        assertEquals("Jan 9, 2027, 00:30", mount("2027-01-09T00:30", true).text)
        hours("12")
        assertEquals("Jan 9, 2027, 12:30 AM", plain(scene.nodes.getValue(7).text))
        assertEquals("—", mount("2027-01-09", true).text)
    }

    @Test
    @Config(sdk = [36])
    fun a_button_follows_the_language_of_the_reader() {
        val before = Locale.getDefault()
        try {
            hours("24")
            val time = mount("2027-01-09T20:05", true)
            val date = SceneNode(8).apply { kind = KIND_BUTTON; label = "Due"; text = "2027-01-09" }
            scene.nodes[date.id] = date
            val bounds = ByteBuffer.allocate(8).putInt(Int.MIN_VALUE).putInt(Int.MIN_VALUE).flip() as ByteBuffer
            scene.readPicker(date, bounds, false)
            assertEquals("Due, Jan 9, 2027", date.label)
            assertFalse(scene.followReader(activity))
            Locale.setDefault(Locale.GERMANY)
            assertTrue(scene.followReader(activity))
            assertEquals("Due, 09.01.2027", date.label)
            assertEquals("Reminder, 9. Jan. 2027, 20:05", time.label)
        } finally {
            Locale.setDefault(before)
        }
    }

    @Test
    fun a_time_is_sent_once_at_the_nearest_allowed_minute() {
        hours("12")
        mount("08:30", false, 8 * 60, 18 * 60, 15)
        press()
        val dialog = shown<TimePickerDialog>()
        assertEquals("8:30", dialog.time())
        assertFalse(dialog.clock().is24HourView)
        dialog.updateTime(17, 50)
        dialog.ok()
        nothingShown()
        assertEquals(listOf("17:45"), sent)
        press()
        shown<TimePickerDialog>().onBackPressed()
        nothingShown()
        assertEquals(listOf("17:45"), sent)
    }

    @Test
    @Config(sdk = [36])
    fun both_dialogs_follow_the_field_language_on_an_english_phone() {
        mount("2026-12-24T13:30", true).language = "ar"
        press()
        val calendar = shown<DatePickerDialog>()
        assertEquals("ar", calendar.context.resources.configuration.locales[0].language)
        val header = activity.resources.getIdentifier("date_picker_header_date", "id", "android")
        val date = calendar.findViewById<TextView>(header)!!.text.toString()
        assertTrue(date, date.contains("ديسمبر"))
        calendar.ok()
        val clock = shown<TimePickerDialog>()
        assertEquals("ar", clock.context.resources.configuration.locales[0].language)
        assertEquals("en", activity.resources.configuration.locales[0].language)
        clock.ok()
        assertEquals(listOf("2026-12-24T13:30"), sent)
    }

    @Test
    fun a_date_with_a_time_is_sent_after_both_dialogs() {
        val eighth = LocalDate.of(2027, 1, 8).toEpochDay() * 1440
        mount("", true, eighth + 1410, eighth + 1500)
        press()
        val first = shown<DatePickerDialog>()
        assertEquals("2027-1-${if (LocalDate.now().isBefore(LocalDate.of(2027, 1, 9))) 8 else 9}", first.day())
        first.updateDate(2027, 0, 9)
        first.ok()
        val clock = shown<TimePickerDialog>()
        clock.goBack()
        val again = shown<DatePickerDialog>()
        assertEquals("2027-1-9", again.day())
        again.ok()
        assertEquals(emptyList<String>(), sent)
        shown<TimePickerDialog>().run {
            updateTime(4, 0)
            ok()
        }
        nothingShown()
        assertEquals(listOf("2027-01-09T01:00"), sent)
    }

    @Test
    fun an_open_dialog_takes_the_layout_of_a_turned_phone_and_keeps_its_time() {
        fun turn(orientation: Int) {
            activity.resources.configuration.orientation = orientation
            scene.turnPicker(activity)
        }
        hours("24")
        mount("2027-01-09T00:30", true)
        press()
        val upright = shown<DatePickerDialog>()
        scene.turnPicker(activity)
        assertSame(upright, shown<DatePickerDialog>())
        upright.updateDate(2027, 0, 12)
        turn(Configuration.ORIENTATION_LANDSCAPE)
        val sideways = shown<DatePickerDialog>()
        assertNotSame(upright, sideways)
        assertEquals("2027-1-12", sideways.day())
        sideways.ok()
        shown<TimePickerDialog>().updateTime(4, 5)
        turn(Configuration.ORIENTATION_PORTRAIT)
        assertEquals("4:5", shown<TimePickerDialog>().time())
        shown<TimePickerDialog>().goBack()
        assertEquals("2027-1-12", shown<DatePickerDialog>().day())
        shown<DatePickerDialog>().ok()
        shown<TimePickerDialog>().updateTime(4, 5)
        turn(Configuration.ORIENTATION_LANDSCAPE)
        shown<TimePickerDialog>().ok()
        nothingShown()
        assertEquals(listOf("2027-01-12T04:05"), sent)
        turn(Configuration.ORIENTATION_PORTRAIT)
        nothingShown()
    }

    @Test
    fun cancel_or_a_new_value_closes_the_second_dialog_and_sends_nothing() {
        mount("2027-01-09T00:30", true)
        for (close in listOf<(TimePickerDialog) -> Unit>(
            { it.getButton(DialogInterface.BUTTON_NEGATIVE).performClick() },
            { it.cancel() },
            { mount("2027-01-10T00:30", true); scene.reconcilePicker() },
        )) {
            press()
            shown<DatePickerDialog>().ok()
            val clock = shown<TimePickerDialog>()
            assertEquals("0:30", clock.time())
            close(clock)
            nothingShown()
        }
        assertEquals(emptyList<String>(), sent)
    }
}
