package exact.local.fit_caption

import android.content.Context
import android.content.res.Configuration
import android.graphics.Color
import android.util.TypedValue
import android.widget.TextView
import exact.android.ExactModule
import exact.android.ExactModuleContext
import exact.android.ExactNativeEvents
import exact.android.ExactNativeFactory
import exact.android.ExactNativeInstance
import org.json.JSONArray

fun exactModule(context: ExactModuleContext): ExactModule = object : ExactModule(context) {
    override val views = mapOf(
        "fit-caption" to ExactNativeFactory { module, props, events ->
            Caption(module.androidContext, events).apply { setProps(props) }
        },
    )
}

internal fun ink(dark: Boolean) = if (dark) Color.WHITE else Color.BLACK

internal fun caption(choices: List<List<String>>, width: Int, measure: (String) -> Float): String {
    val selected = choices.firstOrNull { lines ->
        lines.all { measure(it) <= width }
    } ?: choices.lastOrNull().orEmpty()
    return selected.joinToString("\n")
}

private class Caption(context: Context, events: ExactNativeEvents) : ExactNativeInstance(events) {
    override val view = CaptionLabel(context, events)

    override fun setProps(props: Map<String, String>) {
        val choices = JSONArray(props.getValue("choices"))
        view.choices = List(choices.length()) { choices.getString(it).split('\n') }
        view.fit()
    }

    override fun setColors(dark: Boolean, accent: Int?) {
        view.setTextColor(ink(dark))
    }

    override fun destroy() {
        view.report = null
    }
}

private class CaptionLabel(context: Context, var report: ExactNativeEvents?) : TextView(context) {
    var choices = emptyList<List<String>>()
    private var reportedWidth = 0f
    private var reportedHeight = 0f

    init {
        importantForAccessibility = IMPORTANT_FOR_ACCESSIBILITY_NO
        includeFontPadding = false
        setHorizontallyScrolling(true)
        setTextSize(TypedValue.COMPLEX_UNIT_SP, 16f)
    }

    override fun onConfigurationChanged(config: Configuration) {
        super.onConfigurationChanged(config)
        setTextSize(TypedValue.COMPLEX_UNIT_SP, 16f)
        fit()
    }

    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
        super.onSizeChanged(w, h, oldw, oldh)
        fit()
    }

    fun fit() {
        val events = report ?: return
        val next = caption(choices, width, paint::measureText)
        if (text.toString() != next) text = next
        val density = resources.displayMetrics.density
        // A zero-height mount gets no layout until it reports a positive size.
        // The explicit column width overrides this initial minimum.
        val w = if (width > 0) width / density else 1f
        val h = lineHeight * (choices.maxOfOrNull { it.size } ?: 1) / density
        if (w != reportedWidth || h != reportedHeight) {
            reportedWidth = w
            reportedHeight = h
            events.intrinsicSize(w, h)
        }
    }
}
