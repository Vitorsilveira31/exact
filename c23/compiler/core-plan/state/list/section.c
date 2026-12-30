// engine/core-plan/src/state/list/section.rs
#include "../../core-plan.h"

MAP(section_known, struct slice, struct section_extent, slice_order);

// Rust's `f64::total_cmp`: the order of the bits, with the negative numbers turned around.
static int f64_total_order(double a, double b) {
    int64_t x = (int64_t)double_bits(a), y = (int64_t)double_bits(b);
    x ^= (int64_t)((uint64_t)(x >> 63) >> 1);
    y ^= (int64_t)((uint64_t)(y >> 63) >> 1);
    return (x > y) - (x < y);
}

// Rust's `f64::clamp`, which panics when the bounds are not ordered.
static double clamp_f64(double x, double low, double high) {
    if (!(low <= high))
        panic(format("min > max, or either was NaN. min = {:?}, max = {:?}", low, high));
    if (x < low)
        x = low;
    if (x > high)
        x = high;
    return x;
}

// Whether one of the shown rows of a scene has this identity.
static bool section_shown_has(struct template_keyed_list shown, struct slice identity) {
    EACH (old, shown)
        if (slice_equal(old->identity, identity))
            return true;
    return false;
}

static struct section_extent section_extent_fresh(double size) {
    return (struct section_extent){{true, size}, true, true};
}

// The frame of a node as the reader measured it: x, y, width and height.
static bool section_frame(const struct core_session *core, struct slot_id id, double out[4]) {
    struct f32_x4_option frame = core_session_reader_frame(core, id);
    if (!frame.some)
        return false;
    for (int i = 0; i < 4; i++)
        out[i] = frame.value.at[i];
    return true;
}

// The frame of the next node of a section's card, which a walk takes in turn.
static bool section_next_frame(const struct core_session *core, struct slot_id_list nodes, size_t *at,
                               double out[4]) {
    if (*at >= nodes.count)
        return false;
    return section_frame(core, nodes.at[(*at)++], out);
}

// section.rs:62-65
struct slice_option section_standing_identity(const struct section_standing *self, size_t index,
                                              const struct plan_value *key) {
    if (index >= self->value.count)
        return (struct slice_option){};
    const struct template_keyed *row = &self->value.at[index];
    if (!core_eval_equivalent(&row->key, key))
        return (struct slice_option){};
    return (struct slice_option){true, row->identity};
}

// section.rs:66-69
struct size_option section_standing_stands(const struct section_standing *self, size_t index,
                                           const struct plan_value *item) {
    if (index >= self->value.count)
        return (struct size_option){};
    const struct template_keyed *row = &self->value.at[index];
    if (!(row->own && core_eval_same(&row->item, item)))
        return (struct size_option){};
    return (struct size_option){true, row->bytes};
}

// section.rs:70-72
struct slice section_standing_at(const struct section_standing *self, size_t index) {
    return self->value.at[index].identity;
}

// section.rs:76-91
struct section section_new(const struct plan_value *item, uint32_t card, double estimate) {
    return (struct section){
        .item = plan_value_clone(item),
        .rows = BOX((struct template_keyed_list){}),
        .extents = BOX((struct section_extent_list){}),
        .estimate = estimate,
        .card = card,
    };
}

// section.rs:94-113
void section_take(struct section *self, struct occurrences found) {
    if (found.keyed.count == 0 && found.len == self->rows->count)
        return;
    uint32_t pairs = self->rows->count < self->extents->count ? self->rows->count : self->extents->count;
    struct section_known known = {};
    for (uint32_t i = 0; i < pairs; i++)
        section_known_put(&known, self->rows->at[i].identity, self->extents->at[i]);
    struct template_keyed_list rows = {};
    struct section_extent_list extents = {};
    uint32_t changed = 0;
    for (size_t i = 0; i < found.len; i++) {
        if (changed < found.keyed.count && found.keyed.at[changed].first == i) {
            struct template_keyed row = found.keyed.at[changed++].second;
            struct section_extent *old = section_known_get(known, row.identity);
            struct section_extent extent = old ? *old : (struct section_extent){};
            PUSH(&rows, row);
            PUSH(&extents, extent);
        } else {
            struct template_keyed row = template_keyed_clone(&self->rows->at[i]);
            struct section_extent extent = self->extents->at[i];
            PUSH(&rows, row);
            PUSH(&extents, extent);
        }
    }
    self->rows = BOX(rows);
    self->extents = BOX(extents);
}

// section.rs:116-119
void section_forget(struct section *self) {
    OWN(&self->extents, section_extent_list_clone(*self->extents));
    EACH (extent, *self->extents)
        extent->fresh = false;
}

// section.rs:123-132
void section_enter(struct section *self, const struct section *scene) {
    struct template_keyed_list shown = {};
    if (scene && scene->built.start <= scene->built.end && scene->built.end <= scene->rows->count)
        shown = SUBLIST(*scene->rows, scene->built.start, scene->built.end);
    OWN(&self->extents, section_extent_list_clone(*self->extents));
    for (size_t row = self->built.start; row < self->built.end; row++) {
        struct section_extent *extent = &self->extents->at[row];
        extent->seen &= extent->fresh || section_shown_has(shown, self->rows->at[row].identity);
    }
}

// section.rs:134-136
struct size_option section_position(const struct section *self, struct slice identity) {
    for (uint32_t i = 0; i < self->rows->count; i++)
        if (slice_equal(self->rows->at[i].identity, identity))
            return (struct size_option){true, i};
    return (struct size_option){};
}

// section.rs:138-140
double section_extent(const struct section *self, size_t row) {
    struct f64_option size = self->extents->at[row].size;
    return size.some ? size.value : self->estimate;
}

// section.rs:142-144
double section_sum(const struct section *self, struct size_range rows) {
    double sum = -0.0;
    for (size_t row = rows.start; row < rows.end; row++)
        sum += section_extent(self, row);
    return sum;
}

// section.rs:147-150
struct f64_x2 section_span(const struct section *self, size_t row) {
    double top = self->lead + section_sum(self, (struct size_range){0, row});
    return (struct f64_x2){.at = {top, top + fmax(section_extent(self, row) - self->gap, 0.)}};
}

// section.rs:152-154
double section_height(const struct section *self) {
    double rows = section_sum(self, (struct size_range){0, self->rows->count});
    return self->lead + fmax(rows - self->gap, 0.) + self->tail;
}

// section.rs:156-158
bool section_sliced(const struct section *self) {
    return self->rows->count > SECTION_WHOLE;
}

// section.rs:170-180
size_t section_row_at(const struct section *self, double at) {
    size_t row = 0;
    double bottom = self->lead;
    while (row + 1 < self->rows->count) {
        bottom += section_extent(self, row);
        if (bottom > at)
            break;
        row++;
    }
    return row;
}

// section.rs:161-167
struct size_range section_slice(const struct section *self, struct section_band band) {
    if (!section_sliced(self))
        return (struct size_range){0, self->rows->count};
    double base = band.bottom ? section_height(self) : 0.;
    size_t first = section_row_at(self, base + band.from);
    return (struct size_range){first, section_row_at(self, base + band.to) + 1};
}

// section.rs:182-185
struct f64_x2 section_wanted_spacers(const struct section *self) {
    double head = section_sum(self, (struct size_range){0, self->built.start}) - self->gap;
    double tail = section_sum(self, (struct size_range){self->built.end, self->rows->count}) - self->gap;
    return (struct f64_x2){.at = {fmax(head, 0.), fmax(tail, 0.)}};
}

// section.rs:188-190
bool section_settled(const struct section *self) {
    for (size_t row = self->built.start; row < self->built.end; row++)
        if (!self->extents->at[row].fresh)
            return false;
    return true;
}

// section.rs:193-202
struct slot_id_slot_id_slot_id_list_triple_option section_children(const struct section *self, const struct core_session *core, struct slot_id wrapper) {
    struct slot_id_slot_id_slot_id_list_triple_option none = {};
    const struct keyed_collection *wrapper_collection = core_session_collection(core, wrapper);
    if (!wrapper_collection)
        return none;
    struct slot_id_list roots = keyed_collection_iter(wrapper_collection);
    if (!roots.count)
        return none;
    struct slot_id root = roots.at[0];
    const struct keyed_collection *root_collection = core_session_collection(core, root);
    if (!root_collection)
        return none;
    struct slot_id_list parts = keyed_collection_iter(root_collection);
    bool found = false;
    struct slot_id card = {};
    EACH (part, parts) {
        struct u32_option declaration = core_session_declaration(core, *part);
        if (declaration.some && declaration.value == self->card) {
            card = *part;
            found = true;
            break;
        }
    }
    if (!found)
        return none;
    const struct keyed_collection *card_collection = core_session_collection(core, card);
    if (!card_collection)
        return none;
    return (struct slot_id_slot_id_slot_id_list_triple_option){
        true, {root, card, keyed_collection_iter(card_collection)}};
}

// section.rs:205-213
struct slot_id_option section_slot(const struct section *self, const struct core_session *core, struct slot_id wrapper, size_t row) {
    if (row < self->built.start || row >= self->built.end)
        return (struct slot_id_option){};
    size_t before = row - self->built.start;
    size_t at = self->spacers.at[0] > 0.;
    for (size_t i = 0; i < before; i++)
        at += self->nodes.at[i];
    struct slot_id_slot_id_slot_id_list_triple_option children = section_children(self, core, wrapper);
    if (!children.some || !(self->nodes.at[before] > 0))
        return (struct slot_id_option){};
    struct slot_id_list nodes = children.value.third;
    if (at >= nodes.count)
        return (struct slot_id_option){};
    return (struct slot_id_option){true, nodes.at[at]};
}

// section.rs:217-272
struct section_option section_measure(const struct section *self, const struct core_session *core, struct slot_id wrapper) {
    struct section_option none = {};
    struct slot_id_slot_id_slot_id_list_triple_option children = section_children(self, core, wrapper);
    if (!children.some)
        return none;
    struct slot_id root = children.value.first, card = children.value.second;
    struct slot_id_list nodes = children.value.third;
    size_t node = 0;
    double frame[4];
    if (!section_frame(core, root, frame))
        return none;
    double origin = frame[1];
    if (!section_frame(core, card, frame))
        return none;
    origin += frame[1];
    double start[4] = {};
    bool has_start = self->spacers.at[0] > 0.;
    if (has_start && !section_next_frame(core, nodes, &node, start))
        return none;
    struct section next = section_clone(self);
    struct f64_option_list spans = {};
    struct f64_option bottom = {has_start, has_start ? start[1] + start[3] : 0.};
    for (size_t k = 0; k < self->nodes.count; k++) {
        struct f64_option top = {};
        for (size_t i = 0; i < self->nodes.at[k]; i++) {
            double cell[4];
            if (!section_next_frame(core, nodes, &node, cell))
                return none;
            double y = cell[1], width = cell[2], height = cell[3];
            if (width > 0. || height > 0.) {
                if (bottom.some)
                    next.gap = y - bottom.value;
                if (!top.some)
                    top = (struct f64_option){true, y};
                bottom = (struct f64_option){true, y + height};
            }
        }
        PUSH(&spans, top);
    }
    OWN(&next.extents, section_extent_list_clone(*next.extents));
    if (!bottom.some) {
        for (size_t row = self->built.start; row < self->built.end; row++)
            next.extents->at[row] = section_extent_fresh(0.);
        return (struct section_option){true, next};
    }
    double below = bottom.value + next.gap;
    if (self->spacers.at[1] > 0.) {
        double cell[4];
        if (!section_next_frame(core, nodes, &node, cell))
            return none;
        next.gap = cell[1] - bottom.value;
        below = cell[1];
        bottom.value = cell[1] + cell[3];
    }
    double total = 0., shown = 0.;
    size_t pairs = self->built.end - self->built.start;
    if (spans.count < pairs)
        pairs = spans.count;
    for (size_t k = pairs; k-- > 0;) {
        struct f64_option top = spans.at[k];
        double size = top.some ? REPLACE(&below, top.value) - top.value : 0.;
        next.extents->at[self->built.start + k] = section_extent_fresh(size);
        total += size;
        shown += top.some ? 1. : 0.;
    }
    next.lead = origin + (has_start ? start[1] : below);
    double wrapper_frame[4];
    if (!section_frame(core, wrapper, wrapper_frame))
        return none;
    next.tail = wrapper_frame[3] - origin - bottom.value;
    if (!next.measured && shown > 0.) {
        next.measured = true;
        next.estimate = ceil(total / shown * 64.) / 64.;
    }
    return (struct section_option){true, next};
}

// section.rs:278-293
double section_moved(const struct section *self, const struct section *after, double at, double port) {
    if (at < self->lead || self->rows->count == 0)
        return 0.;
    size_t first = section_row_at(self, at), end = self->rows->count;
    if (self->rows == after->rows) {
        for (size_t row = first; row < end; row++)
            if (self->extents->at[row].seen)
                return section_span(after, row).at[0] - section_span(self, row).at[0];
        return 0.;
    }
    size_t last = section_row_at(self, at + port);
    bool any = false;
    double best = 0.;
    for (size_t old = first; old <= last; old++) {
        struct size_option place = section_position(after, self->rows->at[old].identity);
        if (!place.some)
            continue;
        double moved = section_span(after, place.value).at[0] - section_span(self, old).at[0];
        if (!any || f64_total_order(fabs(best), fabs(moved)) > 0) {
            best = moved;
            any = true;
        }
    }
    return best;
}

// section.rs:299-328
bool prepared_list_follow_section(struct prepared_list *self, struct list_list *old,
                                  const struct realized *realized, bool *out, enum index_error *error) {
    struct list_list *next = &self->next;
    struct size_index *geometry = SHARE(next->index);
    struct size_f64_pair_option reading = list_list_read_section(next, geometry, next->offset);
    if (!reading.some || !next->port.some) {
        *out = false;
        return true;
    }
    size_t row = reading.value.first;
    double at = reading.value.second;
    double port = next->port.value.first;
    struct section_option found = {};
    EACH (child, realized->children) {
        if (child->first.kind == CORE_PLAN_LIST_CHILD_ROW && child->first.row == row && child->third.some
            && child->third.value.section.some) {
            found = (struct section_option){true, section_clone(&child->third.value.section.value)};
            break;
        }
    }
    if (!found.some) {
        *out = false;
        return true;
    }
    struct section after = found.value;
    double by = list_list_moved_inside(next, (struct size_f64_pair){row, at}, port, &after);
    if (by == 0.) {
        *out = false;
        return true;
    }
    if (!self->index_turn.some)
        self->index_turn = (struct index_turn_option){true, index_turn_arm(old)};
    TRY(list_list_expect_height(next, geometry, row, section_height(&after), error));
    list_list_take_section(next, row, (struct section_option){true, after});
    core_plan_placement_placement_move_section(&next->placement, by);
    double offset =
        clamp_f64(next->offset + by, -size_index_leading(geometry), size_index_max_offset(geometry, port));
    list_list_apply_anchor(next, placement_restored_moved(offset, by));
    *out = true;
    return true;
}

// section.rs:339-344
struct sections sections_new(const struct plan *p, uint32_t list) {
    struct sections out = sections_default();
    out.grouped = lists_has_style(p, list);
    return out;
}

// section.rs:346-348
bool sections_grouped(const struct sections *self) {
    return self->grouped;
}

// section.rs:350-352
struct section *sections_get(const struct sections *self, struct slice key) {
    struct section **found = slice_section_shared_map_get(*self->known, key);
    return found ? *found : nullptr;
}
