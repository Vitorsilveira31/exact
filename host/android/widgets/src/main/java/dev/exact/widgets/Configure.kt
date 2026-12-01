package dev.exact.widgets

import android.app.Activity
import android.appwidget.AppWidgetManager
import android.content.Intent
import android.content.res.Configuration
import android.graphics.Typeface
import android.os.Build
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.text.Editable
import android.text.SpannableStringBuilder
import android.text.Spanned
import android.text.TextWatcher
import android.text.style.ForegroundColorSpan
import android.text.style.RelativeSizeSpan
import android.util.TypedValue
import android.view.Gravity
import android.view.View
import android.view.ViewGroup.LayoutParams.MATCH_PARENT
import android.view.ViewGroup.LayoutParams.WRAP_CONTENT
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.widget.Button
import android.widget.EditText
import android.widget.LinearLayout
import android.widget.RadioButton
import android.widget.RadioGroup
import android.widget.ScrollView
import android.widget.TextView
import org.json.JSONObject

/**
 * A placement's configuration (LLP 1126.003 D7): presents both `enum` parameters and searchable `entity` parameters
 * backed by `@exact/search-index`'s published `exact-content-index.json`, in the device's Material theme.
 *
 * Choosing options edits an in-memory draft; tapping Save stores the canonical choices, triggers a fresh per-config
 * timeline refresh (`refresh = true`), and returns [RESULT_OK]. Cancel/Back leaves previous choices untouched.
 */
class Configure : Activity() {
    private var widgetId = AppWidgetManager.INVALID_APPWIDGET_ID
    private var widgetKind: String? = null
    private lateinit var draft: JSONObject
    private val queries = HashMap<String, String>()
    private val mainHandler = Handler(Looper.getMainLooper())
    private val entityBinders = ArrayList<(Map<String, List<ContentEntities.Entry>>) -> Unit>()
    private var destroyed = false

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        widgetId = intent.getIntExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, AppWidgetManager.INVALID_APPWIDGET_ID)
        setResult(RESULT_CANCELED, Intent().putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, widgetId))
        val info = AppWidgetManager.getInstance(this).getAppWidgetInfo(widgetId)
        if (info == null || info.provider.packageName != packageName) return finish()
        val kind = Provider.kindOf(this, info.provider.className)
        val row = kind?.let { Row.of(this, it) }
        if (kind == null || row == null || row.parameters.isEmpty()) return finish()
        widgetKind = kind
        title = row.title

        val initial = state?.getString(STATE_DRAFT)?.let { runCatching { JSONObject(it) }.getOrNull() }
            ?: Store.configuration(this, widgetId)?.let { runCatching { JSONObject(it) }.getOrNull() }
        draft = JSONObject(row.canonicalize(initial) ?: "{}")
        state?.getBundle(STATE_QUERIES)?.let { bundle ->
            for (k in bundle.keySet()) bundle.getString(k)?.let { queries[k] = it }
        }

        val dp = resources.displayMetrics.density
        val pad = (16 * dp).toInt()
        val gap = (12 * dp).toInt()
        val secondaryColor = resolveSecondaryTextColor()

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            layoutParams = LinearLayout.LayoutParams(MATCH_PARENT, MATCH_PARENT)
        }
        val content = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(pad, pad, pad, pad)
        }

        // Widget header: only show a body title when the activity theme has no action bar.
        if (actionBar == null) {
            content.addView(TextView(this).apply {
                text = row.title
                setTextAppearance(android.R.style.TextAppearance_DeviceDefault_Large)
                typeface = Typeface.create("sans-serif-medium", Typeface.NORMAL)
                isAccessibilityHeading = true
            })
        }
        if (row.description.isNotEmpty() && row.description != row.title) {
            content.addView(TextView(this).apply {
                text = row.description
                setTextAppearance(android.R.style.TextAppearance_DeviceDefault_Small)
                setTextColor(secondaryColor)
                setPadding(0, if (actionBar == null) (4 * dp).toInt() else 0, 0, gap)
            })
        } else if (actionBar == null) {
            content.addView(View(this), LinearLayout.LayoutParams(MATCH_PARENT, gap))
        }

        for (parameter in row.parameters) {
            content.addView(TextView(this).apply {
                text = parameter.title
                setTextAppearance(android.R.style.TextAppearance_DeviceDefault_Medium)
                isAccessibilityHeading = true
                setPadding(0, gap, 0, (6 * dp).toInt())
            })
            when (parameter) {
                is Row.Parameter.Enum -> buildEnumSection(content, parameter, dp)
                is Row.Parameter.Entity -> buildEntitySection(content, parameter, dp, secondaryColor)
            }
        }

        val scroll = ScrollView(this).apply {
            isFillViewport = true
            addView(content, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
        }
        root.addView(scroll, LinearLayout.LayoutParams(MATCH_PARENT, 0, 1f))

        // Bottom action bar: Cancel + Save.
        val bar = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.END or Gravity.CENTER_VERTICAL
            setPadding(pad, (8 * dp).toInt(), pad, (12 * dp).toInt())
        }
        val cancelButton = Button(this, null, android.R.attr.borderlessButtonStyle).apply {
            text = getString(android.R.string.cancel)
            setOnClickListener {
                setResult(RESULT_CANCELED, Intent().putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, widgetId))
                finish()
            }
        }
        val saveButton = Button(this).apply {
            text = getString(android.R.string.ok)
            setOnClickListener {
                val canonical = JSONObject(row.canonicalize(draft) ?: "{}")
                Store.configure(this@Configure, widgetId, canonical)
                setResult(RESULT_OK, Intent().putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, widgetId))
                if (Build.VERSION.SDK_INT >= 31) {
                    // Explicit broadcast grants Provider a goAsync() lease so App Freezer cannot stall refresh after finish().
                    sendBroadcast(
                        Intent(Provider.ACTION_FORCE_REFRESH)
                            .setComponent(info.provider)
                            .putExtra(AppWidgetManager.EXTRA_APPWIDGET_IDS, intArrayOf(widgetId)),
                    )
                }
                finish()
            }
        }
        bar.addView(cancelButton)
        bar.addView(saveButton, LinearLayout.LayoutParams(WRAP_CONTENT, WRAP_CONTENT).apply {
            marginStart = (8 * dp).toInt()
        })
        root.addView(bar, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))

        // Edge-to-edge inset handling (API 30+ / targetSdk 35+) including IME so search stays visible.
        if (Build.VERSION.SDK_INT >= 30) {
            root.setOnApplyWindowInsetsListener { v, insets ->
                val bars = insets.getInsets(WindowInsets.Type.systemBars() or WindowInsets.Type.ime())
                v.setPadding(bars.left, bars.top, bars.right, bars.bottom)
                insets
            }
        } else {
            root.fitsSystemWindows = true
        }
        setContentView(root)
        if (Build.VERSION.SDK_INT >= 30) {
            val dark = (resources.configuration.uiMode and Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES
            val mask = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS or WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS
            window.insetsController?.setSystemBarsAppearance(if (dark) 0 else mask, mask)
        }
        if (entityBinders.isNotEmpty()) {
            val app = applicationContext
            Thread({
                val index = ContentEntities.readAll(app)
                mainHandler.post {
                    if (!destroyed && !isFinishing) {
                        for (bind in entityBinders) bind(index)
                    }
                }
            }, "exact-widget-entities").start()
        }
    }

    override fun onDestroy() {
        destroyed = true
        mainHandler.removeCallbacksAndMessages(null)
        super.onDestroy()
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        if (::draft.isInitialized) outState.putString(STATE_DRAFT, draft.toString())
        if (queries.isNotEmpty()) {
            val bundle = Bundle()
            for ((k, v) in queries) bundle.putString(k, v)
            outState.putBundle(STATE_QUERIES, bundle)
        }
    }

    private fun buildEnumSection(container: LinearLayout, parameter: Row.Parameter.Enum, dp: Float) {
        val group = RadioGroup(this)
        val current = draft.optString(parameter.name, parameter.default)
        val vPad = (8 * dp).toInt()
        for ((value, label) in parameter.values) {
            val button = RadioButton(this).apply {
                id = View.generateViewId()
                text = label
                setPadding((8 * dp).toInt(), vPad, 0, vPad)
            }
            group.addView(button, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
            if (current == value) group.check(button.id)
            button.setOnClickListener { draft.put(parameter.name, value) }
        }
        container.addView(group, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
    }

    private fun buildEntitySection(
        container: LinearLayout,
        parameter: Row.Parameter.Entity,
        dp: Float,
        secondaryColor: Int,
    ) {
        var published: List<ContentEntities.Entry> = emptyList()
        var loaded = false
        val group = RadioGroup(this)
        val emptyView = TextView(this).apply {
            setTextAppearance(android.R.style.TextAppearance_DeviceDefault_Small)
            setTextColor(secondaryColor)
            setPadding((4 * dp).toInt(), (4 * dp).toInt(), (4 * dp).toInt(), (8 * dp).toInt())
            text = "Loading ${parameter.entityTitle.lowercase()}..."
            visibility = View.VISIBLE
        }
        val initialQuery = queries[parameter.name].orEmpty()
        val search = EditText(this).apply {
            hint = "Search ${parameter.entityTitle}"
            isSingleLine = true
            tag = "search:${parameter.name}"
            if (initialQuery.isNotEmpty()) setText(initialQuery)
            visibility = View.GONE
        }
        val vPad = (8 * dp).toInt()
        var pendingFilter: Runnable? = null

        fun currentSelection(): String? =
            draft.takeIf { it.has(parameter.name) && !it.isNull(parameter.name) }
                ?.optString(parameter.name)
                ?.takeIf { it.isNotEmpty() }

        fun populate(query: String) {
            group.clearCheck()
            group.removeAllViews()
            val selected = currentSelection()
            val filtered = ContentEntities.filter(published, query)

            // Default / None option always available when not filtering (or when matching "none").
            if (query.isBlank() || "none".contains(query.trim(), ignoreCase = true)) {
                val noneButton = RadioButton(this).apply {
                    id = View.generateViewId()
                    text = "None"
                    tag = "entity:${parameter.name}:"
                    setPadding((8 * dp).toInt(), vPad, 0, vPad)
                }
                group.addView(noneButton, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
                if (selected == null) group.check(noneButton.id)
                noneButton.setOnClickListener { draft.put(parameter.name, JSONObject.NULL) }
            }

            // Preserve a saved entity ID that disappeared from the published content index.
            if (selected != null && loaded && published.none { it.id == selected } && query.isBlank()) {
                val preserved = RadioButton(this).apply {
                    id = View.generateViewId()
                    text = formatEntityLabel("Saved ${parameter.entityTitle}", "Currently unavailable", secondaryColor)
                    tag = "entity:${parameter.name}:$selected"
                    setPadding((8 * dp).toInt(), vPad, 0, vPad)
                }
                group.addView(preserved, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
                group.check(preserved.id)
                preserved.setOnClickListener { draft.put(parameter.name, selected) }
            }

            // Cap rendered RadioButton rows so 5,000-entry indexes never freeze the UI thread.
            val visible = if (filtered.size > MAX_VISIBLE_ENTITIES) {
                val head = filtered.take(MAX_VISIBLE_ENTITIES)
                val selectedEntry = selected?.let { id -> filtered.firstOrNull { it.id == id } }
                if (selectedEntry != null && head.none { it.id == selectedEntry.id }) listOf(selectedEntry) + head.dropLast(1)
                else head
            } else filtered

            for (entry in visible) {
                val button = RadioButton(this).apply {
                    id = View.generateViewId()
                    text = formatEntityLabel(entry.title, entry.description, secondaryColor)
                    tag = "entity:${parameter.name}:${entry.id}"
                    setPadding((8 * dp).toInt(), vPad, 0, vPad)
                }
                group.addView(button, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
                if (selected == entry.id) group.check(button.id)
                button.setOnClickListener { draft.put(parameter.name, entry.id) }
            }

            emptyView.text = when {
                !loaded -> "Loading ${parameter.entityTitle.lowercase()}..."
                published.isEmpty() -> "No ${parameter.entityTitle.lowercase()} items published yet. Open the app first."
                filtered.isEmpty() -> "No matches for \"$query\"."
                filtered.size > visible.size -> "Showing ${visible.size} of ${filtered.size} matches. Type to narrow."
                else -> ""
            }
            emptyView.visibility = if (emptyView.text.isNotEmpty()) View.VISIBLE else View.GONE
        }

        search.addTextChangedListener(object : TextWatcher {
            override fun beforeTextChanged(s: CharSequence?, start: Int, count: Int, after: Int) = Unit
            override fun onTextChanged(s: CharSequence?, start: Int, before: Int, count: Int) = Unit
            override fun afterTextChanged(s: Editable?) {
                val q = s?.toString() ?: ""
                queries[parameter.name] = q
                pendingFilter?.let { mainHandler.removeCallbacks(it) }
                val task = Runnable { populate(q) }
                pendingFilter = task
                mainHandler.postDelayed(task, FILTER_DEBOUNCE_MS)
            }
        })
        container.addView(search, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
        container.addView(emptyView, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
        container.addView(group, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
        entityBinders.add { all ->
            published = all[parameter.entity].orEmpty()
            loaded = true
            search.visibility = if (published.isNotEmpty()) View.VISIBLE else View.GONE
            populate(queries[parameter.name].orEmpty())
        }
    }

    private fun formatEntityLabel(title: String, description: String, secondaryColor: Int): CharSequence {
        if (description.isEmpty()) return title
        val sb = SpannableStringBuilder(title).append('\n')
        val start = sb.length
        sb.append(description)
        sb.setSpan(RelativeSizeSpan(0.85f), start, sb.length, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        sb.setSpan(ForegroundColorSpan(secondaryColor), start, sb.length, Spanned.SPAN_EXCLUSIVE_EXCLUSIVE)
        return sb
    }

    private fun resolveSecondaryTextColor(): Int {
        val tv = TypedValue()
        return if (theme.resolveAttribute(android.R.attr.textColorSecondary, tv, true)) {
            if (tv.resourceId != 0) getColor(tv.resourceId) else tv.data
        } else {
            0xFF666666.toInt()
        }
    }

    private companion object {
        const val STATE_DRAFT = "exact.widget.draft"
        const val STATE_QUERIES = "exact.widget.queries"
        const val MAX_VISIBLE_ENTITIES = 100
        const val FILTER_DEBOUNCE_MS = 150L
    }
}
