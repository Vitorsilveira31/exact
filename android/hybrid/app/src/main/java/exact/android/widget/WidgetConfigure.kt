package exact.android

import android.app.Activity
import android.appwidget.AppWidgetManager
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.os.Build
import android.os.Bundle
import android.text.Editable
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.text.TextWatcher
import android.text.style.RelativeSizeSpan
import android.view.View
import android.view.ViewGroup
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.widget.ArrayAdapter
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.ListView
import android.widget.TextView
import android.window.OnBackInvokedDispatcher
import java.text.Normalizer

/** A longer menu has a search field, and so have the rows of the app. */
private const val MENU = 8

private val accents = Regex("\\p{Mn}+")

private fun plain(text: String) = Normalizer.normalize(text, Normalizer.Form.NFD).replace(accents, "").lowercase()

/** Where the person is in the choices of a widget: one parameter after the other. */
internal class WidgetChoosing(private val configuration: WidgetConfiguration, saved: Map<String, String>) {
    val choices = LinkedHashMap(saved)
    var query = ""
    private var page = 0
    val parameter get() = configuration.parameters[page]
    val chosen get() = choices[parameter.name] ?: parameter.default
    val searches get() = parameter.entity != null || parameter.values.size > MENU

    /** What the list shows of `saved`, the rows of the app. */
    fun rows(saved: List<WidgetRow>): List<WidgetRow> {
        if (parameter.entity == null) return parameter.values.filter(::found)
        val outer = parameter.within?.let(choices::get)
        val offered = saved.filter { outer == null || it.within == null || it.within == outer }
        // The person can keep a row that the app has no longer.
        val gone = WidgetRow(chosen, parameter.row).takeIf { chosen.isNotEmpty() && saved.none { it.id == chosen } }
        return (listOfNotNull(gone) + offered).filter(::found)
    }

    private fun found(row: WidgetRow) = plain(query).let { it in plain(row.title) || it in plain(row.description.orEmpty()) }

    /** Takes a row, and says whether it was the last choice. */
    fun choose(row: WidgetRow): Boolean {
        // What the person chose within another row does not belong to this one.
        if (choices.put(parameter.name, row.id) != row.id) {
            for (inner in configuration.parameters) if (inner.within == parameter.name) choices.remove(inner.name)
        }
        return !move(1)
    }

    fun back() = move(-1)

    private fun move(by: Int): Boolean {
        if (page + by !in configuration.parameters.indices) return false
        page += by
        query = ""
        return true
    }
}

/**
 * Lets a person choose what a widget shows, when they place it and later (LLP 1126.000 D16). The
 * launcher opens it. It reads the files that the app saved, and no code of the app runs.
 */
class WidgetConfigure : Activity() {
    private var widget = AppWidgetManager.INVALID_APPWIDGET_ID
    private lateinit var provider: ComponentName
    private lateinit var configuration: WidgetConfiguration
    private lateinit var choosing: WidgetChoosing
    private lateinit var label: TextView
    private lateinit var search: EditText
    private lateinit var empty: TextView
    private lateinit var list: ListView
    private var saved: List<WidgetRow> = emptyList()
    private var shown: List<WidgetRow> = emptyList()

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        widget = intent.getIntExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, widget)
        // The launcher adds no widget unless the person makes the last choice.
        answer(RESULT_CANCELED)
        // Android gives an app only its own widgets.
        provider = AppWidgetManager.getInstance(this).getAppWidgetInfo(widget)?.provider ?: return finish()
        configuration = widgetConfigurations[provider.className] ?: return finish()
        // A rotation keeps the search. After the end of the process another person can be signed in.
        choosing = lastNonConfigurationInstance as WidgetChoosing?
            ?: WidgetChoosing(configuration, savedChoices(this, configuration.kind, widget))
        title = configuration.title
        build()
        if (Build.VERSION.SDK_INT >= 33) {
            onBackInvokedDispatcher.registerOnBackInvokedCallback(OnBackInvokedDispatcher.PRIORITY_DEFAULT) { back() }
        }
    }

    override fun onRetainNonConfigurationInstance(): Any? = if (::choosing.isInitialized) choosing else null

    /** The app can have saved other rows since the person left this screen. */
    override fun onStart() {
        super.onStart()
        if (::choosing.isInitialized) show()
    }

    @Deprecated("Android 13 and later call the dispatcher.")
    override fun onBackPressed() = back()

    private fun back() = if (choosing.back()) show() else finish()

    private fun answer(result: Int) =
        setResult(result, Intent().putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, widget))

    private fun build() {
        val gap = (16 * resources.displayMetrics.density).toInt()
        fun text(style: Int) = TextView(this).apply {
            setTextAppearance(style)
            setPadding(gap, gap / 2, gap, gap / 2)
        }
        val heading = text(android.R.style.TextAppearance_DeviceDefault_Large).apply {
            text = configuration.title
            isAccessibilityHeading = true
        }
        label = text(android.R.style.TextAppearance_DeviceDefault_Medium)
        empty = text(android.R.style.TextAppearance_DeviceDefault_Medium)
        search = EditText(this).apply {
            setHint(android.R.string.search_go)
            isSingleLine = true
            isSaveEnabled = false
            addTextChangedListener(object : TextWatcher {
                override fun beforeTextChanged(text: CharSequence?, start: Int, count: Int, after: Int) = Unit
                override fun onTextChanged(text: CharSequence?, start: Int, before: Int, count: Int) = Unit
                override fun afterTextChanged(text: Editable) {
                    if (choosing.query == text.toString()) return
                    choosing.query = text.toString()
                    fill()
                }
            })
        }
        list = ListView(this).apply {
            id = android.R.id.list
            choiceMode = ListView.CHOICE_MODE_SINGLE
            setOnItemClickListener { _, _, at, _ -> if (choosing.choose(shown[at])) save() else show() }
        }
        val page = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            // The insets of the bars and the keyboard become its padding.
            fitsSystemWindows = true
            for (part in listOf(heading, label, search, empty)) addView(part, MATCH_PARENT, WRAP_CONTENT)
            // The field's background is inset by the other quarter.
            (search.layoutParams as LinearLayout.LayoutParams).setMargins(gap * 3 / 4, 0, gap * 3 / 4, 0)
            addView(list, LinearLayout.LayoutParams(MATCH_PARENT, 0, 1f))
        }
        setContentView(page)
    }

    /** Shows the parameter that is next. */
    private fun show() {
        val parameter = choosing.parameter
        saved = parameter.entity?.let { savedRows(this, it) }.orEmpty()
        label.text = parameter.title
        search.visibility = if (choosing.searches) View.VISIBLE else View.GONE
        if (search.text.toString() != choosing.query) search.setText(choosing.query)
        fill()
    }

    private fun fill() {
        shown = choosing.rows(saved)
        val unloaded = choosing.parameter.entity != null && saved.isEmpty()
        empty.visibility = if (unloaded || shown.isEmpty()) View.VISIBLE else View.GONE
        empty.text = if (unloaded) "Open ${applicationInfo.loadLabel(packageManager)} to load this list." else "Nothing found."
        list.adapter = Rows(this, shown)
        val chosen = shown.indexOfFirst { it.id == choosing.chosen }
        if (chosen >= 0) list.setItemChecked(chosen, true)
    }

    private fun save() {
        if (saveChoices(this, configuration.kind, widget, choosing.choices)) {
            // The system leaves the first update of a configured widget to this screen.
            sendBroadcast(Intent().setComponent(provider))
            answer(RESULT_OK)
        }
        finish()
    }
}

private class Rows(context: Context, rows: List<WidgetRow>) : ArrayAdapter<CharSequence>(
    context, android.R.layout.simple_list_item_single_choice,
    rows.map { row ->
        SpannableStringBuilder(row.title).apply {
            if (row.description == null) return@apply
            append('\n').append(row.description)
            setSpan(RelativeSizeSpan(0.85f), row.title.length, length, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        }
    },
) {
    override fun getView(position: Int, reused: View?, parent: ViewGroup): View =
        super.getView(position, reused, parent).apply {
            // The layout has the height of one line.
            minimumHeight = maxOf(minimumHeight, layoutParams.height)
            layoutParams.height = WRAP_CONTENT
        }
}
