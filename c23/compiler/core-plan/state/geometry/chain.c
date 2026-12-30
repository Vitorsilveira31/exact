// engine/core-plan/src/state/geometry/chain.rs
#include "../../core-plan.h"

static const struct slice RELATIONS_1[] = {
    TEXT(""),       TEXT("presenter"),   TEXT("session"),        TEXT("root"),
    TEXT("window"), TEXT("tab-content"), TEXT("window-content"), TEXT("screen"),
};
static const struct slice_list RELATIONS = {(void *)RELATIONS_1, 8, 0};
static const struct slice CHAIN_KINDS_1[] = {TEXT("navigation"), TEXT("tab"), TEXT("split"), TEXT("column")};
const struct slice_list CHAIN_KINDS = {(void *)CHAIN_KINDS_1, 4, 0};

static const struct slice_x4 AXES_X4 = {{TEXT("x"), TEXT("y"), TEXT("width"), TEXT("height")}};
static const struct slice_x4 EDGES_X4 = {{TEXT("top"), TEXT("right"), TEXT("bottom"), TEXT("left")}};

// Rust's `as i32` from a double: it truncates, saturates at both ends and gives zero for NaN.
static int32_t chain_i32_saturating(double n) {
    if (isnan(n))
        return 0;
    if (n >= 2147483648.0)
        return INT32_MAX;
    if (n <= -2147483648.0)
        return INT32_MIN;
    return (int32_t)n;
}

static bool chain_finite4(struct f32_x4 values) {
    for (size_t i = 0; i < 4; i++)
        if (!isfinite(values.at[i]))
            return false;
    return true;
}

static bool chain_all_zero4(struct f32_x4 values) {
    for (size_t i = 0; i < 4; i++)
        if (values.at[i] != 0.f)
            return false;
    return true;
}

static bool chain_nonnegative4(struct f32_x4 values) {
    for (size_t i = 0; i < 4; i++)
        if (!(isfinite(values.at[i]) && values.at[i] >= 0.f))
            return false;
    return true;
}

static struct f64_x4 chain_widen4(struct f32_x4 values) {
    struct f64_x4 out = {};
    for (size_t i = 0; i < 4; i++)
        out.at[i] = values.at[i];
    return out;
}

// chain.rs:109-111
static bool chain_insets_valid(const struct native_band *e, bool appkit) {
    for (size_t i = 0; i < 4; i++) {
        float n = e->insets.at[i];
        if (!(isfinite(n) && (n >= 0.f || (appkit && e->available == 1 && e->relation < 5))))
            return false;
    }
    return true;
}

// chain.rs:44-52
struct i32_x2_option native_band_bar_widths(const struct native_band *self) {
    int32_t width = chain_i32_saturating((double)self->bar_width * 64. + 0.5);
    switch (self->bar_side) {
    case 1:
        return (struct i32_x2_option){true, {{0, 0}}};
    case 2:
        return (struct i32_x2_option){true, {{width, 0}}};
    case 3:
        return (struct i32_x2_option){true, {{0, width}}};
    default:
        return (struct i32_x2_option){};
    }
}

// chain.rs:58-117
bool native_band_validate(struct native_band_list entries, bool appkit) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < entries.count; index++) {
        const struct native_band *e = &entries.at[index];
        if (e->relation == 0) {
            if (seen != 0)
                return false;
        } else {
            if (index == 0 || e->relation >= RELATIONS.count || (seen & (1u << e->relation)) != 0)
                return false;
            seen |= 1u << e->relation;
        }
        struct f32_x4 frame = e->keyboard_frame;
        bool valid_keyboard;
        switch (e->keyboard_kind) {
        case 0:
        case 1:
            valid_keyboard = chain_all_zero4(frame);
            break;
        case 2:
        case 3:
            valid_keyboard = chain_finite4(frame) && frame.at[2] > 0.f && frame.at[3] > 0.f;
            break;
        default:
            valid_keyboard = false;
        }
        bool valid_tracking;
        switch (e->keyboard_tracking) {
        case 0:
            valid_tracking = e->keyboard_near == 0 && e->keyboard_away == 0;
            break;
        case 1:
            valid_tracking = e->keyboard_kind != 0 && e->keyboard_near < 16 && e->keyboard_away < 16;
            break;
        default:
            valid_tracking = false;
        }
        bool valid_bar;
        switch (e->bar_side) {
        case 0:
        case 1:
            valid_bar = e->bar_width == 0.f;
            break;
        case 2:
        case 3:
            valid_bar =
                isfinite(e->bar_width) && e->bar_width > 0.f && e->bar_width * 64.f < (float)INT32_MAX;
            break;
        default:
            valid_bar = false;
        }
        if (!valid_bar || !valid_tracking || !valid_keyboard || e->available > 1 || e->vertical_bar_edge > 3
            || e->sidebar_available > 2
            || ((e->bar_side != 0 || e->vertical_bar_edge != 0 || e->sidebar_available != 0
                 || e->keyboard_kind != 0)
                && (index != 0 || e->available == 0))
            || e->kinds >= (1u << CHAIN_KINDS.count) || !chain_finite4(e->frame) || e->frame.at[2] < 0.f
            || e->frame.at[3] < 0.f || !chain_insets_valid(e, appkit))
            return false;
    }
    return true;
}

// chain.rs:120-126
struct u32_option chain_unbounded(const struct plan *plan, uint32_t ty) {
    const struct types_row *list = plan_type(plan, ty);
    if (list->kind != TYPE_KIND_LIST || plan_list_maximum(plan, ty).some)
        return (struct u32_option){};
    return list->elem;
}

// The fields of one entry of the chain, read by name.
struct chain_entry_context {
    struct geometry_projection fields;
    size_t index;
    const struct native_band *band;
};

// The named values of one rectangle of an entry, in the order of `names`.
struct chain_rect_context {
    struct geometry_projection fields;
    const struct slice_x4 *names;
    struct f32_x4 values;
};

// chain.rs:131-162: `number`, the one-based position of the entry.
static struct plan_value_option chain_entry_number(void *context, uint32_t inner) {
    (void)inner;
    const struct chain_entry_context *c = context;
    return (struct plan_value_option){true, {PLAN_VALUE_NUMBER, .number = (double)(c->index + 1)}};
}

// chain.rs:134: `relation`, the name of the band's relation.
static struct plan_value_option chain_entry_relation(void *context, uint32_t inner) {
    (void)inner;
    const struct chain_entry_context *c = context;
    if (c->band->relation >= RELATIONS.count)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, plan_value_str(RELATIONS.at[c->band->relation])};
}

// chain.rs:155-159: a number read by key from a rectangle.
static struct plan_value_option chain_rect_field(void *context, struct slice key, uint32_t field) {
    (void)field;
    const struct chain_rect_context *rect = context;
    for (size_t i = 0; i < 4; i++)
        if (slice_equal(rect->names->at[i], key))
            return (struct plan_value_option){true,
                                              {PLAN_VALUE_NUMBER, .number = (double)rect->values.at[i]}};
    return (struct plan_value_option){};
}

// chain.rs:155: the fields of one rectangle, of the type `inner`.
static struct plan_value_option chain_rect_inner(void *context, uint32_t inner) {
    struct chain_rect_context *rect = context;
    return viewport_project_record(4, rect->fields.plan, inner, chain_rect_field, rect);
}

// chain.rs:136-160: the field `name` of an entry.
static struct plan_value_option chain_entry_field(void *context, struct slice name, uint32_t field) {
    struct chain_entry_context *c = context;
    struct geometry_projection fields = c->fields;
    const struct plan *plan = fields.plan;
    bool numbered = c->band->relation == 0;
    if (slice_is(name, "number"))
        return geometry_projection_optional(fields, field, numbered, chain_entry_number, c);
    if (slice_is(name, "relation"))
        return geometry_projection_optional(fields, field, !numbered, chain_entry_relation, c);
    if (slice_is(name, "kinds")) {
        struct u32_option elem = chain_unbounded(plan, field);
        if (!elem.some || plan_type(plan, elem.value)->kind != TYPE_KIND_STRING)
            return (struct plan_value_option){};
        struct plan_value_list kinds = {};
        for (uint32_t i = 0; i < CHAIN_KINDS.count; i++)
            if ((c->band->kinds & (1u << i)) != 0)
                PUSH(&kinds, plan_value_str(CHAIN_KINDS.at[i]));
        return (struct plan_value_option){true, plan_value_list(kinds)};
    }
    if (slice_is(name, "frame") || slice_is(name, "insets")) {
        bool frame = slice_is(name, "frame");
        struct chain_rect_context rect = {
            fields,
            frame ? &AXES_X4 : &EDGES_X4,
            frame ? c->band->frame : c->band->insets,
        };
        return geometry_projection_optional(fields, field, c->band->available != 0, chain_rect_inner, &rect);
    }
    return (struct plan_value_option){};
}

// chain.rs:128-163
struct plan_value_option chain_entry(struct geometry_projection fields, uint32_t ty, size_t index,
                                     const struct native_band *band) {
    struct chain_entry_context context = {fields, index, band};
    return viewport_project_record(4, fields.plan, ty, chain_entry_field, &context);
}

// The projection and the reading whose chain and fields `chain_project` reads.
struct chain_project_context {
    struct geometry_projection fields;
    const struct geometry_reading *reading;
};

// chain.rs:171-202: the `entries` list, or the empty list that checks the entry's own fields.
static struct plan_value_option chain_entries_list(void *context, uint32_t list) {
    struct chain_project_context *c = context;
    const struct plan *plan = c->fields.plan;
    struct u32_option ty = chain_unbounded(plan, list);
    if (!ty.some)
        return (struct plan_value_option){};
    if (c->reading->chain.some) {
        struct native_band_list bands = c->reading->chain.value;
        struct plan_value_list out = {};
        for (size_t i = 0; i < bands.count; i++) {
            struct plan_value_option entry = chain_entry(c->fields, ty.value, i, &bands.at[i]);
            if (!entry.some)
                return (struct plan_value_option){};
            PUSH(&out, entry.value);
        }
        return (struct plan_value_option){true, plan_value_list(out)};
    }
    // Check every nested field at admission, including optional payloads.
    struct native_band available = {.available = 1};
    if (!chain_entry(c->fields, ty.value, 0, &available).some)
        return (struct plan_value_option){};
    struct native_band related = {.relation = 2};
    if (!chain_entry(c->fields, ty.value, 1, &related).some)
        return (struct plan_value_option){};
    struct plan_value_list none = {};
    return (struct plan_value_option){true, plan_value_list(none)};
}

// chain.rs:166-200: the field `name` of a reading.
static struct plan_value_option chain_project_field(void *context, struct slice name, uint32_t field) {
    struct chain_project_context *c = context;
    const struct geometry_reading *reading = c->reading;
    if (slice_is(name, "available"))
        return (struct plan_value_option){true, {PLAN_VALUE_BOOL, .bool_ = reading->chain.some}};
    if (slice_is(name, "generation"))
        return (struct plan_value_option){true, {PLAN_VALUE_NUMBER, .number = (double)reading->generation}};
    if (slice_is(name, "entries"))
        return geometry_projection_optional(c->fields, field, reading->chain.some, chain_entries_list, c);
    return (struct plan_value_option){};
}

// chain.rs:165-205
struct plan_value_option chain_project(struct geometry_projection fields, uint32_t ty,
                                       const struct geometry_reading *reading) {
    struct chain_project_context context = {fields, reading};
    return viewport_project_record(4, fields.plan, ty, chain_project_field, &context);
}

// chain.rs:233-239
struct native_report native_snapshot_report(const struct native_snapshot *self) {
    return (struct native_report){self->bands, self->reserved, self->auxiliary};
}

// chain.rs:243-249
struct native_report native_report_chain(struct native_band_list bands) {
    return (struct native_report){bands, {}, nullptr};
}

// chain.rs:251-257
struct native_snapshot_option native_report_snapshot(struct native_report self) {
    if (!self.bands.count)
        return (struct native_snapshot_option){};
    struct native_snapshot snapshot = {COPY(self.bands), {}, nullptr};
    if (self.reserved.some)
        snapshot.reserved = (struct reserved_region_list_option){true, COPY(self.reserved.value)};
    if (self.auxiliary)
        snapshot.auxiliary = BOX(*self.auxiliary);
    return (struct native_snapshot_option){true, snapshot};
}

// chain.rs:259-261
bool native_report_valid(struct native_report self) {
    return native_report_validate(self, false);
}

// chain.rs:269-289
bool native_report_validate(struct native_report self, bool appkit) {
    if (!native_band_validate(self.bands, appkit))
        return false;
    if (self.auxiliary) {
        for (size_t i = 0; i < 2; i++) {
            const struct f32_x4 *area = &self.auxiliary->at[i];
            if (!chain_finite4(*area) || !(area->at[2] >= 0.f) || !(area->at[3] >= 0.f))
                return false;
        }
    }
    if (self.reserved.some) {
        struct reserved_region_list items = self.reserved.value;
        if (!self.bands.count || self.bands.at[0].available != 1)
            return false;
        for (uint32_t i = 0; i < items.count; i++) {
            const struct reserved_region *r = &items.at[i];
            if (r->id == 0 || r->kind > 1 || r->active > 1 || !chain_finite4(r->frame)
                || !(r->frame.at[2] >= 0.f) || !(r->frame.at[3] >= 0.f) || !chain_nonnegative4(r->margins))
                return false;
            for (uint32_t prior = 0; prior < i; prior++)
                if (items.at[prior].id == r->id)
                    return false;
        }
    }
    return true;
}

// The fields of one reserved region, read by name.
struct chain_reserved_item {
    struct geometry_projection fields;
    const struct reserved_region *region;
};

// chain.rs:306: the `frame` of a reserved region, as the four numbers of the axes.
static struct plan_value_option chain_reserved_frame(void *context, uint32_t ty) {
    const struct chain_reserved_item *item = context;
    return geometry_numbers_4(item->fields.plan, ty, AXES_X4, chain_widen4(item->region->frame));
}

// chain.rs:297-311: the field `name` of a reserved region.
static struct plan_value_option chain_reserved_field(void *context, struct slice name, uint32_t field) {
    struct chain_reserved_item *item = context;
    const struct reserved_region *r = item->region;
    const struct plan *plan = item->fields.plan;
    if (slice_is(name, "id"))
        return (struct plan_value_option){true, {PLAN_VALUE_NUMBER, .number = (double)r->id}};
    if (slice_is(name, "kind"))
        return (struct plan_value_option){
            true, plan_value_str(r->kind == 0 ? TEXT("division") : TEXT("occlusion"))};
    if (slice_is(name, "active"))
        return (struct plan_value_option){true, {PLAN_VALUE_BOOL, .bool_ = r->active != 0}};
    if (slice_is(name, "frame"))
        return geometry_projection_optional(item->fields, field, true, chain_reserved_frame, item);
    if (slice_is(name, "margins"))
        return geometry_numbers_4(plan, field, EDGES_X4, chain_widen4(r->margins));
    return (struct plan_value_option){};
}

// The reserved regions of a reading, for the list of its type.
struct chain_reserved_list {
    struct geometry_projection fields;
    struct reserved_region_list_option rows;
};

// chain.rs:295-321: the list of reserved regions, of the item type `list`.
static struct plan_value_option chain_reserved_list_read(void *context, uint32_t list) {
    struct chain_reserved_list *c = context;
    const struct plan *plan = c->fields.plan;
    struct u32_option item = chain_unbounded(plan, list);
    if (!item.some)
        return (struct plan_value_option){};
    if (c->fields.checking) {
        struct reserved_region empty = {};
        struct chain_reserved_item probe = {c->fields, &empty};
        if (!viewport_project_record(4, plan, item.value, chain_reserved_field, &probe).some)
            return (struct plan_value_option){};
    }
    struct reserved_region_list rows = c->rows.some ? c->rows.value : (struct reserved_region_list){};
    struct plan_value_list out = {};
    for (uint32_t i = 0; i < rows.count; i++) {
        struct chain_reserved_item row = {c->fields, &rows.at[i]};
        struct plan_value_option value =
            viewport_project_record(4, plan, item.value, chain_reserved_field, &row);
        if (!value.some)
            return (struct plan_value_option){};
        PUSH(&out, value.value);
    }
    return (struct plan_value_option){true, plan_value_list(out)};
}

// chain.rs:292-323
struct plan_value_option chain_reserved(struct geometry_projection fields, uint32_t ty,
                                        const struct geometry_reading *reading) {
    struct chain_reserved_list list = {fields, reading->reserved};
    return geometry_projection_optional(fields, ty, reading->reserved.some, chain_reserved_list_read, &list);
}
