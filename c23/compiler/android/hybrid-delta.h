#ifndef EXACT_ANDROID_HYBRID_DELTA_H
#define EXACT_ANDROID_HYBRID_DELTA_H
#include "../scene/scene.h"
#if EXACT_MEDIA_SEEK || EXACT_VIDEO_PICTURE || EXACT_ANDROID_FRAMES
#include "../core-engine/core-engine.h"
#endif
#if EXACT_BACK_FENCE
#include "../route/route.h"
#endif

struct hybrid_session;
struct hybrid_feedback {
    float lo, hi;
    bool across;
};
MAP(hybrid_feedback_map, uint32_t, struct hybrid_feedback, u32_order);

struct hybrid_sent {
    uint32_t generation;
    bool disabled, inert, covered, dark;
    struct u32_list children;
#if EXACT_DYNAMIC_COLOURS
    struct u32_x3 accent;
#endif
#if EXACT_CARET_COLOR
    struct u32_x3 caret;
#endif
};
MAP(hybrid_sent_map, uint32_t, struct hybrid_sent, u32_order);

struct hybrid_gesture_style {
    uint8_t mask;
    float values[6], percent[2];
};
MAP(hybrid_gesture_map, uint32_t, struct hybrid_gesture_style, u32_order);

// One loan per session, including a refresh that reuses the last scene revision (LLP 1247.000).
struct hybrid_delta {
    struct snapshot_snapshot snapshot;
    struct u8_list bytes;
    struct u32_slice_map names;
#if EXACT_BACK_FENCE
    struct u64_option back_top;
    struct u64_set back_popped;
    struct column_rect_list columns;
    bool back_guarded;
#endif
#if EXACT_MOTION_TRANSACTION
    bool still;
#endif
#if EXACT_LIST_REVEALS || EXACT_FIELD_COMMANDS
    struct u32_list commands;
#endif
#if EXACT_MEDIA_SEEK || EXACT_VIDEO_PICTURE
    struct host_command_list media_commands;
#endif
#if EXACT_ANDROID_FRAMES
    struct host_command_list frame_commands;
#endif
#if EXACT_NATIVE_VIEWS
    struct u32_set native_views;
#endif
#if EXACT_EXIT_MOTION
    struct u32_slice_pair_list leaving;
#endif
#if EXACT_VIDEO
    struct u32_set live_videos;
#endif
#if EXACT_AUDIO
    struct u8_list sent_audio;
#endif
    struct hybrid_sent_map sent;
    struct hybrid_gesture_map gestures;
    struct hybrid_feedback_map feedback;
#if EXACT_VECTORS
    struct u32_set vectors;
#endif
#if EXACT_TRANSFORMS
    struct u32_set transforms;
#endif
#if EXACT_GRADIENTS
    struct u32_bool_map gradients;
#endif
#if EXACT_BACKDROP_BLUR
    struct u32_f32_pair_list backdrops;
#endif
#if EXACT_INLINE_ATOMS
    struct u32_bool_map atoms;
#endif
#if EXACT_FIELD_DECORATIONS
    struct u32_bool_map decorations;
#endif
    uint64_t next_sequence, sequence;
    bool theme_only, need_whole, take_failed, dynamic_names, positions_ready;
};

bool hybrid_pending(const struct hybrid_session *session);
void hybrid_sent_quiet(struct hybrid_session *session, uint32_t node, const float pair[2]);
#endif
