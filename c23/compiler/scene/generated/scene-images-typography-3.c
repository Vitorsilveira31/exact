// exact-scene/out/scene-images-typography.rs
#include "../scene.h"

// Whether each host (Uikit, Painted, Appkit, in that order) presents a role.
static const bool PRESENTED_BY_HOST[SCENE_ROLE_TREEITEM + 1][3] = {
    [SCENE_ROLE_NONE] = {true, true, true},
    [SCENE_ROLE_TEXT] = {true, true, true},
    [SCENE_ROLE_HEADING] = {true, true, true},
    [SCENE_ROLE_BUTTON] = {true, true, true},
    [SCENE_ROLE_TEXTBOX] = {true, true, true},
    [SCENE_ROLE_LIST] = {true, true, true},
    [SCENE_ROLE_IMAGE] = {true, true, true},
    [SCENE_ROLE_ALERT] = {true, true, true},
    [SCENE_ROLE_ALERTDIALOG] = {true, true, true},
    [SCENE_ROLE_APPLICATION] = {false, true, true},
    [SCENE_ROLE_ARTICLE] = {false, true, true},
    [SCENE_ROLE_BANNER] = {false, true, false},
    [SCENE_ROLE_BLOCKQUOTE] = {false, true, false},
    [SCENE_ROLE_CAPTION] = {false, true, false},
    [SCENE_ROLE_CELL] = {false, true, true},
    [SCENE_ROLE_CHECKBOX] = {true, true, true},
    [SCENE_ROLE_CODE] = {false, true, true},
    [SCENE_ROLE_COLUMNHEADER] = {false, true, true},
    [SCENE_ROLE_COMBOBOX] = {true, true, true},
    [SCENE_ROLE_COMMENT] = {false, true, false},
    [SCENE_ROLE_COMPLEMENTARY] = {false, true, true},
    [SCENE_ROLE_CONTENTINFO] = {false, true, false},
    [SCENE_ROLE_DEFINITION] = {false, true, false},
    [SCENE_ROLE_DELETION] = {false, true, false},
    [SCENE_ROLE_DIALOG] = {false, true, true},
    [SCENE_ROLE_DIRECTORY] = {false, true, false},
    [SCENE_ROLE_DOCUMENT] = {false, true, false},
    [SCENE_ROLE_EMPHASIS] = {false, true, false},
    [SCENE_ROLE_FEED] = {false, true, false},
    [SCENE_ROLE_FIGURE] = {false, true, false},
    [SCENE_ROLE_FORM] = {false, true, false},
    [SCENE_ROLE_GENERIC] = {false, true, false},
    [SCENE_ROLE_GRAPHICS_DOCUMENT] = {false, true, false},
    [SCENE_ROLE_GRAPHICS_OBJECT] = {false, true, false},
    [SCENE_ROLE_GRAPHICS_SYMBOL] = {false, true, false},
    [SCENE_ROLE_GRID] = {false, true, true},
    [SCENE_ROLE_GRIDCELL] = {false, true, true},
    [SCENE_ROLE_GROUP] = {true, true, true},
    [SCENE_ROLE_INSERTION] = {false, true, false},
    [SCENE_ROLE_LINK] = {true, true, true},
    [SCENE_ROLE_LISTBOX] = {false, true, true},
    [SCENE_ROLE_LISTITEM] = {true, true, true},
    [SCENE_ROLE_LOG] = {false, true, false},
    [SCENE_ROLE_MAIN] = {false, true, true},
    [SCENE_ROLE_MARK] = {false, true, false},
    [SCENE_ROLE_MARQUEE] = {false, true, false},
    [SCENE_ROLE_MATH] = {false, true, false},
    [SCENE_ROLE_MENU] = {true, true, true},
    [SCENE_ROLE_MENUBAR] = {false, true, false},
    [SCENE_ROLE_MENUITEM] = {true, true, true},
    [SCENE_ROLE_MENUITEMCHECKBOX] = {true, true, true},
    [SCENE_ROLE_MENUITEMRADIO] = {true, true, true},
    [SCENE_ROLE_METER] = {false, true, true},
    [SCENE_ROLE_NAVIGATION] = {false, true, true},
    [SCENE_ROLE_NOTE] = {false, true, true},
    [SCENE_ROLE_OPTION] = {true, true, true},
    [SCENE_ROLE_PARAGRAPH] = {false, true, false},
    [SCENE_ROLE_PROGRESSBAR] = {true, true, true},
    [SCENE_ROLE_RADIO] = {true, true, true},
    [SCENE_ROLE_RADIOGROUP] = {true, true, true},
    [SCENE_ROLE_REGION] = {false, true, false},
    [SCENE_ROLE_ROW] = {false, true, true},
    [SCENE_ROLE_ROWGROUP] = {false, true, true},
    [SCENE_ROLE_ROWHEADER] = {false, true, true},
    [SCENE_ROLE_SCROLLBAR] = {false, true, false},
    [SCENE_ROLE_SEARCH] = {false, true, true},
    [SCENE_ROLE_SEARCHBOX] = {false, true, true},
    [SCENE_ROLE_SECTIONFOOTER] = {false, true, false},
    [SCENE_ROLE_SECTIONHEADER] = {false, true, false},
    [SCENE_ROLE_SEPARATOR] = {true, true, true},
    [SCENE_ROLE_SLIDER] = {true, true, true},
    [SCENE_ROLE_SPINBUTTON] = {true, true, true},
    [SCENE_ROLE_STATUS] = {true, true, true},
    [SCENE_ROLE_STRONG] = {false, true, false},
    [SCENE_ROLE_SUBSCRIPT] = {false, true, false},
    [SCENE_ROLE_SUGGESTION] = {false, true, false},
    [SCENE_ROLE_SUPERSCRIPT] = {false, true, false},
    [SCENE_ROLE_SWITCH] = {true, true, true},
    [SCENE_ROLE_TAB] = {true, true, true},
    [SCENE_ROLE_TABLE] = {false, true, true},
    [SCENE_ROLE_TABLIST] = {true, true, true},
    [SCENE_ROLE_TABPANEL] = {true, true, true},
    [SCENE_ROLE_TERM] = {false, true, false},
    [SCENE_ROLE_TIME] = {false, true, false},
    [SCENE_ROLE_TIMER] = {false, true, false},
    [SCENE_ROLE_TOOLBAR] = {true, true, true},
    [SCENE_ROLE_TOOLTIP] = {false, true, true},
    [SCENE_ROLE_TREE] = {false, true, true},
    [SCENE_ROLE_TREEGRID] = {false, true, false},
    [SCENE_ROLE_TREEITEM] = {false, true, true},
};

// scene-images-typography.rs:2217-2488
bool scene_role_presented(enum scene_role self, enum host host) {
    return PRESENTED_BY_HOST[self][host];
}

// scene-images-typography.rs:3473-3473
struct scene_gradient_stop scene_gradient_stop_new(float at, uint32_t rgba) {
    return (struct scene_gradient_stop){.at = at, .rgba = rgba};
}

#if EXACT_NATIVE
// scene-images-typography.rs:3499-3499
struct gradient_layer gradient_layer_new(float start_x, float start_y, float end_x, float end_y,
                                         struct gradient_ramp light, struct gradient_ramp dark) {
    return (struct gradient_layer){
        .start_x = start_x, .start_y = start_y, .end_x = end_x, .end_y = end_y, .light = light, .dark = dark};
}
#endif

// scene-images-typography.rs:3546-3546
struct removal removal_new(uint64_t key, uint32_t table) {
    return (struct removal){.key = key, .table = table};
}

// scene-images-typography.rs:3558-3558
struct scene_target scene_target_new(uint64_t revision, uint32_t node, uint32_t generation) {
    return (struct scene_target){.revision = revision, .node = node, .generation = generation};
}

// scene-images-typography.rs:3589-3589
struct acknowledgement acknowledgement_new(uint64_t session, uint64_t revision, uint32_t generation) {
    return (struct acknowledgement){.session = session, .revision = revision, .generation = generation};
}

// scene-images-typography.rs:3721-3721
struct replace replace_new(uint32_t node, uint32_t from) {
    return (struct replace){.node = node, .from = from};
}

#if EXACT_NATIVE
// scene-images-typography.rs:3734-3734
struct native_decision native_decision_new(uint64_t request, uint32_t node, uint32_t generation,
                                           uint32_t allowed) {
    return (struct native_decision){
        .request = request, .node = node, .generation = generation, .allowed = allowed};
}
#endif

// scene-images-typography.rs:3753-3753
struct scene_node scene_node_new(uint32_t node, uint32_t generation, uint32_t kind, uint32_t flags, float x,
                                 float y, float width, float height) {
    return (struct scene_node){.node = node,
                               .generation = generation,
                               .kind = kind,
                               .flags = flags,
                               .x = x,
                               .y = y,
                               .width = width,
                               .height = height};
}

// scene-images-typography.rs:3766-3766
struct scene_text scene_text_new(uint32_t node) {
    return (struct scene_text){.node = node};
}

// scene-images-typography.rs:3778-3778
struct scene_label scene_label_new(uint32_t node) {
    return (struct scene_label){.node = node};
}

// scene-images-typography.rs:3791-3791
struct scene_authored scene_authored_new(uint32_t node, uint32_t role, uint32_t state, uint32_t value) {
    return (struct scene_authored){.node = node, .role = role, .state = state, .value = value};
}

// scene-images-typography.rs:3802-3802
struct scene_font scene_font_new(uint32_t node, float size) {
    return (struct scene_font){.node = node, .size = size};
}

// scene-images-typography.rs:3816-3816
struct slop slop_new(uint32_t node, float top, float right, float bottom, float left) {
    return (struct slop){.node = node, .top = top, .right = right, .bottom = bottom, .left = left};
}

// scene-images-typography.rs:3838-3838
struct scene_entry scene_entry_new(uint64_t visit, uint32_t node, uint32_t outlet, uint32_t order,
                                   uint32_t presentation, uint32_t route, uint32_t modal_group,
                                   uint32_t column) {
    return (struct scene_entry){.visit = visit,
                                .node = node,
                                .outlet = outlet,
                                .order = order,
                                .presentation = presentation,
                                .route = route,
                                .modal_group = modal_group,
                                .column = column};
}

// scene-images-typography.rs:3841-3841
const uint32_t SCENE_ENTRY_BACK_GUARDED = (uint32_t)1 << 31;

// scene-images-typography.rs:3843-3843
bool scene_entry_back_guarded(const struct scene_entry *self) {
    return (self->order & SCENE_ENTRY_BACK_GUARDED) != 0;
}

// scene-images-typography.rs:3844-3844
bool scene_entry_presenter_live(const struct scene_entry *self) {
    return self->modal_group != 0 && (self->order & SCENE_ENTRY_PRESENTER_LIVE) != 0;
}

// scene-images-typography.rs:3846-3850
// The person hid this base page's pane. The page keeps its place in the layout.
bool scene_entry_pane_hidden(const struct scene_entry *self) {
    return (EXACT_PANE_CHOICE || !EXACT_CORE_PRODUCT) && self->modal_group == 0
           && (self->order & SCENE_ENTRY_PRESENTER_LIVE) != 0;
}

// scene-images-typography.rs:3851-3851
uint32_t scene_entry_stack_order(const struct scene_entry *self) {
    return self->order & ~(SCENE_ENTRY_BACK_GUARDED | SCENE_ENTRY_PRESENTER_LIVE);
}

// scene-images-typography.rs:3852-3855
struct scene_entry scene_entry_with_back_guarded(struct scene_entry self, bool guarded) {
    self.order = (self.order & ~SCENE_ENTRY_BACK_GUARDED) | ((uint32_t)guarded << 31);
    return self;
}

// scene-images-typography.rs:3856-3859
struct scene_entry scene_entry_with_presenter_live(struct scene_entry self, bool live) {
    self.order = (self.order & ~SCENE_ENTRY_PRESENTER_LIVE) | ((uint32_t)live << 30);
    return self;
}

// scene-images-typography.rs:3903-3903
struct scene_paint scene_paint_new(uint32_t node, uint32_t background_light, uint32_t background_dark,
                                   float top, uint32_t top_light, uint32_t top_dark, float right,
                                   uint32_t right_light, uint32_t right_dark, float bottom,
                                   uint32_t bottom_light, uint32_t bottom_dark, float left,
                                   uint32_t left_light, uint32_t left_dark, float top_left_x,
                                   float top_left_y, float top_right_x, float top_right_y,
                                   float bottom_right_x, float bottom_right_y, float bottom_left_x,
                                   float bottom_left_y) {
    return (struct scene_paint){
        .node = node,
        .background_light = background_light,
        .background_dark = background_dark,
        .top = top,
        .top_light = top_light,
        .top_dark = top_dark,
        .right = right,
        .right_light = right_light,
        .right_dark = right_dark,
        .bottom = bottom,
        .bottom_light = bottom_light,
        .bottom_dark = bottom_dark,
        .left = left,
        .left_light = left_light,
        .left_dark = left_dark,
        .top_left_x = top_left_x,
        .top_left_y = top_left_y,
        .top_right_x = top_right_x,
        .top_right_y = top_right_y,
        .bottom_right_x = bottom_right_x,
        .bottom_right_y = bottom_right_y,
        .bottom_left_x = bottom_left_x,
        .bottom_left_y = bottom_left_y,
    };
}

// scene-images-typography.rs:3916-3916
struct scene_paint_order scene_paint_order_new(uint32_t node, int64_t rank, uint32_t isolated,
                                               uint32_t policy) {
    return (struct scene_paint_order){.node = node, .rank = rank, .isolated = isolated, .policy = policy};
}

// scene-images-typography.rs:3928-3928
struct text_colour text_colour_new(uint32_t node, uint32_t light, uint32_t dark) {
    return (struct text_colour){.node = node, .light = light, .dark = dark};
}

// scene-images-typography.rs:3942-3942
struct clip_rect clip_rect_new(uint32_t node, float x, float y, float width, float height) {
    return (struct clip_rect){.node = node, .x = x, .y = y, .width = width, .height = height};
}

// scene-images-typography.rs:3955-3955
struct heading heading_new(uint32_t node, uint32_t level, float size, uint32_t weight) {
    return (struct heading){.node = node, .level = level, .size = size, .weight = weight};
}

#if EXACT_CANVAS_IMAGES
// scene-images-typography.rs:3996-3996
struct image_source image_source_new(uint32_t node, uint32_t kind) {
    return (struct image_source){.node = node, .kind = kind};
}
#endif

#if EXACT_NATIVE
// scene-images-typography.rs:4074-4074
struct scene_dialog scene_dialog_new(uint32_t node, uint32_t kind, uint32_t commanded, uint32_t closedby,
                                     uint32_t has_detents, uint32_t grabber) {
    return (struct scene_dialog){.node = node,
                                 .kind = kind,
                                 .commanded = commanded,
                                 .closedby = closedby,
                                 .has_detents = has_detents,
                                 .grabber = grabber};
}

// scene-images-typography.rs:4088-4088
struct dialog_part dialog_part_new(uint32_t node, uint32_t owner, uint32_t part, uint32_t style,
                                   uint32_t preferred) {
    return (struct dialog_part){
        .node = node, .owner = owner, .part = part, .style = style, .preferred = preferred};
}

// scene-images-typography.rs:4101-4101
struct scene_invocation scene_invocation_new(uint32_t node, uint32_t target, uint32_t command,
                                             uint32_t menu_order) {
    return (struct scene_invocation){
        .node = node, .target = target, .command = command, .menu_order = menu_order};
}

// scene-images-typography.rs:4114-4114
struct scene_effect scene_effect_new(uint32_t node, float opacity, uint32_t interactive,
                                     uint32_t disabled_styled) {
    return (struct scene_effect){
        .node = node, .opacity = opacity, .interactive = interactive, .disabled_styled = disabled_styled};
}

// scene-images-typography.rs:4130-4130
struct snap_port snap_port_new(uint32_t node, uint32_t axes, uint32_t mandatory, float padding_top,
                               float padding_right, float padding_bottom, float padding_left) {
    return (struct snap_port){.node = node,
                              .axes = axes,
                              .mandatory = mandatory,
                              .padding_top = padding_top,
                              .padding_right = padding_right,
                              .padding_bottom = padding_bottom,
                              .padding_left = padding_left};
}

// scene-images-typography.rs:4148-4148
struct snap_area snap_area_new(uint32_t node, uint32_t owner, uint32_t stop_always, uint32_t x_align,
                               uint32_t y_align, float x, float y, float width, float height) {
    return (struct snap_area){.node = node,
                              .owner = owner,
                              .stop_always = stop_always,
                              .x_align = x_align,
                              .y_align = y_align,
                              .x = x,
                              .y = y,
                              .width = width,
                              .height = height};
}

// scene-images-typography.rs:4162-4162
struct scene_href scene_href_new(uint32_t node, uint32_t external, uint32_t springload) {
    return (struct scene_href){.node = node, .external = external, .springload = springload};
}

// scene-images-typography.rs:4182-4182
struct gesture gesture_new(uint32_t node, uint32_t style_mask, float tx, float ty, float scale, float rotate,
                           float opacity, float height, uint32_t target_depth) {
    return (struct gesture){.node = node,
                            .style_mask = style_mask,
                            .tx = tx,
                            .ty = ty,
                            .scale = scale,
                            .rotate = rotate,
                            .opacity = opacity,
                            .height = height,
                            .target_depth = target_depth};
}

// scene-images-typography.rs:4201-4201
struct reorder reorder_new(uint32_t node, uint32_t role, uint32_t parent_list, uint32_t row_node,
                           uint32_t flags, uint32_t index, uint32_t id_len, float first_y) {
    return (struct reorder){.node = node,
                            .role = role,
                            .parent_list = parent_list,
                            .row_node = row_node,
                            .flags = flags,
                            .index = index,
                            .id_len = id_len,
                            .first_y = first_y};
}

// scene-images-typography.rs:4225-4225
struct chrome chrome_new(uint32_t node, uint32_t bar, uint32_t mode, uint32_t title_mode, uint32_t scroll,
                         uint32_t header, uint32_t back, uint32_t title_weight, uint32_t subtitle,
                         uint32_t implicit_backgrounds, uint32_t selected_detent, uint32_t detent_request,
                         uint32_t sheet_grabber) {
    return (struct chrome){
        .node = node,
        .bar = bar,
        .mode = mode,
        .title_mode = title_mode,
        .scroll = scroll,
        .header = header,
        .back = back,
        .title_weight = title_weight,
        .subtitle = subtitle,
        .implicit_backgrounds = implicit_backgrounds,
        .selected_detent = selected_detent,
        .detent_request = detent_request,
        .sheet_grabber = sheet_grabber,
    };
}

// scene-images-typography.rs:4242-4242
struct chrome_item chrome_item_new(uint32_t node, uint32_t route, uint32_t header, uint32_t ordinal,
                                   uint32_t flags, uint32_t results) {
    return (struct chrome_item){.node = node,
                                .route = route,
                                .header = header,
                                .ordinal = ordinal,
                                .flags = flags,
                                .results = results};
}

// scene-images-typography.rs:4253-4253
struct viewport_fit viewport_fit_new(uint32_t node, uint32_t cover) {
    return (struct viewport_fit){.node = node, .cover = cover};
}

// scene-images-typography.rs:4264-4264
struct scene_covered scene_covered_new(uint32_t node, uint32_t whole) {
    return (struct scene_covered){.node = node, .whole = whole};
}

// scene-images-typography.rs:4281-4281
struct video_media video_media_new(uint32_t node, uint32_t flags, uint32_t fit, float volume, float rate,
                                   float position) {
    return (struct video_media){
        .node = node, .flags = flags, .fit = fit, .volume = volume, .rate = rate, .position = position};
}

// scene-images-typography.rs:4293-4293
struct native_view_data native_view_data_new(uint32_t node) {
    return (struct native_view_data){.node = node};
}
#endif
