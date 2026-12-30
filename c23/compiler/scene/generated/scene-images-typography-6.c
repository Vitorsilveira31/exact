// exact-scene/out/scene-images-typography.rs
#include "../scene.h"

#if EXACT_SCENE_COLOURS
// scene-images-typography.rs:672-682
struct slice_colour_role_pair_list colour_roles_roles(const struct colour_roles *self) {
    struct slice_colour_role_pair rows[] = {
        {TEXT("background-color"), self->background}, {TEXT("border-top-color"), self->top},
        {TEXT("border-right-color"), self->right},    {TEXT("border-bottom-color"), self->bottom},
        {TEXT("border-left-color"), self->left},      {TEXT("color"), self->text},
        {TEXT("-exact-tint-color"), self->tint},      {TEXT("color"), self->symbol_tint},
    };
    struct slice_colour_role_pair_list roles = {};
    for (uint32_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        if (rows[i].second != COLOUR_ROLE_NONE)
            PUSH(&roles, rows[i]);
    }
    return roles;
}
#endif

// scene-images-typography.rs:2031-2122
bool scene_role_control(enum scene_role self) {
    switch (self) {
    case SCENE_ROLE_BUTTON:
    case SCENE_ROLE_TEXTBOX:
    case SCENE_ROLE_CHECKBOX:
    case SCENE_ROLE_COMBOBOX:
    case SCENE_ROLE_GRIDCELL:
    case SCENE_ROLE_LINK:
    case SCENE_ROLE_MENUITEM:
    case SCENE_ROLE_MENUITEMCHECKBOX:
    case SCENE_ROLE_MENUITEMRADIO:
    case SCENE_ROLE_OPTION:
    case SCENE_ROLE_RADIO:
    case SCENE_ROLE_SCROLLBAR:
    case SCENE_ROLE_SEARCHBOX:
    case SCENE_ROLE_SLIDER:
    case SCENE_ROLE_SPINBUTTON:
    case SCENE_ROLE_SWITCH:
    case SCENE_ROLE_TAB:
    case SCENE_ROLE_TREEITEM:
        return true;
    default:
        return false;
    }
}

// scene-images-typography.rs:3601-3601
struct scene_metrics scene_metrics_new(float width, float height, float baseline) {
    return (struct scene_metrics){.width = width, .height = height, .baseline = baseline};
}

#if EXACT_NATIVE
// scene-images-typography.rs:3462-3462
struct scene_position scene_position_new(uint32_t node, float tx, float ty) {
    return (struct scene_position){.node = node, .tx = tx, .ty = ty};
}
#endif

// scene-images-typography.rs:3871-3871
struct scene_site scene_site_new(uint32_t node, uint32_t site) {
    return (struct scene_site){.node = node, .site = site};
}

#if EXACT_SCENE_ADMISSION
// scene-images-typography.rs:4365-4365
struct document_title document_title_new(uint32_t node) {
    return (struct document_title){.node = node};
}

// scene-images-typography.rs:4382-4382
struct scene_colour_scope scene_colour_scope_new(uint32_t node, uint32_t scheme, uint32_t accent,
                                                 uint32_t light, uint32_t dark, uint32_t caret,
                                                 uint32_t caret_light, uint32_t caret_dark) {
    return (struct scene_colour_scope){.node = node,
                                       .scheme = scheme,
                                       .accent = accent,
                                       .light = light,
                                       .dark = dark,
                                       .caret = caret,
                                       .caret_light = caret_light,
                                       .caret_dark = caret_dark};
}
#endif

#if EXACT_TIER2_TEXT
// scene-images-typography.rs:4448-4448
struct glyph_lines glyph_lines_new(uint32_t node, uint32_t flags) {
    return (struct glyph_lines){.node = node, .flags = flags};
}
#endif

#if EXACT_NATIVE
// scene-images-typography.rs:4547-4547
struct pointer_target pointer_target_new(uint32_t node, uint32_t down, uint32_t motion, uint32_t up,
                                         uint32_t wheel, uint32_t history, uint64_t history_visit) {
    return (struct pointer_target){.node = node,
                                   .down = down,
                                   .motion = motion,
                                   .up = up,
                                   .wheel = wheel,
                                   .history = history,
                                   .history_visit = history_visit};
}

// scene-images-typography.rs:4707-4707
struct keyboard_hints keyboard_hints_new(uint32_t node, uint32_t flags, int64_t rank) {
    return (struct keyboard_hints){.node = node, .flags = flags, .rank = rank};
}
#endif

#if EXACT_SCENE_ADMISSION
// scene-images-typography.rs:6490-6493
bool scene_colour_scope_validate(struct scene_colour_scope self, struct slice *error) {
    if (self.scheme > 10) {
        *error = TEXT("ColourScope.scheme outside 0..=10; publish a valid value");
        return false;
    }
    if (self.accent > 2) {
        *error = TEXT("ColourScope.accent outside 0..=2; publish a valid value");
        return false;
    }
    if (self.caret > 3) {
        *error = TEXT("ColourScope.caret outside 0..=3; publish a valid value");
        return false;
    }
    return true;
}
#endif

#if EXACT_APPLE_CANVAS || EXACT_APPLE_WORLD
// The `drawn` test of `Revision::presentable_with_canvas`: a canvas is drawn by UIKit and AppKit.
static bool scene_presentable_canvas_drawn(void *context, enum scene_kind kind) {
    const enum host *host = context;
    return (*host == HOST_UIKIT || *host == HOST_APPKIT) && kind == SCENE_KIND_CANVAS;
}

// scene-images-typography.rs:7291-7293
bool scene_revision_presentable_with_canvas(const struct scene_revision *self, enum host host,
                                            struct slice *error) {
    return scene_revision_check_presentation(self, host, scene_presentable_canvas_drawn, &host, error);
}
#endif

#if EXACT_ACCESS_SETS
// scene-images-typography.rs:7391-7391
uint64_t access_set_key(const struct access_set *self) {
    return self->node;
}

// scene-images-typography.rs:7392-7392
struct u32_u32_pair access_set_text(const struct access_set *self) {
    return (struct u32_u32_pair){self->role_offset, self->role_count};
}

// scene-images-typography.rs:7393-7393
void access_set_set_text(struct access_set *self, struct u32_u32_pair at) {
    self->role_offset = at.first;
    self->role_count = at.second;
}

// scene-images-typography.rs:7394-7394
struct access_set_list access_set_rows(const struct scene_revision *r) {
    return r->access_sets;
}

// scene-images-typography.rs:7395-7395
struct access_set_list *access_set_rows_mut(struct scene_revision *r) {
    return &r->access_sets;
}

// scene-images-typography.rs:7396-7396
struct u64_access_set_slice_pair_map access_set_of(const struct scene_sides *s) {
    return s->access_sets;
}

// scene-images-typography.rs:7397-7397
struct u64_access_set_slice_pair_map *access_set_of_mut(struct scene_sides *s) {
    return &s->access_sets;
}

// scene-images-typography.rs:7398-7398
bool access_set_validate([[maybe_unused]] const struct access_set *self,
                         [[maybe_unused]] struct slice *error) {
    return true;
}

// scene-images-typography.rs:7399-7399
bool access_set_validate_text([[maybe_unused]] const struct access_set *self,
                              [[maybe_unused]] struct slice _text, [[maybe_unused]] struct slice *error) {
    return true;
}

// scene-images-typography.rs:7386-7386
const enum scene_table ACCESS_SET_TABLE = SCENE_TABLE_ACCESS_SET;
#endif

#if EXACT_SCENE_ADMISSION
// scene-images-typography.rs:6497-6497
const enum scene_table DOCUMENT_TITLE_TABLE = SCENE_TABLE_DOCUMENT_TITLE;

// scene-images-typography.rs:6478-6478
const enum scene_table SCENE_COLOUR_SCOPE_TABLE = SCENE_TABLE_COLOUR_SCOPE;
#endif

#if EXACT_TIER2_TEXT
// scene-images-typography.rs:6566-6566
const enum scene_table GLYPH_LINES_TABLE = SCENE_TABLE_GLYPH_LINES;
#endif
