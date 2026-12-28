package exact.android

import kotlin.math.abs

internal const val REVEAL_RESULTS = true

private const val REVEAL_END = 61

/**
 * Answers each reveal that names an action with `then=`, once (LLP 1070.000 §1). A finger, another
 * reveal or a new scene can end a scroll, so the scrollers are read on each frame until it is over.
 */
internal class RevealResults(private val page: ExactCanvasView) {
    private class Reveal(
        val ticket: Int,
        val canvas: ExactCanvasView,
        val moved: Set<Int>,
        val look: () -> List<ListStep>?,
        var places: Map<Int, Pair<Float, Float>>,
        var outcome: String?,
    ) {
        var rest = 0
    }

    private val reveals = ArrayList<Reveal>()
    private val frame = Runnable(::advance)

    /**
     * Carries out a reveal. It takes over the scrollers that it moves from the ones before it.
     * `look` is null where the target is not shown. The page and an open sheet both read a ticket,
     * and the one that shows the target answers it.
     */
    fun follow(canvas: ExactCanvasView, ticket: Int, look: () -> List<ListStep>?, reveal: () -> Unit) {
        val before = look()
        val from = before.places()
        val ahead = before.ahead()
        val glided = before.glides(canvas)
        reveal()
        val after = look()
        val to = after.places()
        val moved = ahead + from.keys.filter { it in to && from[it] != to[it] }
        for (earlier in reveals) {
            if (earlier.outcome == null && earlier.moved.any(moved::contains)) earlier.outcome = "superseded"
        }
        if (ticket == 0) return
        if (after == null && reveals.any { it.ticket == ticket }) return
        val outcome = when {
            after == null -> "removed"
            after.ahead().isNotEmpty() || after.glides(canvas) && !(glided && moved.isEmpty()) -> null
            moved.isEmpty() -> "unchanged"
            else -> "arrived"
        }
        reveals.removeAll { it.ticket == ticket }
        // The commands that came with this one end before the first answer.
        advanceNext()
        reveals.add(Reveal(ticket, canvas, moved, look, to, outcome))
    }

    /** The frames count how long a scroller rests, so each has one look at it. */
    private fun advanceNext() {
        page.removeCallbacks(frame)
        page.postOnAnimation(frame)
    }

    private fun advance() {
        val root = page.scene.roots.firstOrNull() ?: return advanceNext()
        for (reveal in reveals) if (reveal.outcome == null) {
            val now = reveal.look()
            val places = now.places()
            if (now == null) {
                reveal.outcome = "removed"
            } else if (now.any { reveal.canvas.personScrolls(it.owner.id) == true }) {
                reveal.outcome = "interrupted"
            } else if (now.glides(reveal.canvas) || places != reveal.places) {
                reveal.places = places
                reveal.rest = 0
            } else {
                // A list can measure its new rows a few frames after it stops.
                reveal.rest++
                if (now.ahead().isEmpty() && reveal.rest >= 2) reveal.outcome = "arrived"
                else if (reveal.rest >= 15) reveal.outcome = "interrupted"
            }
        }
        val done = reveals.filter { it.outcome != null }
        reveals.removeAll(done)
        if (reveals.isNotEmpty()) advanceNext()
        for (reveal in done) page.commitGesture(root, REVEAL_END, "${reveal.ticket} ${reveal.outcome}")
    }

    private fun List<ListStep>?.places() = orEmpty().associate { it.owner.id to (it.owner.scrollX to it.owner.scrollY) }

    /** The scrollers that still have to move. */
    private fun List<ListStep>?.ahead(): Set<Int> = orEmpty().filter {
        abs(it.left - it.owner.scrollX) >= 1f || abs(it.top - it.owner.scrollY) >= 1f
    }.mapTo(HashSet()) { it.owner.id }

    private fun List<ListStep>?.glides(canvas: ExactCanvasView) =
        orEmpty().any { canvas.personScrolls(it.owner.id) == false }
}

/** The page's canvas reads the commands first, so its frames bring the answers. */
internal fun ExactCanvasView.followReveal(ticket: Int, look: () -> List<ListStep>?, reveal: () -> Unit) {
    val results = scene.revealResults ?: RevealResults(this).also { scene.revealResults = it }
    results.follow(this, ticket, look, reveal)
}
