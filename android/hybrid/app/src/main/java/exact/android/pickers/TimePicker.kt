package exact.android

import android.app.Dialog
import android.app.TimePickerDialog
import android.content.Context
import android.os.Build
import android.text.format.DateFormat
import android.window.OnBackInvokedDispatcher
import java.nio.ByteBuffer
import java.time.DateTimeException
import java.time.LocalDate
import java.time.LocalDateTime
import java.time.LocalTime
import java.time.ZoneOffset
import java.time.format.DateTimeFormatter
import java.time.format.FormatStyle
import java.util.Locale
import kotlin.math.abs

internal const val TIME_PICKERS = true

private const val DAY = 1440L
private val YEARS = LocalDate.of(1, 1, 1).toEpochDay() * DAY until LocalDate.of(10000, 1, 1).toEpochDay() * DAY

private fun day(minute: Long): LocalDate = LocalDate.ofEpochDay(Math.floorDiv(minute, DAY))

internal fun readTime(node: SceneNode, buf: ByteBuffer): Picker {
    val dated = buf.get() != 0.toByte()
    fun bound() = buf.long.takeUnless { it == Long.MIN_VALUE }
    return TimeValue(node.text, dated, bound(), bound(), buf.int)
}

/**
 * A wall time, or a date with one. Its bounds are minutes since midnight or since 1970-01-01T00:00,
 * and its step is in minutes, or 0.
 */
internal data class TimeValue(
    val raw: String, val dated: Boolean, val min: Long?, val max: Long?, val step: Int,
) : Picker {
    private val parsed = try {
        val at = if (dated) LocalDateTime.parse(raw) else LocalTime.parse(raw).atDate(LocalDate.ofEpochDay(0))
        // Java also reads seconds, which the engine refuses.
        at.takeIf { it.year in 1..9999 && text(it) == raw }
    } catch (_: DateTimeException) {
        null
    }

    // Match the engine: a time range can run past midnight, and a date ignores a maximum before its minimum.
    // The later span is first, so that it wins when both are as near.
    private val spans = when {
        min == null || max == null || min <= max -> listOf(span(min, max))
        dated -> listOf(span(min, null))
        else -> listOf(span(min, null), span(null, max))
    }

    private fun span(from: Long?, to: Long?): LongRange {
        val all = if (dated) YEARS else 0 until DAY
        return (from ?: all.first)..(to ?: all.last)
    }

    /** The allowed minute nearest to [at], and the later of two as near. */
    fun nearest(at: LocalDateTime): LocalDateTime? {
        val minute = Math.floorDiv(at.toEpochSecond(ZoneOffset.UTC), 60L)
        val every = step.coerceAtLeast(1).toLong()
        val base = min ?: 0L
        val near = spans.filterNot { it.isEmpty() }.mapNotNull { span ->
            val kept = base + Math.floorDiv(minute.coerceIn(span) - base + every / 2, every) * every
            longArrayOf(kept, kept - every, kept + every).find { it in span }
        }
        return near.minByOrNull { abs(it - minute) }?.let { LocalDateTime.ofEpochSecond(it * 60, 0, ZoneOffset.UTC) }
    }

    /** The value as the web writes it. */
    fun text(at: LocalDateTime): String {
        val time = "%02d:%02d".format(Locale.ROOT, at.hour, at.minute)
        return if (dated) "${at.toLocalDate()}T$time" else time
    }

    override fun caption(locale: Locale, clock24: Boolean): String? = parsed?.let {
        val fields = (if (dated) "yMMMd" else "") + if (clock24) "Hm" else "hm"
        named(it, DateFormat.getBestDateTimePattern(locale, fields), locale)
    }

    /** Android's patterns can have letters that its `java.time` does not know. */
    fun named(at: LocalDateTime, pattern: String, locale: Locale): String = try {
        DateTimeFormatter.ofPattern(pattern, locale)
    } catch (_: IllegalArgumentException) {
        val short = FormatStyle.SHORT
        val style = if (dated) DateTimeFormatter.ofLocalizedDateTime(FormatStyle.MEDIUM, short)
        else DateTimeFormatter.ofLocalizedTime(short)
        style.withLocale(locale)
    }.format(at)

    override fun dialog(context: Context, theme: Int, show: (() -> Dialog) -> Unit, commit: (String) -> Unit): Dialog {
        val now = LocalDateTime.now()
        val start = parsed ?: if (dated) now else now.toLocalTime().atDate(LocalDate.ofEpochDay(0))
        val open = nearest(start) ?: start
        fun clock(at: LocalDateTime, back: (() -> Unit)?) = object : TimePickerDialog(
            context, theme,
            { _, hour, minute -> nearest(at.toLocalDate().atTime(hour, minute))?.let { commit(text(it)) } },
            at.hour, at.minute, DateFormat.is24HourFormat(context),
        ) {
            // Cancel and a tap outside do not come here, and close the dialog.
            @Suppress("OVERRIDE_DEPRECATION", "DEPRECATION")
            override fun onBackPressed() {
                if (back == null) return super.onBackPressed()
                back()
                dismiss()
            }
        }.apply {
            // From API 33 the window's dispatcher gets the key and the gesture.
            if (back != null && Build.VERSION.SDK_INT >= 33) {
                onBackInvokedDispatcher.registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT) {
                    @Suppress("DEPRECATION")
                    onBackPressed()
                }
            }
        }
        if (!dated) return clock(open, null)
        val days = spans.single()
        fun calendar(shown: LocalDate): Dialog = PickerValue(
            shown.toString(),
            days.first.takeIf { it != YEARS.first }?.let(::day),
            days.last.takeIf { it != YEARS.last }?.let(::day),
        ).dateDialog(context, theme) { picked ->
            val date = LocalDate.parse(picked)
            val at = date.atTime(open.toLocalTime())
            // A limit can fall within the chosen day. A step can also leave a day without a time.
            val shown = nearest(at)?.takeIf { it.toLocalDate() == date } ?: at
            show { clock(shown) { show { calendar(date) } } }
        }
        return calendar(open.toLocalDate())
    }
}
