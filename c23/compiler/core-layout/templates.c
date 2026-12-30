// engine/core-layout/src/templates.rs
#include "core-layout.h"

static struct grid_track_size_list_grid_auto_repeat_option_pair templates_resolve_tracks(
    struct templates_track_list tracks, float rem);

static struct length_value templates_px(float px) {
    return (struct length_value){.kind = LENGTH_VALUE_PX, .px = px};
}

static struct length_value templates_percent(int32_t n) {
    return (struct length_value){.kind = LENGTH_VALUE_AUTHORED_PERCENT,
                                 .authored_percent = authored_percentage_from_basis_points(n)};
}

static struct length_value templates_length(struct templates_length length, float rem) {
    switch (length.kind) {
    case TEMPLATES_LENGTH_LENGTH_PX:
        return templates_px(length.length_px);
    case TEMPLATES_LENGTH_LENGTH_REM:
        return templates_px(length.length_rem * rem);
    case TEMPLATES_LENGTH_LENGTH_PERCENT:
        return templates_percent(length.length_percent);
    }
    UNREACHABLE("templates length");
}

// templates.rs:43-63
struct grid_track_size templates_breadth(struct templates_breadth value, float rem) {
    switch (value.kind) {
    case TEMPLATES_BREADTH_AUTO:
        return (struct grid_track_size){.kind = GRID_TRACK_SIZE_AUTO};
    case TEMPLATES_BREADTH_MIN_CONTENT:
        return (struct grid_track_size){.kind = GRID_TRACK_SIZE_MIN_CONTENT};
    case TEMPLATES_BREADTH_MAX_CONTENT:
        return (struct grid_track_size){.kind = GRID_TRACK_SIZE_MAX_CONTENT};
    case TEMPLATES_BREADTH_PX:
        return (struct grid_track_size){.kind = GRID_TRACK_SIZE_LENGTH, .length = templates_px(value.px)};
    case TEMPLATES_BREADTH_REM:
        return (struct grid_track_size){.kind = GRID_TRACK_SIZE_LENGTH,
                                        .length = templates_px(value.rem * rem)};
    case TEMPLATES_BREADTH_PERCENT:
        return (struct grid_track_size){.kind = GRID_TRACK_SIZE_LENGTH,
                                        .length = templates_percent(value.percent)};
    case TEMPLATES_BREADTH_FR:
        return (struct grid_track_size){.kind = GRID_TRACK_SIZE_FR, .fr = value.fr};
    case TEMPLATES_BREADTH_FIT_PX:
        return (struct grid_track_size){.kind = GRID_TRACK_SIZE_FIT_CONTENT,
                                        .fit_content = templates_px(value.fit_px)};
    case TEMPLATES_BREADTH_FIT_REM:
        return (struct grid_track_size){.kind = GRID_TRACK_SIZE_FIT_CONTENT,
                                        .fit_content = templates_px(value.fit_rem * rem)};
    case TEMPLATES_BREADTH_FIT_PERCENT:
        return (struct grid_track_size){.kind = GRID_TRACK_SIZE_FIT_CONTENT,
                                        .fit_content = templates_percent(value.fit_percent)};
    case TEMPLATES_BREADTH_MIN:
        return (struct grid_track_size){.kind = GRID_TRACK_SIZE_MIN_LENGTH,
                                        .min_length = {.at = {templates_length(value.min.first, rem),
                                                              templates_length(value.min.second, rem)}}};
    }
    UNREACHABLE("templates breadth");
}

// templates.rs:65-95
static struct grid_track_size_list_grid_auto_repeat_option_pair templates_resolve_tracks(
    struct templates_track_list tracks, float rem) {
    struct grid_track_size_list fixed = {};
    struct grid_auto_repeat_option auto_repeat = {};
    EACH (track, tracks) {
        switch (track->kind) {
        case TEMPLATES_TRACK_SIZE:
            PUSH(&fixed, templates_breadth(track->size, rem));
            break;
        case TEMPLATES_TRACK_MIN_MAX: {
            struct grid_track_size_grid_track_size_pair pair = {
                templates_breadth(track->min_max.minimum, rem),
                templates_breadth(track->min_max.maximum, rem)};
            PUSH(&fixed, ((struct grid_track_size){.kind = GRID_TRACK_SIZE_MIN_MAX, .min_max = BOX(pair)}));
            break;
        }
        case TEMPLATES_TRACK_AUTO_FILL:
        case TEMPLATES_TRACK_AUTO_FIT: {
            bool fit = track->kind == TEMPLATES_TRACK_AUTO_FIT;
            struct templates_breadth min = fit ? track->auto_fit.first : track->auto_fill.first;
            struct templates_breadth_option max = fit ? track->auto_fit.second : track->auto_fill.second;
            struct grid_track_size item = templates_breadth(min, rem);
            if (max.some) {
                struct grid_track_size_grid_track_size_pair pair = {item, templates_breadth(max.value, rem)};
                item = (struct grid_track_size){.kind = GRID_TRACK_SIZE_MIN_MAX, .min_max = BOX(pair)};
            }
            if (!auto_repeat.some)
                auto_repeat = (struct grid_auto_repeat_option){true, {.at = fixed.count, .fit = fit}};
            PUSH(&auto_repeat.value.tracks, item);
            break;
        }
        }
    }
    return (struct grid_track_size_list_grid_auto_repeat_option_pair){fixed, auto_repeat};
}

// The track recipe of a template ID, resolved at the font size `rem`. The context is the map.
static struct grid_track_size_list_grid_auto_repeat_option_pair_option templates_tracks(void *context,
                                                                                        uint32_t id,
                                                                                        float rem) {
    const struct u32_templates_track_list_map *templates = context;
    struct templates_track_list *tracks = u32_templates_track_list_map_get(*templates, id);
    if (!tracks)
        return (struct grid_track_size_list_grid_auto_repeat_option_pair_option){};
    return (struct grid_track_size_list_grid_auto_repeat_option_pair_option){
        true, templates_resolve_tracks(*tracks, rem)};
}

// templates.rs:99-104
struct core_layout_driver core_layout_driver_with_tracks(struct core_layout_driver self,
                                                         struct u32_templates_track_list_map templates) {
    self.tracks = templates_tracks;
    self.tracks_context = BOX(templates);
    return self;
}

// templates.rs:107-115
bool templates_install(struct layout_driver *driver, struct u32_templates_track_list_map templates,
                       struct layout_driver **out, struct slice *error) {
    // The driver is a core layout driver when its functions are those of the core driver's trait object.
    static const struct core_layout_driver CORE_PROBE = {};
    struct layout_driver core = core_layout_driver_as_layout_driver(&CORE_PROBE);
    if (driver->retire != core.retire || driver->settle != core.settle || driver->mount != core.mount) {
        *error = TEXT("grid templates require the core layout driver");
        return false;
    }
    struct core_layout_driver *core_driver = driver->self;
    struct core_layout_driver next = core_layout_driver_with_tracks(*core_driver, templates);
    *out = BOX(core_layout_driver_as_layout_driver(BOX(next)));
    return true;
}
