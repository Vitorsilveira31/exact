// engine/core-plan/src/native_tables/media.rs
#include "../core-plan.h"

static const struct event_kind_slice_pair PLAYER_EVENTS_1[] = {
    {EVENT_KIND_PLAY, TEXT("handlers.event.play")},
    {EVENT_KIND_PAUSE, TEXT("handlers.event.pause")},
    {EVENT_KIND_ENDED, TEXT("handlers.event.ended")},
    {EVENT_KIND_TIMEUPDATE, TEXT("handlers.event.timeupdate")},
    {EVENT_KIND_DURATIONCHANGE, TEXT("handlers.event.durationchange")},
};
const struct event_kind_slice_pair_list PLAYER_EVENTS = {(void *)PLAYER_EVENTS_1, 5, 0};
static const struct event_kind_slice_pair PICTURE_EVENTS_1[] = {
    {EVENT_KIND_ENTERPICTUREINPICTURE, TEXT("handlers.event.enterpictureinpicture")},
    {EVENT_KIND_LEAVEPICTUREINPICTURE, TEXT("handlers.event.leavepictureinpicture")},
    {EVENT_KIND_PICTUREINPICTUREERROR, TEXT("handlers.event.pictureinpictureerror")},
};
const struct event_kind_slice_pair_list PICTURE_EVENTS = {(void *)PICTURE_EVENTS_1, 3, 0};

// media.rs:5-9
bool media_is_audio(const struct plan *plan, const struct nodes_row *node) {
    if (node->node_type != GENERATED_NODE_TYPE_VIDEO)
        return false;
    struct slice_option tag = sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG);
    return tag.some && slice_is(tag.value, "audio");
}

// Whether the admission counts a video property, for a host that checks videos. Alpha and poster
// are not read by the Android canvas, and the start and end times are not read by UIKit or AppKit.
static bool media_video_prop_counted(enum generated_prop_id prop, enum admission_host host) {
    switch (prop) {
    case GENERATED_PROP_ID_ALPHA:
    case GENERATED_PROP_ID_POSTER:
        return host != ADMISSION_HOST_ANDROID_CANVAS;
    case GENERATED_PROP_ID_START_TIME:
    case GENERATED_PROP_ID_END_TIME:
        return host == ADMISSION_HOST_ANDROID_CANVAS;
    case GENERATED_PROP_ID_PRELOAD:
    case GENERATED_PROP_ID_CROSSORIGIN:
    case GENERATED_PROP_ID_CONTROLSLIST:
    case GENERATED_PROP_ID_DISABLEREMOTEPLAYBACK:
    case GENERATED_PROP_ID_PRESERVES_PITCH:
    case GENERATED_PROP_ID_PLAYBACK_VISIBILITY_THRESHOLD:
    case GENERATED_PROP_ID_PREFERRED_PEAK_BIT_RATE:
    case GENERATED_PROP_ID_PREFERRED_FORWARD_BUFFER_DURATION:
    case GENERATED_PROP_ID_AUTOMATICALLY_WAITS_TO_MINIMIZE_STALLING:
    case GENERATED_PROP_ID_REQUIRES_LINEAR_PLAYBACK:
    case GENERATED_PROP_ID_SHOWS_TIMECODES:
    case GENERATED_PROP_ID_ALLOWS_VIDEO_FRAME_ANALYSIS:
    case GENERATED_PROP_ID_EXITS_FULL_SCREEN_WHEN_PLAYBACK_ENDS:
    case GENERATED_PROP_ID_CAN_START_PICTURE_IN_PICTURE_AUTOMATICALLY_FROM_INLINE:
    case GENERATED_PROP_ID_PREVENTS_DISPLAY_SLEEP_DURING_VIDEO_PLAYBACK:
        return true;
    default:
        return false;
    }
}

#if !EXACT_CORE_PRODUCT
// media.rs:85-134
void media_check_video(const struct plan *plan, uint32_t node, enum admission_host host,
                       struct vm_admission *admission,
                       void (*site)(void *context, struct admission_site, struct slice), void *context) {
    if (host != ADMISSION_HOST_UI_KIT && host != ADMISSION_HOST_APP_KIT
        && host != ADMISSION_HOST_ANDROID_CANVAS)
        return;
    struct u32_list ids = bindings_range_iter(plan_node(plan, node).bindings);
    EACH (id, ids) {
        struct bindings_row b = plan_binding(plan, *id);
        if (b.kind != BINDING_KIND_PROP)
            continue;
        struct generated_prop_id_option prop = generated_prop_id_from_wire(b.id);
        if (!prop.some || !media_video_prop_counted(prop.value, host))
            continue;
        struct slice key = style_selection_ordinal(TEXT("video"), CATALOG_PROPS, b.id);
        site(context, (struct admission_site){ADMISSION_SITE_NODE_BINDING, .node_binding = {node, *id}}, key);
        vm_admission_count(admission, key, 1, false);
    }
}
#endif

// media.rs:158-161
bool media_requests_playback_controls(const struct plan *plan, struct bindings_row binding) {
    if (!bindings_row_is_prop(binding, GENERATED_PROP_ID_CONTROLS))
        return false;
    struct plan_value_option value = computed_literal_value(plan, binding);
    return !(value.some && value.value.kind == PLAN_VALUE_BOOL && !value.value.bool_);
}

// media.rs:172-174
bool media_player_event(enum event_kind event) {
    EACH (row, PLAYER_EVENTS)
        if (row->first == event)
            return true;
    return false;
}

// media.rs:192-194
bool media_picture_event(enum event_kind event) {
    EACH (row, PICTURE_EVENTS)
        if (row->first == event)
            return true;
    return false;
}

// media.rs:254-256
bool media_unmoved_audio(const struct plan *plan, const struct nodes_row *node) {
    EACH (b, sites_node_bindings(plan, node))
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_CURRENT_TIME))
            return false;
    return true;
}

// Whether a binding of a foreground player is one the player can carry.
static bool media_foreground_binding(const struct plan *plan, struct bindings_row b) {
    if (b.kind != BINDING_KIND_PROP)
        return true;
    struct generated_prop_id_option prop = generated_prop_id_from_wire(b.id);
    if (!prop.some)
        return false;
    switch (prop.value) {
    case GENERATED_PROP_ID_SEMANTIC_TAG:
    case GENERATED_PROP_ID_SRC:
    case GENERATED_PROP_ID_PAUSED:
    case GENERATED_PROP_ID_AUTOPLAY:
    case GENERATED_PROP_ID_LOOP:
    case GENERATED_PROP_ID_MUTED:
    case GENERATED_PROP_ID_VOLUME:
    case GENERATED_PROP_ID_PLAYBACK_RATE:
    case GENERATED_PROP_ID_CURRENT_TIME:
    case GENERATED_PROP_ID_ID:
    case GENERATED_PROP_ID_TEST_ID:
    case GENERATED_PROP_ID_ACCESSIBILITY_LABEL:
    case GENERATED_PROP_ID_MEDIA_TITLE:
    case GENERATED_PROP_ID_MEDIA_ARTIST:
    case GENERATED_PROP_ID_MEDIA_ALBUM:
    case GENERATED_PROP_ID_MEDIA_ARTWORK:
        return true;
    case GENERATED_PROP_ID_CONTROLS:
        return !media_requests_playback_controls(plan, b);
    default:
        return false;
    }
}

// media.rs:259-280
bool media_foreground_audio(const struct plan *plan, const struct nodes_row *node) {
    // Only an app that is built for this plan can carry the foreground player.
#if (EXACT_IOS || EXACT_ANDROID) && !EXACT_AUDIO
    return false;
#endif
    EACH (id, handlers_range_iter(node->handlers)) {
        enum event_kind event = plan_handler(plan, *id)->event;
        if (event != EVENT_KIND_ERROR && !media_player_event(event))
            return false;
    }
    EACH (b, sites_node_bindings(plan, node))
        if (!media_foreground_binding(plan, *b))
            return false;
    return true;
}
