package exact.android

/**
 * Fit the outer corners to the box, then subtract the adjacent border on each axis in place.
 * [radii] holds x and y in pixels for each corner, clockwise from the top left.
 */
internal fun insetRadii(radii: FloatArray, wPx: Float, hPx: Float, bt: Float, br: Float, bb: Float, bl: Float) {
    // Doubles, because two large radii can add up to more than a float holds.
    fun sum(a: Int, b: Int) = radii[a].toDouble() + radii[b]
    val scale = minOf(1.0, wPx / maxOf(sum(0, 2), sum(6, 4)), hPx / maxOf(sum(1, 7), sum(3, 5)))
    for (i in radii.indices) {
        val border = when (i) {
            0, 6 -> bl
            1, 3 -> bt
            2, 4 -> br
            else -> bb
        }
        radii[i] = (radii[i] * scale - border).toFloat().coerceAtLeast(0f)
    }
}
