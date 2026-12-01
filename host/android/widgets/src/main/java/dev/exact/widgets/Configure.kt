package dev.exact.widgets

import android.app.Activity
import android.appwidget.AppWidgetManager
import android.content.Intent
import android.content.res.Configuration
import android.graphics.Typeface
import android.os.Build
import android.os.Bundle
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

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        widgetId = intent.getIntExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, AppWidgetManager.INVALID_APPWIDGET_ID)
        setResult(RESULT_CANCELED, Intent().putExtra(AppWidgetManager.EXTRA_APPWIDGET_ID, widgetId))
        val info = AppWidgetManager.getInstance(this).getAppWidgetInfo(widgetId)
        val kind = info?.provider?.className?.let { Provider.kindOf(this, it) }
        val row = kind?.let { Row.of(this, it) }
        if (kind == null || row == null || row.parameters.isEmpty()) return finish()
        widgetKind = kind
        title = row.title

        val initial = state?.getString(STATE_DRAFT)?.let { runCatching { JSONObject(it) }.getOrNull() }
            ?: Store.configuration(this, widgetId)?.let { runCatching { JSONObject(it) }.getOrNull() }
        draft = JSONObject(row.canonicalize(initial) ?: "{}")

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
                    Widgets.request(this@Configure, kind, refresh = true, intArrayOf(widgetId), null)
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
    }

    override fun onSaveInstanceState(outState: Bundle) {
        super.onSaveInstanceState(outState)
        if (::draft.isInitialized) outState.putString(STATE_DRAFT, draft.toString())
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
        val published = ContentEntities.read(this, parameter.entity)
        val group = RadioGroup(this)
        val emptyView = TextView(this).apply {
            setTextAppearance(android.R.style.TextAppearance_DeviceDefault_Small)
            setTextColor(secondaryColor)
            setPadding((4 * dp).toInt(), (4 * dp).toInt(), (4 * dp).toInt(), (8 * dp).toInt())
            visibility = View.GONE
        }
        val search = EditText(this).apply {
            hint = "Search ${parameter.entityTitle}"
            isSingleLine = true
            tag = "search:${parameter.name}"
        }
        val vPad = (8 * dp).toInt()

        fun currentSelection(): String? =
            draft.takeIf { it.has(parameter.name) && !it.isNull(parameter.name) }
                ?.optString(parameter.name)
                ?.takeIf { it.isNotEmpty() }

        fun populate(query: String) {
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
            if (selected != null && published.none { it.id == selected } && query.isBlank()) {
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

            for (entry in filtered) {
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
                published.isEmpty() -> "No ${parameter.entityTitle.lowercase()} items published yet. Open the app first."
                filtered.isEmpty() -> "No matches for \"$query\"."
                else -> ""
            }
            emptyView.visibility = if (emptyView.text.isNotEmpty()) View.VISIBLE else View.GONE
        }

        if (published.isNotEmpty()) {
            search.addTextChangedListener(object : TextWatcher {
                override fun beforeTextChanged(s: CharSequence?, start: Int, count: Int, after: Int) = Unit
                override fun onTextChanged(s: CharSequence?, start: Int, before: Int, count: Int) = Unit
                override fun afterTextChanged(s: Editable?) = populate(s?.toString() ?: "")
            })
            container.addView(search, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
        }
        container.addView(emptyView, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
        container.addView(group, LinearLayout.LayoutParams(MATCH_PARENT, WRAP_CONTENT))
        populate("")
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
    }
}
