package exact.android

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.time.LocalDate
import java.time.LocalDateTime
import java.util.Locale

internal fun testPickerButtons(emptyScene: () -> ByteArray) {
    val today = LocalDate.of(2026, 4, 12)
    val date = PickerValue("2026-04-12", null, null)
    requireHybridEquals("Apr 12, 2026", date.caption(Locale.US, false), "localized date")
    requireHybridEquals("2027-04-14", date.dateResult(2027, 3, 14), "zero-based picker month")
    requireHybridEquals("2024-02-29", date.dateResult(2024, 1, 29), "leap day")
    for (raw in listOf("", "2026-02-29", "2026-4-12", "0000-01-01", "2026-04-12T00:00")) {
        val invalid = date.copy(raw = raw)
        requireHybridEquals(null, invalid.caption(Locale.US, false), "no fabricated value for $raw")
        requireHybridEquals(today, invalid.day(today), "open invalid date on today")
    }
    val bounded = date.copy(min = LocalDate.of(2027, 1, 1), max = LocalDate.of(2027, 12, 31))
    requireHybridEquals("2027-01-01", bounded.day(today).toString(), "initial minimum")
    requireHybridEquals(null, bounded.dateResult(2028, 0, 1), "past maximum")
    requireHybridEquals(null, bounded.dateResult(2026, 11, 31), "before minimum")
    requireHybridEquals(null, bounded.dateResult(2027, 1, 29), "invalid calendar date")
    requireHybridEquals("2027-12-31", bounded.dateResult(2027, 11, 31), "inclusive maximum")
    requireHybridEquals("2027-04-14", bounded.copy(max = today).dateResult(2027, 3, 14), "reversed dates")
    requireHybridEquals("2027-01-01", bounded.copy(max = bounded.min).day(today).toString(), "single day")

    fun delta(value: String, whole: Boolean, min: Int = Int.MIN_VALUE): ByteArray {
        val buf = ByteBuffer.allocate(256).order(ByteOrder.LITTLE_ENDIAN)
        fun string(text: String) {
            val bytes = text.toByteArray()
            buf.putInt(bytes.size).put(bytes)
        }
        buf.putLong(if (whole) 1L else 2L).putInt(1).put(if (whole) 1.toByte() else 0.toByte())
        buf.putInt(1).putInt(7).putInt(0).putInt(0) // root, removals, renewals
        buf.putInt(1).putInt(7)
        val mask = MASK_TEXT_STR or MASK_META_STR
        buf.put((if (whole) mask or MASK_GEOM else mask).toByte())
        if (whole) {
            buf.putInt(4).put(KIND_BUTTON.toByte()).put(ROLE_NONE.toByte())
            buf.putInt(FLAG_PRESSABLE).putInt(0)
            buf.putFloat(0f).putFloat(0f).putFloat(150f).putFloat(44f).put(0.toByte())
        }
        string(value)
        string("Date")
        string("date")
        string("")
        string("")
        buf.put(2.toByte()).putInt(min).putInt(Int.MIN_VALUE)
        repeat(4) { buf.putInt(0) }
        return buf.array().copyOf(buf.position())
    }

    val scene = SceneState()
    scene.applyDelta(delta(date.raw, true))
    val node = scene.nodes.getValue(7)
    val caption = date.caption(Locale.getDefault(), false)
    requireHybridEquals(caption, scene.buttonCaption(node).title.toString(), "display on mount")
    requireHybridEquals("Date, $caption", node.label, "accessible name and value")
    requireHybridEquals("android.widget.Button", accessibilityClassNameOf(node), "picker role")
    if (TEXT_LANGUAGE) {
        val dialog = checkNotNull(scene.beginPicker(node.id, node.generation))
        node.language = "ar"
        scene.applyDelta(delta(date.raw, false))
        val arabic = date.caption(Locale.forLanguageTag("ar"), false)
        requireHybridEquals(arabic, node.text, "caption follows the app language")
        requireHybridEquals("Date, $arabic", node.label, "localized readout")
        check(!dialog.live() && scene.activePicker == null)
        node.language = ""
        scene.applyDelta(delta(date.raw, false))
        requireHybridEquals(caption, node.text, "restore the reader's language")
    }
    val hit = hitTestScene(scene, 0, { null }, 75f, 22f)
    requireHybridEquals(7, hit.pressableId, "center press")
    fun tap() = scene.beginPicker(hit.pressableId, hit.pressableGen)
    for (flag in listOf(FLAG_DISABLED, FLAG_FIELD_READONLY, FLAG_COVERED)) {
        node.flags = FLAG_PRESSABLE or flag
        check(tap() == null)
    }
    node.flags = FLAG_PRESSABLE
    var dismissed = 0
    val open = checkNotNull(tap())
    open.dismiss = { dismissed++ }
    requireHybridEquals(date, open.value, "captured value")
    scene.applyDelta(delta(date.raw, false))
    check(open.live() && dismissed == 0)
    scene.applyDelta(delta(date.raw, false, 20819))
    check(!open.live() && dismissed == 1 && scene.activePicker == null)
    requireHybridEquals(caption, node.text, "new bounds keep the authored value visible")
    val next = checkNotNull(tap())
    next.dismiss = { dismissed++ }
    val result = checkNotNull(date.dateResult(2027, 3, 14))
    scene.applyDelta(delta(result, false))
    check(!next.live() && dismissed == 2)
    val updated = date.copy(raw = result).caption(Locale.getDefault(), false)
    requireHybridEquals(updated, scene.buttonCaption(node).title.toString(), "incremental date update")
    requireHybridEquals("Date, $updated", node.label, "updated readout")
    scene.applyDelta(delta("", false))
    requireHybridEquals("—", node.text, "empty caption")
    val rebound = checkNotNull(tap())
    node.generation++
    scene.reconcilePicker()
    check(!rebound.live() && scene.activePicker == null)
    val removed = checkNotNull(scene.beginPicker(node.id, node.generation))
    removed.dismiss = { dismissed++ }
    scene.applyDelta(emptyScene())
    check(scene.pickers.isEmpty() && !removed.live() && dismissed == 3)
    scene.applyDelta(delta(date.raw, true))
    val reset = checkNotNull(tap())
    reset.dismiss = { dismissed++ }
    scene.resetOnDecodeFailure()
    check(scene.pickers.isEmpty() && !reset.live() && dismissed == 4)
    scene.applyDelta(delta(date.raw, true))
    check(scene.activePicker == null)
    val blocked = checkNotNull(tap())
    blocked.dismiss = { dismissed++ }
    scene.nodes.getValue(7).flags = FLAG_PRESSABLE or FLAG_DISABLED
    scene.reconcilePicker()
    check(!blocked.live() && dismissed == 5 && scene.activePicker == null)

    // ButtonFace (tag 7) and FLAG_LAYOUT_RTL changes must mark fixed-size KIND_BUTTON dirtyVisual.
    fun buttonFaceDelta(rev: Long, whole: Boolean, geom: Boolean, flags: Int, packed: Int, padTop: Float): ByteArray {
        val buf = ByteBuffer.allocate(256).order(ByteOrder.LITTLE_ENDIAN)
        fun str(s: String) {
            val b = s.toByteArray()
            buf.putInt(b.size).put(b)
        }
        buf.putLong(rev).putInt(1).put(if (whole) 1.toByte() else 0.toByte())
        buf.putInt(1).putInt(9).putInt(0).putInt(0)
        buf.putInt(1).putInt(9)
        val mask = (if (geom) MASK_GEOM else 0) or MASK_META_STR
        buf.put(mask.toByte())
        if (geom) {
            buf.putInt(1).put(KIND_BUTTON.toByte()).put(ROLE_NONE.toByte())
            buf.putInt(flags).putInt(0)
            buf.putFloat(0f).putFloat(0f).putFloat(160f).putFloat(44f).put(0.toByte())
        }
        str("")
        str("")
        str("")
        str("")
        // Bit 20 is part of the button style, even when the host supports caret colours.
        buf.put(7.toByte()).putInt(packed or (1 shl 20))
        buf.putFloat(8f).putFloat(padTop).putFloat(0f).putFloat(0f).putFloat(0f)
        repeat(4) { buf.putInt(0) }
        return buf.array().copyOf(buf.position())
    }
    val btnScene = SceneState()
    btnScene.applyDelta(buttonFaceDelta(1L, true, true, FLAG_PRESSABLE, 1 shl 10, 4f))
    val btnNode = btnScene.nodes.getValue(9)
    val face = checkNotNull(btnNode.fieldHints)
    check(face.traits == (1 shl 10 or (1 shl 20)) && face.caretColor == null)
    check(face.scrollMarginTop == 8f && face.top == 4f && face.scrollMarginBottom == 0f)
    btnNode.renderDirty = false
    btnScene.applyDelta(buttonFaceDelta(2L, false, false, FLAG_PRESSABLE, 2 shl 10, 4f))
    requireHybridTrue(btnNode.renderDirty) { "ButtonFace align change must mark KIND_BUTTON renderDirty" }
    btnNode.renderDirty = false
    btnScene.applyDelta(buttonFaceDelta(3L, false, true, FLAG_PRESSABLE or FLAG_LAYOUT_RTL, 2 shl 10, 4f))
    requireHybridTrue(btnNode.renderDirty) { "FLAG_LAYOUT_RTL toggle must mark KIND_BUTTON renderDirty" }
    btnNode.renderDirty = false
    btnScene.applyDelta(buttonFaceDelta(4L, false, false, FLAG_PRESSABLE or FLAG_LAYOUT_RTL, 2 shl 10, 4f))
    requireHybridTrue(!btnNode.renderDirty) { "unchanged ButtonFace must leave KIND_BUTTON clean" }
}

internal fun testTimeValues() {
    val any = TimeValue("", false, null, null, 0)
    val office = any.copy(min = 8 * 60, max = 18 * 60, step = 15)
    val night = any.copy(min = 23 * 60, max = 2 * 60)
    val odd = any.copy(min = 8 * 60 + 7, step = 15)
    fun day(text: String) = LocalDate.parse(text).toEpochDay() * 1440
    val stay = TimeValue("", true, day("2027-01-08") + 1410, day("2027-01-09") + 60, 0)
    for ((value, asked, kept) in listOf(
        Triple(any, "00:00", "00:00"), Triple(any, "23:59", "23:59"),
        Triple(office, "07:10", "08:00"), Triple(office, "08:07", "08:00"), Triple(office, "08:08", "08:15"),
        Triple(office, "17:59", "18:00"), Triple(office, "23:50", "18:00"),
        Triple(office.copy(max = 17 * 60 + 50), "17:50", "17:45"),
        Triple(odd, "08:15", "08:22"), Triple(odd, "00:00", "08:07"), Triple(odd, "23:59", "23:52"),
        Triple(any.copy(step = 10), "08:05", "08:10"),
        Triple(night, "23:30", "23:30"), Triple(night, "01:00", "01:00"),
        Triple(night, "03:00", "02:00"), Triple(night, "22:00", "23:00"),
        Triple(night.copy(max = 60), "12:00", "23:00"),
        Triple(stay, "2027-01-08T00:30", "2027-01-08T23:30"), Triple(stay, "2027-01-09T00:30", "2027-01-09T00:30"),
        Triple(stay, "2027-01-09T01:01", "2027-01-09T01:00"),
        Triple(stay.copy(max = stay.min!! - 1), "2027-01-10T12:00", "2027-01-10T12:00"),
        Triple(stay.copy(min = null, max = null, step = 30), "1969-12-31T23:40", "1969-12-31T23:30"),
        Triple(stay.copy(min = null, max = null), "0001-01-01T00:00", "0001-01-01T00:00"),
        Triple(stay.copy(min = null, max = null, step = 60), "9999-12-31T23:59", "9999-12-31T23:00"),
    )) {
        val at = LocalDateTime.parse(if (value.dated) asked else "1970-01-01T$asked")
        requireHybridEquals(kept, value.nearest(at)?.let(value::text), "$value at $asked")
    }
    for (raw in listOf("12:30:45", "12:30:00", "8:30", "2027-01-09T00:30")) {
        requireHybridEquals(null, any.copy(raw = raw).caption(Locale.US, false), "no time in $raw")
    }
    for (raw in listOf("2027-01-09T00:30:45", "2027-01-09t00:30", "2027-01-09", "12:30")) {
        requireHybridEquals(null, stay.copy(raw = raw).caption(Locale.US, false), "no date and time in $raw")
    }
    // Current versions of java.time know the letter B, and none knows b.
    val evening = LocalDateTime.parse("2027-01-09T20:05")
    for ((value, caption) in listOf(any to "8:05 PM", stay to "Jan 9, 2027, 8:05 PM")) {
        requireHybridEquals(caption, value.named(evening, "h:mm b", Locale.US).replace('\u202f', ' '), "refused pattern")
    }
}
