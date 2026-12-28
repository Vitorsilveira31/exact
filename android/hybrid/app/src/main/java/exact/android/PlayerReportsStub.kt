@file:Suppress("UNUSED_PARAMETER")

package exact.android

import java.util.concurrent.Executor

/** No player has a handler. Callers test this, so the compiler drops the calls below. */
internal const val PLAYER_REPORTS = false
internal typealias PlayerReports = Any

internal fun playerReports(
    stories: Any?, scene: SceneState, owner: Executor, handle: () -> Long, nowMs: () -> Long, drain: () -> Unit,
): Nothing? = null

internal fun PlayerReports.watch(node: Int, generation: Int, source: String, flags: Int, position: () -> Int?) {}
internal fun PlayerReports.drop(node: Int) {}
internal fun PlayerReports.follow(node: Int, runs: Boolean, paused: Boolean) {}
internal fun PlayerReports.starts(node: Int) {}
internal fun PlayerReports.refuses(node: Int) {}
internal fun PlayerReports.loads(node: Int, length: Int) {}
internal fun PlayerReports.moves(node: Int, to: Int, back: Boolean = false) {}
internal fun PlayerReports.arrives(node: Int) {}
internal fun PlayerReports.ends(node: Int, at: Int = 0, goesOn: Boolean = false) {}
internal fun PlayerReports.fails(node: Int) {}
