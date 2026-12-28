package exact.android

import java.nio.ByteBuffer
import java.nio.ByteOrder

private class NestedField {
    val scene = SceneState()
    private fun node(id: Int, parent: Int = 0) = SceneNode(id).also {
        it.parentId = parent
        scene.nodes[id] = it
    }

    val outer = node(1).apply { flags = FLAG_SCROLLS }
    val inner = node(2, outer.id).apply { flags = FLAG_SCROLLS }
    val field = node(3, inner.id).apply { kind = KIND_FIELD }
}

internal fun testFieldPlacement() = with(NestedField()) {
    outer.y = 56f
    outer.width = 160f
    outer.height = 96f
    outer.scrollY = 32f

    inner.x = 80f
    inner.y = 16f
    inner.width = 100f
    inner.height = 100f
    inner.scrollX = 20.1f

    field.x = 12f
    field.y = 4f
    field.width = 120f
    field.height = 48f
    with(FieldPlacement()) {
        check(resolve(scene, field, 0, 2.5f))
        check(port == inner.id && portX == 12f && portY == 4f)
        check(x == 72f && y == 44f)
        check(left == 8f && top == 12f && right == 88f && bottom == 48f)
        requireNoAllocation("a field in two scrollers") { resolve(scene, field, 0, 2.5f) }
        check(resolve(scene, field, inner.id, 2.5f))
        check(x == -8f && y == 4f && left == 8f && top == 0f && right == 108f)
        outer.scrollY = 96f
        check(resolve(scene, field, 0, 2.5f) && top >= bottom)
        field.parentId = 0
        check(resolve(scene, field, 0, 2.5f))
        check(port == 0 && left == 0f && top == 0f && right == field.width && bottom == field.height)
    }
}

internal fun testSlidingField() = with(NestedField()) {
    outer.flags = 0
    inner.flags = 0
    val target = ByteBuffer.allocate(37).order(ByteOrder.LITTLE_ENDIAN).apply {
        putInt(0x45585446).put(0).putInt(0).putInt(1)
        putInt(inner.id).putFloat(20f).putFloat(40f).putFloat(100f).putFloat(0f).putFloat(0f)
        flip()
    }
    scene.transforms.applyTail(target, scene)
    inner.width = 100f
    inner.height = 60f
    field.x = 12f
    field.y = 8f
    field.width = 32f
    field.height = 20f
    val sample = GestureController.TransformState()
    with(FieldPlacement()) {
        for (progress in listOf(0f, 0.5f, 1f)) {
            sample.tx = (progress - 1f) * 120f
            sample.ty = (progress - 1f) * 40f
            check(resolve(scene, field, 0, 2f) { if (it == inner.id) sample else null })
            requireHybridEquals(12f + progress * 120f, x, "field x at $progress")
            requireHybridEquals(8f + progress * 40f, y, "field y at $progress")
        }
        outer.flags = FLAG_SCROLLS
        outer.width = 160f
        outer.height = 64f
        sample.scale = 0.5f
        sample.scaleY = 0.5f
        check(resolve(scene, field, 0, 2f) { if (it == inner.id) sample else null })
        check(x == 151f && y == 59f && scale == 0.5f)
        check(port == outer.id && portScale == scale && right == 18f && bottom == 10f)
        sample.scaleY = 1f
        check(resolve(scene, field, 0, 2f) { if (it == inner.id) sample else null })
        check(x == 151f && y == 48f && scale == 0.5f && scaleY == 1f && portScaleY == 1f && bottom == 16f)
        // The mirrored editor grows to the left from x. The viewport ends before it.
        sample.scale = -1f
        check(resolve(scene, field, 0, 2f) { if (it == inner.id) sample else null })
        check(x == 208f && scale == -1f && left == 48f && right == 32f)
        sample.scale = 0f
        check(!resolve(scene, field, 0, 2f) { if (it == inner.id) sample else null })
    }
}

internal fun testKeyboardInsets() {
    fun keyboard(bottom: Int, height: Float = 844f) = keyboardHeight(bottom, 144, height, 28f, 3f)
    requireHybridEquals(0f, keyboard(2448), "only the status bar remains")
    requireHybridEquals(816f, keyboard(2448, height = 845f), "a taller window leaves room for content")
    requireHybridEquals(0f, keyboard(144), "hardware keyboard leaves the navigation bar")
    requireHybridEquals(800 / 3f, keyboard(800), "keep the full software keyboard inset")
}

internal fun testFieldReveal() = with(NestedField()) {
    outer.height = 700f
    outer.contentHeight = 700f
    inner.height = 560f
    inner.contentHeight = 700f
    inner.y = 100f
    field.width = 240f
    field.y = 540f
    field.height = 20f

    val focus = FieldFocus(field.id, field.generation)
    fun reveal(): Boolean {
        scene.revision++
        return focus.reveal(scene, 0) { node, y -> node.moveScroll(node.scrollX, y) }
    }
    field.height = 40f
    check(!reveal() && inner.scrollY == 0f && outer.scrollY == 0f)
    scene.roots = intArrayOf(outer.id)
    field.height = 20f
    check(!reveal())
    field.height = 40f
    check(reveal())
    requireHybridEquals(20f, inner.scrollY, "a new line stays visible in the same viewport")
    inner.height = 300f
    outer.height = 380f
    check(reveal())
    requireHybridEquals(280f, inner.scrollY, "inner viewport reveals the bottom edge")
    requireHybridEquals(20f, outer.scrollY, "outer viewport uses the new inner offset")

    scene.applyTextMetadata(5, id = field.id)
    check(reveal())
    val errorBottom = field.y + field.height + 20f - inner.scrollY
    requireHybridEquals(inner.height, errorBottom, "the error fits inside the form")
    requireHybridEquals(outer.height, inner.y + errorBottom - outer.scrollY, "the error clears the keyboard")
    inner.scrollY = 32f
    check(!reveal() && inner.scrollY == 32f)
    inner.height = 280f
    check(reveal() && inner.scrollY == 320f)

    inner.contentHeight = 900f
    inner.scrollY = 560f
    inner.height = 250f
    check(reveal() && inner.scrollY == 536f)
    inner.height = 50f
    check(reveal() && inner.scrollY == field.y)
    inner.height = 30f
    check(!reveal() && inner.scrollY == field.y)
    inner.contentHeight = 585f
    inner.height = 280f
    check(reveal() && inner.scrollY == inner.maxScrollY)
    scene.applyTextMetadata(6, id = field.id, caret = 0)
    val padded = checkNotNull(field.fieldHints)
    check(padded.caretColor == 0 && padded.traits == 0)
    check(padded.scrollMarginBottom == 20f && padded.top == 3f && padded.left == 19f)
    scene.applyTextMetadata(1, id = field.id)
    check(checkNotNull(field.fieldHints).caretColor == null)
    inner.scrollY = 0f
    check(reveal() && inner.scrollY == 300f)

    field.height = 20f
    field.fieldHints = FieldHints(0, 0, scrollMarginBottom = 20f)
    inner.height = 260f
    check(reveal() && inner.scrollY == 320f)
    inner.scrollY = 300f
    field.height = 40f
    field.fieldHints = FieldHints(0, 0, scrollMarginBottom = -10f)
    reveal()
    requireHybridEquals(320f, inner.scrollY, "a new line replaces the validation message")
    field.generation++
    inner.height = 240f
    check(!reveal() && inner.scrollY == 320f)
}

internal fun layOutForKeyboard(scene: SceneState, keyboard: Int, animation: Any?, layOut: Runnable) {
    val motion = scene.keyboardMotion
    animation?.let(motion::begin)
    motion.hold(WindowSample(400f, 700f, 16f, 0f, 0f, 0f, 0f, keyboard.toFloat()))
    layOut.run()
    motion.release()
}

internal fun testKeyboardMotion() {
    val scene = SceneState()
    val motion = scene.keyboardMotion
    fun node(id: Int, parent: Int) = SceneNode(id).apply {
        parentId = parent
        scene.nodes[id] = this
    }
    val root = node(1, 0).apply { clipEnabled = true }
    scene.roots = intArrayOf(root.id)
    val bar = node(2, 1)
    val list = node(3, 1).apply { flags = FLAG_SCROLLS }
    val composer = node(4, 1)
    // `height: 50%; aspect-ratio: 1`, centered.
    val square = node(6, 1)
    val field = node(5, 3).apply {
        kind = KIND_FIELD
        y = 640f
        width = 300f
        height = 40f
    }
    val focus = FieldFocus(field.id, field.generation)
    var reveals = 0
    var rows = 1000f
    motion.pad(WindowSample(400f, 800f, 16f, 0f, 0f, 24f, 0f, 0f), 24f) {}
    // Above a 24dp system bar until the keyboard is taller. A covering page passes its own inset.
    fun layOut(keyboard: Float, extra: Float = 0f, width: Float = 400f, inset: Float = maxOf(24f, keyboard)) {
        val height = 800f - inset
        motion.hold(WindowSample(width, 800f, 16f, 0f, 0f, 24f, 0f, keyboard))
        scene.revision++
        root.height = height
        root.clipH = height
        bar.height = 50f
        list.y = 50f
        list.height = height - 110f - extra
        // Rust reports content that fits as tall as its viewport.
        list.contentHeight = maxOf(rows, list.height)
        list.scrollY = list.scrollY.coerceAtMost(list.maxScrollY)
        composer.y = height - 60f - extra
        composer.height = 60f + extra
        square.width = height / 2
        square.height = height / 2
        square.x = (400f - square.width) / 2
        square.y = height / 4
        focus.reveal(scene, 0) { node, y ->
            node.moveScroll(0f, y)
            reveals++
        }
        motion.release()
    }
    fun close(expected: Float, actual: Float, message: String) =
        requireHybridTrue(kotlin.math.abs(expected - actual) < 0.01f) { "$message: expected $expected, got $actual" }
    fun shows(inset: Float, message: String) {
        close(800f - inset, composer.y + composer.height, "$message: composer bottom")
        close(composer.y, list.y + list.height, "$message: no gap above the composer")
        close(800f - inset, root.height, "$message: root")
        close(800f - inset, root.clipH, "$message: root clip")
        requireHybridTrue(bar.y == 0f && bar.height == 50f && bar.contentHeight == 0f) { "$message: the top bar stays" }
        close(root.height / 2, square.height, "$message: square height")
        close(root.height / 2, square.width, "$message: square width")
        close(root.height / 4, square.y, "$message: square top")
        close((400f - square.width) / 2, square.x, "$message: square left")
    }
    fun offset(expected: Float, message: String) = close(expected, scene.shownScrollY(list), message)
    fun stop(animation: Any) {
        motion.end(animation)
        motion.settle()
    }
    layOut(0f)
    layOut(300f)
    shows(300f, "no animation")
    offset(290f, "the field is revealed")
    layOut(0f)
    list.scrollY = 14f
    reveals = 0

    val show = Any()
    val hide = Any()
    motion.begin(show)
    layOut(300f)
    shows(24f, "before the first frame")
    offset(14f, "the reveal starts with the keyboard")
    requireHybridEquals(1, reveals, "one reveal")
    motion.move(10f)
    shows(24f, "behind the system bar")
    motion.move(162f)
    shows(162f, "opening")
    offset(152f, "the reveal follows the keyboard")
    close(290f, list.scrollY, "gestures and reports read the final offset")
    close(610f, list.maxScrollY, "gestures are limited by the final viewport")
    close(500f, motion.settled { root.height }, "a read between frames sees the final layout")
    shows(162f, "after that read")
    layOut(300f, extra = 20f)
    shows(162f, "an edit while opening")
    layOut(300f)

    val shown = scene.shownScrollY(list)
    motion.end(show)
    motion.begin(hide)
    motion.settle()
    shows(162f, "reversed")
    layOut(0f)
    shows(162f, "reversed layout")
    offset(shown, "a reversal leaves the rows in place")
    // Halfway from 162 to the system bar.
    motion.move(93f)
    offset((shown + list.scrollY) / 2f, "a reversal ends at the final offset")
    stop(hide)
    shows(24f, "hidden")

    // Android starts a reversed opening from the bottom, below where the closing stopped.
    motion.begin(show)
    layOut(300f)
    stop(show)
    shows(300f, "shown")
    motion.begin(hide)
    layOut(0f)
    list.scrollY = 14f
    motion.move(280f)
    motion.end(hide)
    motion.begin(show)
    layOut(300f, extra = 40f)
    motion.move(0f)
    shows(24f, "opening again")
    offset(14f, "the second reveal starts again too")
    close(60f, composer.height, "a composer that grew keeps its height")
    motion.move(162f)
    shows(162f, "opening again halfway")
    close(80f, composer.height, "a composer grows with the keyboard")
    stop(show)
    layOut(300f)

    list.scrollY = list.maxScrollY
    motion.begin(hide)
    layOut(0f)
    motion.move(150f)
    shows(150f, "closing")
    offset(rows - list.height, "closing: the end of the rows stays at the end")
    stop(hide)
    shows(24f, "closed")

    // One finger moves the rows and the keyboard. The end of the rows stays above the keyboard.
    fun drag(by: Float, keyboard: Float) {
        list.scrollY -= motion.dragRows(list, by)
        motion.move(keyboard)
    }
    for (returns in listOf(false, true)) {
        layOut(300f)
        list.scrollY = list.maxScrollY
        motion.dragged = list.id
        motion.begin(hide)
        layOut(0f)
        offset(610f, "the page is laid out without the keyboard")
        drag(50f, 250f)
        offset(560f, "the rows follow the finger down")
        shows(250f, "a finger on the keyboard")
        layOut(0f)
        drag(-20f, 270f)
        offset(580f, "the rows follow the finger up")
        drag(80f, 190f)
        motion.dropRows()
        if (returns) {
            motion.move(300f)
            offset(500f, "the rows stay as the keyboard comes back")
            motion.end(hide)
            motion.keyboardReturns(list) { list.scrollY = it }
            // The next drag starts before the page is laid out for the keyboard.
            list.scrollY -= 20f
            layOut(300f)
            offset(480f, "the rows stay in the page above the keyboard")
            motion.settle()
            shows(300f, "the keyboard is back")
        } else {
            motion.move(100f)
            offset(rows - list.height, "the rows end above the closing keyboard")
            stop(hide)
            offset(334f, "the final offset")
            shows(24f, "dragged away")
        }
    }
    motion.begin(hide)
    layOut(0f)
    stop(hide)

    // The rows fit until the keyboard is half open, so nothing scrolls before that.
    rows = 580f
    field.y = 500f
    layOut(0f)
    list.scrollY = 0f
    motion.begin(show)
    layOut(300f)
    motion.move(80f)
    offset(0f, "the rows still fit")
    motion.move(200f)
    val before = scene.shownScrollY(list)
    list.scrollY -= 10f
    offset(before - 10f, "a drag moves the rows at once")
    stop(show)
    offset(140f, "the reveal and the drag both remain")

    // Rows that always fit never leave their place.
    rows = 100f
    layOut(300f)
    motion.begin(hide)
    layOut(0f)
    motion.move(150f)
    list.scrollY = 50f
    offset(0f, "no blank above rows that fit")
    requireHybridEquals(0f, list.maxScrollY, "rows that fit do not scroll")
    list.scrollY = 0f
    motion.move(140f)
    layOut(0f, width = 700f)
    shows(24f, "another window size while closing")
    stop(hide)

    // A page behind the system bar rests under it, so the keyboard moves it from the first frame.
    motion.unpad()
    layOut(0f, inset = 0f)
    motion.begin(show)
    layOut(300f, inset = 300f)
    for (keyboard in listOf(0f, 12f, 162f)) {
        motion.move(keyboard)
        shows(keyboard, "a covering page at $keyboard")
    }
    stop(show)

    // The canvas continues behind a moving keyboard and ends at a still one.
    val window = WindowSample(400f, 800f, 16f, 0f, 0f, 24f, 0f, 300f)
    val edges = ArrayList<Float>()
    motion.begin(show)
    motion.pad(window, 300f) { edges.add(it.bottom) }
    stop(show)
    motion.begin(hide)
    motion.pad(window.copy(keyboard = 0f), 24f) { edges.add(it.bottom) }
    stop(hide)
    motion.pad(window, 300f) { edges.add(it.bottom) }
    motion.begin(show)
    motion.pad(window, 300f) { edges.add(it.bottom) }
    motion.unpad()
    stop(show)
    requireHybridEquals(listOf(24f, 300f, 24f, 300f, 24f), edges, "the canvas edge")
}
