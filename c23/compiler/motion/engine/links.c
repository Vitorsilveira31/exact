// motion/src/engine/links.rs
#include "../motion.h"

// links.rs:59-88
const struct engine_links ENGINE_LINKS_ALL = {
    .name = TEXT("EngineLinks::ALL"),
    .observe = engine_observe_full,
    .advance = engine_advance_full,
    .next_change = engine_next_change_full,
    .set_visible = engine_set_visible_full,
    .set_transitions = engine_set_transitions_full,
    .set_layout_transition = engine_set_layout_transition_full,
    .spring_descriptor = engine_spring_descriptor_full,
    .spring_frames = engine_spring_frames_full,
    .set_animations = engine_set_animations_full,
    .animated = engine_animated_full,
    .play_exit = engine_play_exit_full,
    .set_animation_clock = engine_set_animation_clock_full,
    .hold_clock_joins = engine_hold_clock_joins_full,
    .join_clocks = engine_join_clocks_full,
    .set_drag_timeline = engine_set_drag_timeline_full,
    .set_animation_timeline = engine_set_animation_timeline_full,
    .set_scroll_offset = engine_set_scroll_offset_full,
    .seek_timelines = engine_seek_timelines_full,
    .play_transition = engine_play_transition_full,
    .observe_path = engine_observe_path_full,
    .begin_transform_hold = engine_begin_transform_hold_full,
    .update_transform_hold = engine_update_transform_hold_full,
    .begin_hold = engine_begin_hold_full,
    .update_hold = engine_update_hold_full,
    .hold_velocity = engine_hold_velocity_full,
    .track_hold = engine_track_hold_full,
    .end_hold = engine_end_hold_full,
};
