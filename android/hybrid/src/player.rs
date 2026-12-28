//! What the app hears from the players of its `video` and `audio` elements.

use exact_scene::Snapshot;

/// Set beside the `VideoMedia` flags while the app takes the time from this player.
pub const PLAYER_TICKS: u32 = 1 << 11;

/// The bits to add to the flags of a player's row.
pub(crate) fn flags(_engine: &crate::ActiveEngine, _snapshot: &Snapshot, _node: u32) -> u32 {
    #[cfg(any(exact_audio_reports, not(exact_core_product)))]
    if _snapshot.item(_node).is_some_and(|item| {
        _engine.hears_player(
            _node,
            item.node.generation,
            exact_plan::EventKind::Timeupdate,
        )
    }) {
        return PLAYER_TICKS;
    }
    0
}

#[cfg(any(exact_audio_reports, not(exact_core_product)))]
impl crate::Session {
    /// Run the app's handler for what a player did. `seconds` is a time or a length, and `source`
    /// is what the player had loaded.
    pub fn player_report(
        &mut self,
        target: exact_scene::Target,
        kind: u32,
        seconds: f64,
        source: String,
        now_ms: u64,
    ) -> bool {
        let Some(kind) = exact_scene::NativeEvent::of(kind) else {
            return false;
        };
        let event = exact_engine_api::Event::Native {
            target,
            kind,
            request: seconds.to_bits(),
            value: source,
        };
        self.run_displayed(
            target.revision,
            target.generation,
            event.into(),
            now_ms,
            false,
        )
    }
}
