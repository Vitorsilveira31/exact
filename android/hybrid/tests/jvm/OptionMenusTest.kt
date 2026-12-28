package exact.android

import android.content.Context
import android.text.Spanned
import android.text.style.ForegroundColorSpan
import android.text.style.TextAppearanceSpan
import android.view.Menu
import android.view.MenuItem
import android.view.View
import android.view.ViewGroup
import android.widget.Checkable
import android.widget.FrameLayout
import android.widget.ListAdapter
import android.widget.TextView
import java.lang.reflect.Proxy

/** The rows of both menus, the checked one, and the one that a press reports. */
object OptionMenusTest {
    private val rows = listOf(
        Choice(1, "Basic", "b", true),
        Choice(-1, "", "", false),
        Choice(2, "Music\t\nAudio on front", "m", true),
        Choice(-1, "Rare", "", false),
        Choice(3, "Huge", "h", true),
        Choice(-2, "", "", false),
        Choice(4, "None", "", false),
    )

    private fun same(expected: Any?, actual: Any?, label: String) {
        if (expected != actual) throw AssertionError("$label: expected <$expected>, got <$actual>")
    }

    private class Item(val group: Int, val id: Int, val title: String) {
        var enabled = true
        var checkable = false
        var exclusive = false
        var checked = false
    }

    /** As in Android's menu, a check on an exclusive item clears the others of its group alone. */
    private class Items {
        val all = mutableListOf<Item>()
        var divided = false

        private fun shown(item: Item): MenuItem = double { name, args ->
            when (name) {
                "setEnabled" -> item.enabled = args[0] as Boolean
                "setCheckable" -> item.checkable = args[0] as Boolean
                "setChecked" -> if (item.exclusive) {
                    all.filter { it.group == item.group && it.checkable }.forEach { it.checked = it === item }
                } else {
                    item.checked = args[0] as Boolean
                }
                else -> error(name)
            }
            self
        }

        val menu: Menu = double { name, args ->
            when (name) {
                "add" -> shown(Item(args[0] as Int, args[1] as Int, args[3].toString()).also(all::add))
                "findItem" -> all.find { it.id == args[0] }?.let(::shown)
                "setGroupDividerEnabled" -> null.also { divided = args[0] as Boolean }
                "setGroupCheckable" -> null.also {
                    all.filter { it.group == args[0] }.forEach {
                        it.checkable = args[1] as Boolean
                        it.exclusive = args[2] as Boolean
                    }
                }
                else -> error(name)
            }
        }
    }

    private inline fun <reified T> double(crossinline call: DoubleCall.(String, Array<out Any?>) -> Any?): T =
        Proxy.newProxyInstance(T::class.java.classLoader, arrayOf(T::class.java)) { self, method, args ->
            DoubleCall(self).call(method.name, args ?: emptyArray())
        } as T

    private class DoubleCall(val self: Any)

    private fun groups() {
        for (chosen in listOf(0, 2, 4, -1)) {
            val items = Items()
            items.menu.addSections(Choices(rows, chosen)) { it.title }
            same(listOf(0, 1, 2, 3, 4, 6), items.all.map { it.id }, "a press reports the row, and a group's end has none")
            same(rows.filterNot { it.endsGroup }.map { it.title }, items.all.map { it.title }, "titles")
            same(listOf(0, 1, 1, 2, 2, 3), items.all.map { it.group }, "a line stands before each group and after the last")
            check(items.divided)
            same(listOf(0, 2, 4), items.all.filter { it.enabled }.map { it.id }, "rows to choose")
            same(listOf(1, 3), items.all.filterNot { it.checkable }.map { it.id }, "headings take no mark")
            same(listOf(chosen) - -1, items.all.filter { it.checked }.map { it.id }, "one mark over all groups")
        }
    }

    private fun lines(direction: Int, chosen: Int) {
        // The stand-in can be created, the platform class cannot.
        val context = Context::class.java.getConstructor().newInstance()
        val anchor = View(context).apply {
            layoutDirection = direction
            layout(0, 0, 20, 20)
        }
        val picked = mutableListOf<Int>()
        var closed = 0
        check(hasLines(Choices(rows, chosen)))
        val dismiss = showRows(context, anchor, Choices(rows, chosen), direction, picked::add) { closed++ }
        // The double's fields are not on the platform's class.
        val window = anchor.tag
        fun field(name: String) = window.javaClass.getField(name).get(window)
        val list = (window as android.widget.ListPopupWindow).listView!!
        same(chosen, list.checkedItemPosition, "the checked row")
        same(chosen, field("scrolledTo"), "the row in view")
        same(20, field("width"), "a window narrower than the margins keeps the width of the select")

        val adapter = field("adapter") as ListAdapter
        val parent: ViewGroup = FrameLayout(context)
        same(listOf(0, 1, 0, 1, 0, 2, 0), rows.indices.map(adapter::getItemViewType), "an empty heading is no line")
        same(listOf(0, 2, 4), rows.indices.filter(adapter::isEnabled), "rows to choose")
        for (index in rows.indices) {
            val fresh = adapter.getView(index, null, parent)
            same(fresh, adapter.getView(index, fresh, parent), "a row is used again")
            if (rows[index].endsGroup) {
                check(fresh !is TextView) { "a group's end is a line" }
                continue
            }
            // DropDownListView.obtainView enables horizontal scrolling on a direct text child.
            if (fresh is TextView) fresh.setHorizontallyScrolling(true)
            val label = if (fresh is ViewGroup) fresh.getChildAt(0) as TextView else fresh as TextView
            val text = label.text
            same(rows[index].title.replace("\t", ""), text.toString(), "text")
            same(direction, label.layoutDirection, "a row reads as its select does")
            same(rows[index].enabled || rows[index].isHeading, label.isEnabled, "disabled label")
            same(rows[index].isHeading, fresh.isAccessibilityHeading, "heading")
            val pale = (text as? Spanned)?.getSpans(0, text.length, ForegroundColorSpan::class.java).orEmpty()
            same(if (label.isEnabled) emptyList() else listOf(0x42000000), pale.map { it.foregroundColor }, "a disabled title")
            if (index == 2) {
                check(!label.isHorizontallyScrollable) { "the explanation must wrap beside the radio button" }
                for (selected in listOf(true, false)) {
                    (fresh as Checkable).isChecked = selected
                    same(selected, (label as Checkable).isChecked, "the native radio follows the row")
                }
                same(ViewGroup.LayoutParams.WRAP_CONTENT, label.layoutParams.height, "room for a large explanation")
                same(84, label.minimumHeight, "the theme's preferred row height")
                val span = (text as Spanned).getSpans(0, text.length, TextAppearanceSpan::class.java).single()
                same("Audio on front", text.substring(text.getSpanStart(span), text.getSpanEnd(span)), "the small line")
            }
        }

        val press = window.javaClass.getMethod("press", Int::class.java)
        for (index in listOf(1, 3, 5, 6)) press.invoke(window, index)
        same(0, picked.size + closed, "a press on a heading, a line or a disabled option")
        press.invoke(window, 2)
        same(listOf(2) to 1, picked to closed, "a press reports its row and closes the menu")
        dismiss()
        same(1, closed, "a closed menu")
    }

    @JvmStatic
    fun main(args: Array<String>) {
        groups()
        lines(View.LAYOUT_DIRECTION_LTR, 4)
        lines(View.LAYOUT_DIRECTION_RTL, 2)
        lines(View.LAYOUT_DIRECTION_LTR, -1)
    }
}
