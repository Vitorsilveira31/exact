// plan/kernel-helpers/src/uses.rs
#include "helpers.h"

static const enum capability CAPABILITY_ALL_1[] = {
    CAPABILITY_MARKDOWN,    CAPABILITY_MOTION,         CAPABILITY_COLLECTIONS,   CAPABILITY_DRAG,
    CAPABILITY_SURFACES,    CAPABILITY_ROUTER,         CAPABILITY_FORMAT,        CAPABILITY_MATERIALS,
    CAPABILITY_BACKDROP,    CAPABILITY_SHARE,          CAPABILITY_DOCUMENTS,     CAPABILITY_PICKER,
    CAPABILITY_TIMELINES,   CAPABILITY_TEXT_TRANSFORM, CAPABILITY_EFFECTS,       CAPABILITY_ANIMATIONS,
    CAPABILITY_GRADIENTS,   CAPABILITY_GRID,           CAPABILITY_GEOMETRY,      CAPABILITY_SEGMENTS,
    CAPABILITY_DATASET,     CAPABILITY_TABS,           CAPABILITY_GROUPED_LISTS, CAPABILITY_IO,
    CAPABILITY_TRANSITIONS, CAPABILITY_MEDIA_PICKER,   CAPABILITY_AUTH_SESSION,  CAPABILITY_NUMERALS,
    CAPABILITY_DATES,       CAPABILITY_SQLITE,         CAPABILITY_TIPS,          CAPABILITY_SHADOWS,
    CAPABILITY_CORNERS,     CAPABILITY_ROTATE,         CAPABILITY_TEXT_STROKE,   CAPABILITY_SYMBOL_PALETTE,
    CAPABILITY_PRESENCE,
};
const struct capability_list CAPABILITY_ALL = {(void *)CAPABILITY_ALL_1, 37, 0};
const struct uses_uses USES_USES_NONE = {.value = 0};

// uses.rs:191-231
struct slice capability_name(enum capability self) {
    switch (self) {
    case CAPABILITY_MARKDOWN:
        return TEXT("markdown");
    case CAPABILITY_MOTION:
        return TEXT("motion");
    case CAPABILITY_COLLECTIONS:
        return TEXT("collections");
    case CAPABILITY_DRAG:
        return TEXT("drag");
    case CAPABILITY_SURFACES:
        return TEXT("surfaces");
    case CAPABILITY_ROUTER:
        return TEXT("router");
    case CAPABILITY_FORMAT:
        return TEXT("format");
    case CAPABILITY_MATERIALS:
        return TEXT("materials");
    case CAPABILITY_BACKDROP:
        return TEXT("backdrop");
    case CAPABILITY_SHARE:
        return TEXT("share");
    case CAPABILITY_DOCUMENTS:
        return TEXT("documents");
    case CAPABILITY_PICKER:
        return TEXT("picker");
    case CAPABILITY_TIMELINES:
        return TEXT("timelines");
    case CAPABILITY_TEXT_TRANSFORM:
        return TEXT("text_transform");
    case CAPABILITY_EFFECTS:
        return TEXT("effects");
    case CAPABILITY_ANIMATIONS:
        return TEXT("animations");
    case CAPABILITY_GRADIENTS:
        return TEXT("gradients");
    case CAPABILITY_GRID:
        return TEXT("grid");
    case CAPABILITY_GEOMETRY:
        return TEXT("geometry");
    case CAPABILITY_SEGMENTS:
        return TEXT("segments");
    case CAPABILITY_DATASET:
        return TEXT("dataset");
    case CAPABILITY_TABS:
        return TEXT("tabs");
    case CAPABILITY_GROUPED_LISTS:
        return TEXT("grouped_lists");
    case CAPABILITY_IO:
        return TEXT("io");
    case CAPABILITY_TRANSITIONS:
        return TEXT("transitions");
    case CAPABILITY_MEDIA_PICKER:
        return TEXT("media_picker");
    case CAPABILITY_AUTH_SESSION:
        return TEXT("auth_session");
    case CAPABILITY_NUMERALS:
        return TEXT("numerals");
    case CAPABILITY_DATES:
        return TEXT("dates");
    case CAPABILITY_SQLITE:
        return TEXT("sqlite");
    case CAPABILITY_TIPS:
        return TEXT("tips");
    case CAPABILITY_SHADOWS:
        return TEXT("shadows");
    case CAPABILITY_CORNERS:
        return TEXT("corners");
    case CAPABILITY_ROTATE:
        return TEXT("rotate");
    case CAPABILITY_TEXT_STROKE:
        return TEXT("text_stroke");
    case CAPABILITY_SYMBOL_PALETTE:
        return TEXT("symbol_palette");
    case CAPABILITY_PRESENCE:
        return TEXT("presence");
    }
    UNREACHABLE("every capability has a name");
}

// uses.rs:239-241
uint64_t capability_bit(enum capability self) {
    return (uint64_t)1 << self;
}

// uses.rs:253-255
struct uses_uses uses_uses_with(struct uses_uses self, enum capability capability) {
    return (struct uses_uses){self.value | capability_bit(capability)};
}

// uses.rs:264-266
bool uses_uses_has(struct uses_uses self, enum capability capability) {
    return (self.value & capability_bit(capability)) != 0;
}

// uses.rs:288-290
struct uses_uses uses_uses_beyond(struct uses_uses self, struct uses_uses linked) {
    return (struct uses_uses){self.value & ~linked.value};
}

// uses.rs:293-295
bool uses_uses_is_empty(struct uses_uses self) {
    return self.value == 0;
}
