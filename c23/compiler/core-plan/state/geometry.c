// engine/core-plan/src/state/geometry.rs
#include "../core-plan.h"

static const struct slice AREAS_1[] = {TEXT("auxiliaryTopLeftArea"), TEXT("auxiliaryTopRightArea")};
static const struct slice_list AREAS = {(void *)AREAS_1, 2, 0};
static const struct slice GEOMETRY_AXES_1[] = {TEXT("x"), TEXT("y"), TEXT("width"), TEXT("height")};
const struct slice_list GEOMETRY_AXES = {(void *)GEOMETRY_AXES_1, 4, 0};
static const struct slice EDGES_1[] = {TEXT("top"), TEXT("right"), TEXT("bottom"), TEXT("left")};
const struct slice_list EDGES = {(void *)EDGES_1, 4, 0};

static const struct slice_x4 AXIS_NAMES = {{TEXT("x"), TEXT("y"), TEXT("width"), TEXT("height")}};
static const struct slice_x4 EDGE_NAMES = {{TEXT("top"), TEXT("right"), TEXT("bottom"), TEXT("left")}};
static const struct slice_x2 SIZE_NAMES = {{TEXT("width"), TEXT("height")}};
static const struct slice BAR_EDGE_KINDS[] = {TEXT(""), TEXT("unspecified"), TEXT("leading"),
                                              TEXT("trailing")};
static const struct slice KEYBOARD_GUIDE_KEYS[] = {TEXT("guide"), TEXT("docked"), TEXT("near"), TEXT("away")};

static struct i32_x4 geometry_floating_overlap(struct f64_x4 arg0, struct f64_x4 arg1);
static struct slice_u32_pair_list geometry_named_fields(const struct plan *plan, uint32_t ty);
static struct size_option geometry_view_region(struct slice name);
static bool geometry_any_wants(const struct plan *plan, struct slice group, struct slice name);

// A float as Rust's `as i32` gives it: truncated, saturated at both ends, NaN is zero.
static int32_t geometry_i32_of(double v) {
    if (v >= 2147483647.0)
        return INT32_MAX;
    if (v <= -2147483648.0)
        return INT32_MIN;
    if (v > -2147483648.0 && v < 2147483647.0)
        return (int32_t)v;
    return 0;
}

// geometry.rs:50-65
void keyboard_follow(struct keyboard *self, const struct native_band *owner, struct f64_x4 arg2) {
    double x = arg2.at[0], y = arg2.at[1], w = arg2.at[2], h = arg2.at[3];
    struct f64_x4 rect = {{owner->keyboard_frame.at[0], owner->keyboard_frame.at[1],
                           owner->keyboard_frame.at[2], owner->keyboard_frame.at[3]}};
    struct f64_x4 guide;
    if (owner->keyboard_kind == 1) {
        guide = (struct f64_x4){{x, y + h, w, 0.}};
    } else if (owner->keyboard_kind == 2 || owner->keyboard_kind == 3) {
        guide = rect;
    } else {
        return;
    }
    self->guide = (struct f64_x4_option){true, guide};
    self->docked = owner->keyboard_kind == 2;
    self->tracking = owner->keyboard_tracking != 0
                         ? (struct u8_x2_option){true, {{owner->keyboard_near, owner->keyboard_away}}}
                         : (struct u8_x2_option){};
    struct i32_x4 followed = {};
    if (owner->keyboard_kind == 2)
        followed = (struct i32_x4){{0, 0, self->bottom, 0}};
    else if (owner->keyboard_kind == 3)
        followed = geometry_floating_overlap(arg2, rect);
    self->followed = (struct i32_x4_option){true, followed};
}

// One axis of a floating overlap: the keyboard enters from the low side or from the high side.
static struct i32_x2 geometry_overlap_axis(double start, double end, double low, double high) {
    bool from_low = low <= start, to_high = high >= end;
    if (from_low && !to_high)
        return (struct i32_x2){{geometry_i32_of((high - start) * 64. + 0.5), 0}};
    if (!from_low && to_high)
        return (struct i32_x2){{0, geometry_i32_of((end - low) * 64. + 0.5)}};
    return (struct i32_x2){};
}

// A floating keyboard can enter through two adjacent edges. Covering a
// whole axis enters from neither side of that axis.
// geometry.rs:70-85
static struct i32_x4 geometry_floating_overlap(struct f64_x4 arg0, struct f64_x4 arg1) {
    double x = arg0.at[0], y = arg0.at[1], w = arg0.at[2], h = arg0.at[3];
    double kx = arg1.at[0], ky = arg1.at[1], kw = arg1.at[2], kh = arg1.at[3];
    if (w <= 0. || h <= 0. || x >= kx + kw || y >= ky + kh || kx >= x + w || ky >= y + h)
        return (struct i32_x4){};
    struct i32_x2 horizontal = geometry_overlap_axis(x, x + w, kx, kx + kw);
    struct i32_x2 vertical = geometry_overlap_axis(y, y + h, ky, ky + kh);
    return (struct i32_x4){{vertical.at[0], horizontal.at[1], vertical.at[1], horizontal.at[0]}};
}

// geometry.rs:87-92
static struct slice_u32_pair_list geometry_named_fields(const struct plan *plan, uint32_t ty) {
    struct slice_u32_pair_list out = {};
    const struct types_row *row = plan_type(plan, ty);
    for (uint32_t i = 0; i < row->fields.len; i++) {
        const struct fields_row *field = plan_field(plan, row->fields.start + i);
        PUSH(&out, ((struct slice_u32_pair){plan_str(plan, field->name), field->ty}));
    }
    return out;
}

// geometry.rs:95-103
static struct size_option geometry_view_region(struct slice name) {
    if (slice_is(name, "layoutMargins"))
        return (struct size_option){true, 0};
    if (slice_is(name, "layoutMarginsCorners"))
        return (struct size_option){true, 1};
    if (slice_is(name, "readableContent"))
        return (struct size_option){true, 2};
    if (slice_is(name, "readableContentCorners"))
        return (struct size_option){true, 3};
    return (struct size_option){};
}

// The axes of a guide that a measurement reports: x is 1 and y is 2.
static uint8_t geometry_origin_axes(const struct plan *plan, uint32_t guide) {
    uint8_t axes = 0;
    struct slice_u32_pair_list fields = geometry_named_fields(plan, guide);
    EACH (field, fields) {
        if (slice_is(field->first, "x"))
            axes |= 1;
        else if (slice_is(field->first, "y"))
            axes |= 2;
    }
    return axes;
}

// The bits that one field of a family's record says about what the view measures.
static uint8_t geometry_measurement_bits(const struct plan *plan, struct slice name, uint32_t ty) {
    if (slice_is(name, "adjustedContentInset"))
        return 1;
    if (slice_is(name, "readableContentGuide"))
        return 2;
    if (slice_is(name, "frameLayoutGuide"))
        return 2 | (geometry_origin_axes(plan, ty) << 3);
    if (slice_is(name, "contentLayoutGuide"))
        return 4 | (geometry_origin_axes(plan, ty) << 5);
    struct size_option index = geometry_view_region(name);
    return index.some ? 1 | (4 << index.value) : 0;
}

// Only a mounted view knows its own margins and readable layout guide.
// Keep these observations separate from controller-based layout inputs.
// geometry.rs:107-135
uint8_t geometry_measurement_fields(const struct plan *plan, const struct resources_row *row,
                                    struct slice family) {
    if (!slice_is(plan_str(plan, row->source), "exactGeometry"))
        return 0;
    struct slice_u32_pair_list fields = geometry_named_fields(plan, row->ty);
    struct u32_option elem = {};
    EACH (field, fields) {
        if (slice_equal(field->first, family)) {
            elem = plan_type(plan, field->second)->elem;
            break;
        }
    }
    if (!elem.some)
        return 0;
    uint8_t mask = 0;
    struct slice_u32_pair_list named = geometry_named_fields(plan, elem.value);
    EACH (field, named)
        mask |= geometry_measurement_bits(plan, field->first, field->second);
    return mask;
}

// geometry.rs:137-141
bool geometry_hierarchy(const struct plan *plan) {
    EACH (row, plan->resources) {
        if (slice_is(plan_str(plan, row->source), "exactNativeChain"))
            return true;
    }
    return false;
}

// geometry.rs:149-158
bool geometry_wants(const struct plan *plan, const struct resources_row *row, struct slice group,
                    struct slice name) {
    if (!slice_is(plan_str(plan, row->source), "exactGeometry"))
        return false;
    struct slice_u32_pair_list fields = geometry_named_fields(plan, row->ty);
    EACH (field, fields) {
        if (!slice_equal(field->first, group))
            continue;
        struct u32_option elem = plan_type(plan, field->second)->elem;
        if (elem.some && plan_field_index(plan, elem.value, name).some)
            return true;
    }
    return false;
}

// geometry.rs:160-164
static bool geometry_any_wants(const struct plan *plan, struct slice group, struct slice name) {
    EACH (row, plan->resources) {
        if (geometry_wants(plan, row, group, name))
            return true;
    }
    return false;
}

// geometry.rs:188-193
bool geometry_wants_guide(const struct plan *plan, const struct resources_row *row) {
    for (size_t i = 0; i < 4; i++) {
        if (geometry_wants(plan, row, TEXT("keyboard"), KEYBOARD_GUIDE_KEYS[i]))
            return true;
    }
    return geometry_wants(plan, row, TEXT("observations"), TEXT("keyboardUndocked"));
}

// geometry.rs:199-204
bool geometry_reads_resource(const struct plan *plan, struct slice source, struct slice_list names) {
    EACH (row, plan->resources) {
        if (!slice_equal(plan_str(plan, row->source), source))
            continue;
        struct slice_u32_pair_list fields = geometry_named_fields(plan, row->ty);
        EACH (field, fields) {
            if (slice_list_has(names, field->first))
                return true;
        }
    }
    return false;
}

// geometry.rs:214-237
struct geometry_insets geometry_insets(const struct plan *plan) {
    struct geometry_insets reads = {};
    EACH (row, plan->resources) {
        if (!slice_is(plan_str(plan, row->source), "exactGeometry"))
            continue;
        struct slice_u32_pair_list fields = geometry_named_fields(plan, row->ty);
        EACH (field, fields) {
            if (slice_is(field->first, "regions")) {
                reads.reserved = true;
            } else if (slice_is(field->first, "observations")) {
                reads.observations = true;
                struct u32_option elem = plan_type(plan, field->second)->elem;
                bool corners = false;
                if (elem.some) {
                    struct slice_u32_pair_list inner = geometry_named_fields(plan, elem.value);
                    EACH (member, inner)
                        corners |= slice_is(member->first, "safeAreaCorners")
                                   || geometry_view_region(member->first).some;
                }
                reads.regions |= corners;
            }
        }
    }
    return reads;
}

// geometry.rs:240-244
bool state_geometry_geometry_keyboard(const struct plan *plan) {
    return geometry_reads_resource(plan, TEXT("exactGeometry"), LIST_OF(struct slice_list, TEXT("keyboard")))
           || geometry_any_wants(plan, TEXT("observations"), TEXT("keyboard"))
           || geometry_any_wants(plan, TEXT("observations"), TEXT("keyboardUndocked"));
}

// geometry.rs:255-269
struct plan_value_option geometry_projection_optional(
    struct geometry_projection self, uint32_t ty, bool available,
    struct plan_value_option (*read)(void *context, uint32_t), void *context) {
    if (!available && !self.checking)
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_OPTION}};
    const struct types_row *row = plan_type(self.plan, ty);
    if (row->kind != TYPE_KIND_OPTION || !row->elem.some)
        return (struct plan_value_option){};
    uint32_t inner = row->elem.value;
    struct plan_value_option value = read(context, inner);
    if (!value.some)
        return (struct plan_value_option){};
    return geometry_projection_wrap(self, inner, available, value.value);
}

// geometry.rs:273-279
struct plan_value_option geometry_projection_wrap(struct geometry_projection self, uint32_t inner,
                                                  bool available, struct plan_value value) {
    if (available)
        return (struct plan_value_option){true, plan_value_some(value)};
    if (plan_value_conforms(&value, self.plan, inner))
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_OPTION}};
    return (struct plan_value_option){};
}

// The fields of one `numbers` record: each name takes the value at its position.
struct numbers_read {
    const struct slice *names;
    const double *values;
    size_t count;
};

static struct plan_value_option geometry_numbers_read(void *context, struct slice name, uint32_t ty) {
    (void)ty;
    const struct numbers_read *read = context;
    for (size_t i = 0; i < read->count; i++) {
        if (slice_equal(read->names[i], name))
            return (struct plan_value_option){true, {.kind = PLAN_VALUE_NUMBER, .number = read->values[i]}};
    }
    return (struct plan_value_option){};
}

// geometry.rs:283-293
struct plan_value_option geometry_numbers_2(const struct plan *plan, uint32_t ty, struct slice_x2 names,
                                            struct f64_x2 values) {
    struct numbers_read read = {names.at, values.at, 2};
    return viewport_project_record(4, plan, ty, geometry_numbers_read, &read);
}

// geometry.rs:283-293
struct plan_value_option geometry_numbers_4(const struct plan *plan, uint32_t ty, struct slice_x4 names,
                                            struct f64_x4 values) {
    struct numbers_read read = {names.at, values.at, 4};
    return viewport_project_record(4, plan, ty, geometry_numbers_read, &read);
}

// geometry.rs:295-297
double geometry_points(int32_t units) {
    return (double)units / 64.;
}

// The reader of the keyboard record: the state of the keyboard, and the arguments of its fields.
struct keyboard_fields {
    struct geometry_projection fields;
    struct keyboard_option keys;
    struct i32_x4 rect;
    struct f64_x4_option guide;
    struct u8_x2_option tracking;
};

// The edges of a keyboard's proximity or distance: bit i is set for edge i.
struct keyboard_track {
    const struct plan *plan;
    uint8_t mask;
};

static struct plan_value_option keyboard_edge_field(void *context, struct slice edge, uint32_t ty) {
    (void)ty;
    const struct keyboard_track *track = context;
    for (uint32_t i = 0; i < EDGES.count; i++) {
        if (slice_equal(EDGES.at[i], edge))
            return (struct plan_value_option){true,
                                              {.kind = PLAN_VALUE_BOOL, .bool_ = (track->mask >> i) & 1}};
    }
    return (struct plan_value_option){};
}

static struct plan_value_option keyboard_track_read(void *context, uint32_t ty) {
    const struct keyboard_track *track = context;
    return viewport_project_record(4, track->plan, ty, keyboard_edge_field, (void *)track);
}

static struct plan_value_option keyboard_docked(void *context, uint32_t ty) {
    (void)ty;
    const struct keyboard_fields *k = context;
    return (struct plan_value_option){
        true, {.kind = PLAN_VALUE_BOOL, .bool_ = k->keys.some && k->keys.value.docked}};
}

static struct plan_value_option keyboard_guide(void *context, uint32_t ty) {
    const struct keyboard_fields *k = context;
    struct f64_x4 guide = k->guide.some ? k->guide.value : (struct f64_x4){};
    return geometry_numbers_4(k->fields.plan, ty, AXIS_NAMES, guide);
}

static struct plan_value_option keyboard_occupancy(void *context, uint32_t ty) {
    const struct keyboard_fields *k = context;
    struct f64_x4 values = {{geometry_points(k->rect.at[0]), geometry_points(k->rect.at[1]),
                             geometry_points(k->rect.at[2]), geometry_points(k->rect.at[3])}};
    return geometry_numbers_4(k->fields.plan, ty, AXIS_NAMES, values);
}

static struct plan_value_option keyboard_field(void *context, struct slice name, uint32_t field) {
    struct keyboard_fields *k = context;
    if (slice_is(name, "docked"))
        return geometry_projection_optional(k->fields, field, true, keyboard_docked, k);
    if (slice_is(name, "guide"))
        return geometry_projection_optional(k->fields, field, k->guide.some, keyboard_guide, k);
    if (slice_is(name, "occupancy"))
        return geometry_projection_optional(k->fields, field, true, keyboard_occupancy, k);
    if (slice_in(name, "near", "away")) {
        bool away = slice_is(name, "away");
        struct keyboard_track track = {k->fields.plan, k->tracking.some ? k->tracking.value.at[away] : 0};
        return geometry_projection_optional(k->fields, field, k->tracking.some, keyboard_track_read, &track);
    }
    return (struct plan_value_option){};
}

static struct plan_value_option keyboard_inner(void *context, uint32_t inner) {
    struct keyboard_fields *k = context;
    return viewport_project_record(4, k->fields.plan, inner, keyboard_field, k);
}

// geometry.rs:302-328
struct plan_value_option state_geometry_keyboard(struct geometry_projection fields, uint32_t ty,
                                                 struct keyboard_option keys) {
    struct keyboard_fields k = {
        fields,
        keys,
        keys.some ? keys.value.occupancy : (struct i32_x4){},
        keys.some ? keys.value.guide : (struct f64_x4_option){},
        keys.some ? keys.value.tracking : (struct u8_x2_option){},
    };
    return geometry_projection_optional(fields, ty, keys.some, keyboard_inner, &k);
}

// The state of one resource's reading, as the fields of its record.
struct project_context {
    struct geometry_projection fields;
    const struct geometry_reading *reading;
    bool available;
    struct f64_x4 frame;
};

// A family of observations, with the band it reports (if any) for its edges.
struct observation_band {
    const struct project_context *p;
    struct i32_x4_option band;
};

// A chrome auxiliary area: the first or the second, as the record names it.
struct project_area {
    const struct project_context *p;
    bool right;
};

static struct f64_x4 project_widen(struct f32_x4 v) {
    return (struct f64_x4){{v.at[0], v.at[1], v.at[2], v.at[3]}};
}

static struct plan_value_option project_frame(void *context, uint32_t ty) {
    const struct project_context *p = context;
    return geometry_numbers_4(p->fields.plan, ty, AXIS_NAMES, p->frame);
}

static struct plan_value_option project_size(void *context, uint32_t ty) {
    const struct project_context *p = context;
    struct f64_x2 values = {{p->frame.at[2], p->frame.at[3]}};
    return geometry_numbers_2(p->fields.plan, ty, SIZE_NAMES, values);
}

static struct plan_value_option project_owner_size(void *context, uint32_t ty) {
    const struct project_context *p = context;
    struct i32_x2 size = p->reading->owner_size.some ? p->reading->owner_size.value : (struct i32_x2){};
    struct f64_x2 values = {{geometry_points(size.at[0]), geometry_points(size.at[1])}};
    return geometry_numbers_2(p->fields.plan, ty, SIZE_NAMES, values);
}

static struct plan_value_option observation_edges(void *context, uint32_t ty) {
    const struct observation_band *ob = context;
    struct i32_x4 band = ob->band.some ? ob->band.value : (struct i32_x4){};
    struct f64_x4 values = {{geometry_points(band.at[0]), geometry_points(band.at[1]),
                             geometry_points(band.at[2]), geometry_points(band.at[3])}};
    return geometry_numbers_4(ob->p->fields.plan, ty, EDGE_NAMES, values);
}

static struct plan_value_option project_observation(void *context, struct slice family, uint32_t edges) {
    const struct project_context *p = context;
    const struct geometry_reading *r = p->reading;
    struct i32_x4_option band = {};
    if (slice_is(family, "safeArea"))
        band = r->safe;
    else if (slice_is(family, "safeAreaCorners"))
        band = r->safe_corners;
    else if (slice_is(family, "systemMinimumLayoutMargins"))
        band = r->minimum;
    else if (slice_is(family, "keyboard")) {
        if (r->keyboard.some)
            band = (struct i32_x4_option){true, {{0, 0, r->keyboard.value.bottom, 0}}};
    } else if (slice_is(family, "readableContentGuide"))
        band = r->guide;
    else if (slice_is(family, "keyboardUndocked"))
        band = r->keyboard.some ? r->keyboard.value.followed : (struct i32_x4_option){};
    else if (slice_is(family, "bar"))
        band = r->bar;
    else {
        struct size_option index = geometry_view_region(family);
        if (!index.some)
            return (struct plan_value_option){};
        if (r->regions.some)
            band = (struct i32_x4_option){true, r->regions.value.at[index.value]};
    }
    struct observation_band ob = {p, band};
    return geometry_projection_optional(p->fields, edges, band.some, observation_edges, &ob);
}

static struct plan_value_option project_observations(void *context, uint32_t ty) {
    const struct project_context *p = context;
    return viewport_project_record(4, p->fields.plan, ty, project_observation, (void *)p);
}

static struct plan_value_option project_scroll_field(void *context, struct slice field, uint32_t ty) {
    const struct project_context *p = context;
    const struct plan *plan = p->fields.plan;
    if (slice_equal(field, VISIBLE_FIELD))
        return visible_keys(plan, ty, p->reading->visible);
    struct f32_x4_x3 scroll = p->reading->scroll.some ? p->reading->scroll.value : (struct f32_x4_x3){};
    if (slice_is(field, "adjustedContentInset"))
        return geometry_numbers_4(plan, ty, EDGE_NAMES, project_widen(scroll.at[0]));
    if (slice_is(field, "frameLayoutGuide"))
        return geometry_numbers_4(plan, ty, AXIS_NAMES, project_widen(scroll.at[1]));
    if (slice_is(field, "contentLayoutGuide"))
        return geometry_numbers_4(plan, ty, AXIS_NAMES, project_widen(scroll.at[2]));
    return (struct plan_value_option){};
}

static struct plan_value_option project_scroll(void *context, uint32_t ty) {
    const struct project_context *p = context;
    return viewport_project_record(4, p->fields.plan, ty, project_scroll_field, (void *)p);
}

static struct plan_value_option project_bar_edge(void *context, uint32_t ty) {
    const struct project_context *p = context;
    (void)ty;
    uint8_t edge = p->reading->vertical_bar_edge;
    if (edge >= 4)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, plan_value_str(BAR_EDGE_KINDS[edge])};
}

static struct plan_value_option project_area_read(void *context, uint32_t ty) {
    const struct project_area *area = context;
    struct f32_x4_x2 areas =
        area->p->reading->auxiliary ? *area->p->reading->auxiliary : (struct f32_x4_x2){};
    return geometry_numbers_4(area->p->fields.plan, ty, AXIS_NAMES, project_widen(areas.at[area->right]));
}

static struct plan_value_option project_overscan(void *context, uint32_t ty) {
    (void)context;
    (void)ty;
    return (struct plan_value_option){true, plan_value_str(TEXT(""))};
}

static struct plan_value_option project_sidebar(void *context, uint32_t ty) {
    (void)ty;
    const struct project_context *p = context;
    return (struct plan_value_option){true,
                                      {.kind = PLAN_VALUE_BOOL, .bool_ = p->reading->sidebar_available == 2}};
}

static struct plan_value_option project_chrome_field(void *context, struct slice field, uint32_t ty) {
    const struct project_context *p = context;
    const struct geometry_reading *r = p->reading;
    if (slice_is(field, "verticalBarEdge"))
        return geometry_projection_optional(p->fields, ty, r->vertical_bar_edge != 0, project_bar_edge,
                                            (void *)p);
    if (slice_list_has(AREAS, field)) {
        struct project_area area = {p, slice_equal(field, AREAS.at[1])};
        return geometry_projection_optional(p->fields, ty, r->auxiliary != nullptr, project_area_read, &area);
    }
    if (slice_is(field, "overscan"))
        return geometry_projection_optional(p->fields, ty, false, project_overscan, (void *)p);
    if (slice_is(field, "sidebarAvailable"))
        return geometry_projection_optional(p->fields, ty, r->sidebar_available != 0, project_sidebar,
                                            (void *)p);
    return (struct plan_value_option){};
}

static struct plan_value_option project_chrome(void *context, uint32_t ty) {
    const struct project_context *p = context;
    return viewport_project_record(4, p->fields.plan, ty, project_chrome_field, (void *)p);
}

static struct plan_value_option project_field(void *context, struct slice name, uint32_t ty) {
    const struct project_context *p = context;
    const struct geometry_reading *reading = p->reading;
    if (slice_is(name, "available"))
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_BOOL, .bool_ = p->available}};
    if (slice_is(name, "generation"))
        return (struct plan_value_option){true,
                                          {.kind = PLAN_VALUE_NUMBER, .number = (double)reading->generation}};
    if (slice_is(name, "frame"))
        return geometry_projection_optional(p->fields, ty, p->available, project_frame, (void *)p);
    if (slice_is(name, "size"))
        return geometry_projection_optional(p->fields, ty, p->available, project_size, (void *)p);
    if (slice_is(name, "regions"))
        return chain_reserved(p->fields, ty, reading);
    if (slice_is(name, "ownerSize"))
        return geometry_projection_optional(p->fields, ty, reading->owner_size.some, project_owner_size,
                                            (void *)p);
    if (slice_is(name, "observations"))
        return geometry_projection_optional(p->fields, ty, p->available, project_observations, (void *)p);
    if (slice_is(name, "keyboard"))
        return state_geometry_keyboard(p->fields, ty, reading->keyboard);
    if (slice_is(name, "scroll"))
        return geometry_projection_optional(p->fields, ty, reading->scroll.some || reading->visible.some,
                                            project_scroll, (void *)p);
    if (slice_is(name, "chrome"))
        return geometry_projection_optional(p->fields, ty,
                                            reading->vertical_bar_edge != 0 || reading->sidebar_available != 0
                                                || reading->auxiliary != nullptr,
                                            project_chrome, (void *)p);
    return (struct plan_value_option){};
}

// geometry.rs:330-427
struct plan_value_option geometry_project(const struct plan *plan, const struct resources_row *row,
                                          const struct geometry_reading *reading) {
    struct geometry_projection fields = {plan, reading == nullptr};
    struct geometry_reading empty = {};
    if (!reading)
        reading = &empty;
    uint32_t ty = row->ty;
    if (slice_is(plan_str(plan, row->source), "exactNativeChain"))
        return chain_project(fields, ty, reading);
    struct project_context p = {
        fields,
        reading,
        reading->frame.some,
        reading->frame.some ? reading->frame.value : (struct f64_x4){},
    };
    return viewport_project_record(4, plan, ty, project_field, &p);
}

// geometry.rs:430-434
struct slice_option geometry_target(const struct plan *plan, const struct resources_row *row) {
    if (row->args.len != 1 && !visible_threshold(plan, row).some)
        return (struct slice_option){};
    return host_facts_first_string(plan, row);
}
