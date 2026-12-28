package exact.android

import java.nio.ByteBuffer
import java.nio.ByteOrder

internal fun testScrollSnap() {
    val scene = SceneState()
    val buf = ByteBuffer.allocate(512).order(ByteOrder.LITTLE_ENDIAN)
    fun applyDelta() {
        repeat(4) { buf.putInt(0) }
        scene.applyDelta(buf.array().copyOf(buf.position()))
        buf.clear()
    }
    buf.putLong(1).putInt(1).put(1).putInt(1).putInt(1).putInt(0).putInt(0).putInt(4)
    fun geometry(id: Int, parent: Int, x: Float, bits: Int) {
        val port = id == 1
        val mask = MASK_GEOM or MASK_META_STR
        buf.putInt(id).put((if (port) mask or MASK_SCROLL else mask).toByte())
        buf.putInt(1).put((if (port) KIND_SCROLL else KIND_BOX).toByte()).put(ROLE_NONE.toByte())
        buf.putInt(if (port) FLAG_SCROLLS else 0).putInt(parent)
        buf.putFloat(x).putFloat(0f).putFloat(240f).putFloat(120f).put(bits.toByte())
    }
    fun metadata() {
        repeat(4) { buf.putInt(0) }
        buf.put(0)
    }
    geometry(1, 0, 0f, 32)
    buf.put(1).put(1)
    repeat(4) { buf.putFloat(0f) }
    buf.putFloat(720f).putFloat(480f).putFloat(Float.POSITIVE_INFINITY).putFloat(Float.NEGATIVE_INFINITY)
    metadata()
    repeat(3) { i ->
        geometry(i + 2, 1, i * 240f, 64)
        buf.putInt(1).put(1).put(0).put(0).putFloat(i * 240f).putFloat(0f).putFloat(240f).putFloat(120f)
        metadata()
    }
    applyDelta()
    val rail = scene.nodes.getValue(1)
    val density = 675f / 240f
    val scroller = android.widget.OverScroller(null)
    fun release(px: Int, velocity: Float, expected: Int) {
        rail.moveScroll(px / density, 32f)
        val moving = scroller.releaseScroll(scene, rail, true, velocity, 140, density)
        val end = if (moving) scroller.finalX else px
        requireHybridEquals(expected, end, "release at $px with velocity $velocity")
        if (moving) check(scroller.finalY == 90)
    }
    release(453, 0f, 675)
    release(242, 0f, 0)
    release(242, 800f, 675)
    release(940, 1200f, 1350)
    release(675, 0f, 675)
    check(scene.snapTarget(rail, false, 70f) == 70f)

    fun stop(id: Int, always: Int) {
        val x = (id - 2) * 240f
        val row = ByteBuffer.allocate(23).order(ByteOrder.LITTLE_ENDIAN)
        row.putInt(1).put(1).put(0).put(always.toByte()).putFloat(x).putFloat(0f).putFloat(240f).putFloat(120f)
        row.flip()
        scene.readSnap(id, 64, row)
    }
    fun drag(from: Int, px: Int, velocity: Float, expected: Int) {
        scene.cancelSnapSettle()
        rail.moveScroll(from / density, 32f)
        scene.beginSnap(rail, true, scroller, density)
        release(px, velocity, expected)
    }
    drag(0, 100, 8000f, 1350) // `normal` lets a fast fling pass a card.
    stop(3, 1)
    drag(0, 100, 8000f, 675)
    drag(1350, 1250, -8000f, 675)
    drag(675, 775, 8000f, 1350) // The card the drag leaves does not stop it.
    drag(674, 775, 8000f, 1350) // Nor when a pixel's rounding left it just short.
    drag(673, 775, 8000f, 675) // Two display pixels are outside the rounding allowance.
    fun interrupt(offset: Int, expected: Int) {
        rail.moveScroll(offset / density, 32f)
        scroller.startScroll(400, 90, scroller.finalX - 400, 0)
        scene.beginSnap(rail, true, scroller, density)
        release(450, 8000f, expected)
    }
    drag(0, 100, 8000f, 675)
    interrupt(400, 1350)
    drag(0, 100, 2300f, 675) // The fling lands exactly on the stop without a correction.
    interrupt(400, 1350)
    drag(0, 100, 8000f, 675)
    interrupt(0, 675) // The app moved the strip.
    // A finger that turned back flicks from where it lifts, so the stop it left is ahead again.
    drag(675, 300, 8000f, 675)
    interrupt(400, 1350) // The stop on the way counts once.
    // A quick flick turns to the next card, although it ends short of halfway.
    fun flicks() {
        drag(0, 40, 750f, 675)
        drag(675, 715, 750f, 1350)
        drag(675, 635, -750f, 0)
        drag(675, 900, -750f, 675)
        drag(1350, 1340, 750f, 1350)
        drag(0, 40, 650f, 0) // A slow drag goes to the nearest card.
        drag(0, 380, 0f, 675)
    }
    flicks()
    stop(3, 0)
    flicks()
    drag(0, 40, 750f, 675)
    interrupt(400, 1350) // Five flicks turn five cards.
    rail.moveScroll(120f, 32f)
    check(scroller.releaseScroll(scene, rail, true, 0f, 140, density))
    check(scroller.finalX == 0) // Exact tie at half a pixel.

    buf.putLong(2).putInt(1).put(0).putInt(1).putInt(1).putInt(1).putInt(3).putInt(0).putInt(0)
    applyDelta()
    release(453, 0f, 0)
    buf.putLong(3).putInt(1).put(0).putInt(1).putInt(1).putInt(0).putInt(0).putInt(1)
    geometry(1, 0, 0f, 0)
    buf.putFloat(720f).putFloat(480f).putFloat(Float.POSITIVE_INFINITY).putFloat(Float.NEGATIVE_INFINITY)
    metadata()
    applyDelta()
    release(453, 0f, 453)
    release(242, 800f, 442)

    // The 120-point port has 90 points left after padding, so proximity reaches 30 points.
    buf.put(2).put(0).putFloat(10f).putFloat(0f).putFloat(20f).putFloat(0f)
    buf.flip()
    scene.readSnap(1, 32, buf)
    fun area(owner: Int, align: Int, height: Float, stop: Byte = 0) {
        buf.clear()
        buf.putInt(owner).put(0).put(align.toByte()).put(stop).putFloat(0f).putFloat(200f).putFloat(20f).putFloat(height)
        buf.flip()
        scene.readSnap(2, 64, buf)
    }
    area(1, 3, 30f)
    rail.moveScroll(12f, 130f)
    check(scroller.releaseScroll(scene, rail, false, 0f, 50, 1f))
    check(scroller.finalY == 160 && scroller.finalX == 12)
    check(scene.snapTarget(rail, false, 129f) == 129f)
    area(1, 2, 30f)
    check(scene.snapTarget(rail, false, 140f) == 130f)
    area(1, 1, 150f)
    check(scene.snapTarget(rail, false, 210f) == 210f)
    check(scene.snapTarget(rail, false, 260f) == 250f)
    area(1, 1, 30f, 1)
    rail.moveScroll(12f, 190f)
    scene.beginSnap(rail, false, scroller, 1f)
    rail.moveScroll(12f, 100f)
    check(scroller.releaseScroll(scene, rail, false, 800f, 50, 1f))
    check(scroller.finalY == 300) // Outside proximity, the native fling continues.
    scroller.startScroll(12, 130, 0, 170)
    rail.moveScroll(12f, 130f)
    scene.beginSnap(rail, false, scroller, 1f)
    requireHybridEquals(140f, scene.snapTarget(rail, false, 140f), "slow drag after a free fling")
    area(1, 1, 150f, 1)
    scene.beginSnap(rail, false, scroller, 1f)
    check(scene.snapTarget(rail, false, 300f) == 190f)
    rail.moveScroll(12f, 300f)
    scene.beginSnap(rail, false, scroller, 1f)
    check(scene.snapTarget(rail, false, 100f) == 250f)
    area(4, 1, 150f)
    check(scene.snapTarget(rail, false, 260f) == 260f)

    fun list(text: String, length: Int = text.length) {
        val bytes = text.encodeToByteArray()
        buf.clear()
        buf.put(2).put(3)
        repeat(4) { buf.putFloat(0f) }
        buf.putInt(length).put(bytes)
        buf.flip()
        scene.readSnap(1, 32, buf)
    }
    rail.contentHeight = 20000f
    area(1, 1, 100f)
    fun fling(from: Float, projected: Float): Float {
        rail.moveScroll(0f, from)
        scene.beginSnap(rail, false, android.widget.OverScroller(null), 1f)
        return scene.snapTarget(rail, false, projected, if (projected > from) 3000f else -3000f)
    }
    list("1 0 0 0 200 100")
    check(fling(0f, 17240f) == 17200f)
    check(fling(19880f, 2010f) == 2000f)
    check(fling(0f, 20000f) == 19880f)
    list("1 0 0 0 100 100 1 120 1 80 98 100")
    check(fling(0f, 10110f) == 10120f)
    check(fling(17200f, 10110f) == 10120f)
    list("1 1 0 0 200 100")
    check(fling(0f, 17240f) == 100f)
    check(fling(17200f, 2010f) == 17100f)
    list("1 0 10 0 200 100")
    check(fling(0f, 17240f) == 17210f)
    list("2 1 0 620 200 100")
    check(fling(2000f, 17240f) == 2100f)
    list("1 1 0 620 200 100")
    check(fling(17200f, 2010f) == 17100f)
    for (bad in listOf("1 0 0", "1 0 0 0 1", "1 0 0 0 1 NaN", "1 0 0 0 x 100")) {
        check(runCatching { list(bad) }.exceptionOrNull() is IllegalStateException)
    }
    for (length in listOf(-1, 10)) {
        check(runCatching { list("", length) }.exceptionOrNull() is IllegalStateException)
    }
}

internal fun testSnapStays() {
    val scene = SceneState()
    val buf = ByteBuffer.allocate(1024).order(ByteOrder.LITTLE_ENDIAN)
    var revision = 0L
    fun publish(
        width: Float, cards: IntRange, whole: Boolean = false, left: Float? = null, document: Int = 1, flags: Int = FLAG_SCROLLS,
    ): SceneNode {
        val renew = whole || revision == 0L
        buf.clear()
        buf.putLong(++revision).putInt(document).put(if (renew) 1 else 0).putInt(1).putInt(1).putInt(0).putInt(0)
        buf.putInt(1 + cards.count())
        fun node(id: Int, x: Float, bits: Int, port: Boolean = false) {
            val mask = MASK_GEOM or MASK_META_STR
            buf.putInt(id).put((if (port) mask or MASK_SCROLL else mask).toByte()).putInt(1)
            buf.put((if (port) KIND_SCROLL else KIND_BOX).toByte()).put(ROLE_NONE.toByte())
            buf.putInt(if (port) flags else 0).putInt(if (port) 0 else 1)
            buf.putFloat(x).putFloat(0f).putFloat(width).putFloat(120f).put(bits.toByte())
        }
        fun metadata() {
            repeat(4) { buf.putInt(0) }
            buf.put(0)
        }
        node(1, 0f, if (left == null) 34 else 38, port = true)
        left?.let(buf::putFloat)
        buf.put(1).put(1)
        repeat(4) { buf.putFloat(0f) }
        buf.putFloat(width * cards.count()).putFloat(120f)
        buf.putFloat(Float.POSITIVE_INFINITY).putFloat(Float.NEGATIVE_INFINITY)
        metadata()
        for ((i, card) in cards.withIndex()) {
            node(10 + card, i * width, 64)
            buf.putInt(1).put(1).put(0).put(1).putFloat(i * width).putFloat(0f).putFloat(width).putFloat(120f)
            metadata()
        }
        repeat(4) { buf.putInt(0) }
        scene.applyDelta(buf.array().copyOf(buf.position()))
        return scene.nodes.getValue(1)
    }
    fun expect(x: Float, rail: SceneNode, what: String) = requireHybridEquals(x, rail.scrollX, what)
    publish(240f, 0..2).moveScroll(240f, 0f)
    expect(400f, publish(400f, 0..2), "wider pages")
    check(scene.queueScrollWrites(null, 0)?.keys == setOf(1)) { "the app does not hear of the new offset" }
    check(scene.queueScrollWrites(null, 0) == null) { "the app hears of one move twice" }
    expect(240f, publish(240f, 0..2, whole = true), "narrower pages in a full scene")
    expect(480f, publish(240f, -1..2), "a page before it")
    expect(0f, publish(400f, -1..2, left = 0f), "a position that the app writes")
    scene.nodes.getValue(1).moveScroll(500f, 0f)
    scene.queueScrollWrites(null, 0)
    expect(500f, publish(410f, -1..2), "between two pages")
    check(scene.queueScrollWrites(null, 0) == null) { "the app hears of an offset that did not move" }

    val scroller = android.widget.OverScroller(null)
    fun drag(from: Float, to: Float, flags: Int = FLAG_SCROLLS): SceneNode {
        val rail = publish(240f, 0..2, whole = true, flags = flags)
        rail.moveScroll(from, 0f)
        scene.beginSnap(rail, true, scroller, 1f)
        rail.moveScroll(to, 0f)
        return rail
    }
    drag(0f, 60f)
    check(scroller.releaseScroll(scene, scene.nodes.getValue(1), true, 800f, 140, 1f) && scroller.finalX == 240)
    scene.beginGlide(scroller, 1f)
    scene.nodes.getValue(1).moveScroll(100f, 0f)
    val turning = publish(240f, -1..2)
    expect(340f, turning, "a page before it during a turn")
    requireHybridEquals(240f, turning.glideX, "a turn ends at the page it turned to")
    scene.endGlide()
    drag(240f, 240f)
    val held = publish(240f, -1..2)
    expect(480f, held, "a page before it under a finger")
    held.moveScroll(500f, 0f)
    check(scroller.releaseScroll(scene, held, true, 800f, 140, 1f))
    requireHybridEquals(720, scroller.finalX, "a flick from the page that moved")
    val mirrored = FLAG_SCROLLS or FLAG_LAYOUT_RTL
    drag(240f, 260f, mirrored)
    val longer = publish(240f, -1..2, flags = mirrored)
    expect(500f, longer, "a page after the last one of a mirrored rail")
    check(scroller.releaseScroll(scene, longer, true, 800f, 140, 1f))
    requireHybridEquals(720, scroller.finalX, "a flick after a mirrored rail grew")
    scene.cancelSnapSettle()
    publish(240f, -1..2, whole = true).moveScroll(480f, 0f)
    expect(480f, publish(400f, -1..2, whole = true, document = 2), "another document")
}
