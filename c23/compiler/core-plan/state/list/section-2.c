// engine/core-plan/src/state/list/section.rs
#include "../../core-plan.h"

#define OPENING 512.0

static struct size_section_ref_pair_list list_list_mounted_sections(struct list_list *self);

// The `Kept` view of a Standing. Its unique length, identity index and charge are the trait's
// defaults: none, and nothing.
static struct slice_option kept_standing_identity(void *self, size_t index, const struct plan_value *key) {
    return section_standing_identity(self, index, key);
}

static struct size_option kept_standing_stands(void *self, size_t index, const struct plan_value *item) {
    return section_standing_stands(self, index, item);
}

static struct slice kept_standing_at(void *self, size_t index) {
    return section_standing_at(self, index);
}

static struct size_option kept_standing_unique_len(void *self, bool appending) {
    (void)self;
    (void)appending;
    return (struct size_option){};
}

static struct size_option kept_standing_identity_index(void *self, struct slice identity) {
    (void)self;
    (void)identity;
    return (struct size_option){};
}

static size_t kept_standing_charged(void *self) {
    (void)self;
    return 0;
}

// Whether a range lies inside another.
static bool range_within(struct size_range inner, struct size_range outer) {
    return outer.start <= inner.start && inner.end <= outer.end;
}

// The spacer above (`n` is 0) or below (`n` is 1) the rows of a section in the scene, when it has
// a height.
static void section_push_gap(struct core_tree_node_plan_value_list *nodes, const struct section *section,
                             const struct sole_site *site, size_t n) {
    double height = section->spacers.at[n];
    if (height > 0.)
        PUSH(nodes, nodes_spacer(format("{}/gap/{}", site->path, n), height));
}

// The stretch of a list from the top of a section's rows `from` to `to`, when it has a height.
static void section_push_unbuilt(struct f64_x2_list *out, const struct section *section, double top,
                                 size_t from, size_t to) {
    double start = top + section_sum(section, (struct size_range){0, from});
    double end = top + section_sum(section, (struct size_range){0, to});
    if (start < end)
        PUSH(out, {{start, end}});
}

// section.rs:354-363
void sections_put(struct sections *self, struct slice key, struct section_option section) {
    if (!section.some && !sections_get(self, key))
        return;
    OWN(&self->known, slice_section_shared_map_clone(*self->known));
    if (section.some)
        slice_section_shared_map_put(self->known, key, BOX(section.value));
    else
        slice_section_shared_map_remove(self->known, key, nullptr);
}

// section.rs:365-369
void sections_retain(struct sections *self, bool (*held)(void *context, struct slice), void *context) {
    bool gone = false;
    EACH (entry, *self->known) {
        if (!held(context, entry->key)) {
            gone = true;
            break;
        }
    }
    if (!gone)
        return;
    OWN(&self->known, slice_section_shared_map_clone(*self->known));
    RETAIN(entry, self->known, held(context, entry->key));
}

// section.rs:372-377
void sections_forget(struct sections *self, bool (*changed)(void *context, struct slice), void *context) {
    OWN(&self->known, slice_section_shared_map_clone(*self->known));
    EACH (entry, *self->known) {
        if (!changed(context, entry->key))
            continue;
        OWN(&entry->value, section_clone(entry->value));
        section_forget(entry->value);
    }
}

// section.rs:379-382
double sections_estimate(const struct sections *self) {
    EACH (entry, *self->known)
        if (entry->value->measured)
            return entry->value->estimate;
    return SECTION_ROW;
}

// section.rs:400-463
bool section_slice_render(struct section_slice *self, struct sole *hook, const struct sole_site *site,
                          uint32_t card, const struct plan *p, struct core_eval_scope *scope,
                          struct slice_u32_plan_value_map_map writes,
                          struct instances_instances_plan_value *live,
                          struct core_tree_node_plan_value_list_size_pair *out, struct trap *error) {
    struct section section = self->known && self->known->card == card
                                 ? section_clone(self->known)
                                 : section_new(self->item, card, self->estimate);
    // A row that stays the same can still read the section's item.
    if (!core_eval_equivalent(&section.item, self->item)) {
        section.item = plan_value_clone(self->item);
        section_forget(&section);
    }
    struct section_standing standing = {*section.rows};
    struct template_kept kept = {
        .self = &standing,
        .identity = kept_standing_identity,
        .stands = kept_standing_stands,
        .at = kept_standing_at,
        .unique_len = kept_standing_unique_len,
        .identity_index = kept_standing_identity_index,
        .charged = kept_standing_charged,
    };
    struct occurrences found = {};
    TRY(rows_program_occurrences(self->program, p, site->region, scope, &kept, &found, error));
    section_take(&section, found);
    if (self->keys_only) {
        self->built = (struct section_option){true, section};
        *out = (struct core_tree_node_plan_value_list_size_pair){};
        return true;
    }
    section.built = section_slice(&section, self->band);
    section.spacers = section_wanted_spacers(&section);
    struct core_tree_node_plan_value_list nodes = {};
    section_push_gap(&nodes, &section, site, 0);
    struct size_list counts = {};
    size_t bytes = 0;
    for (size_t index = section.built.start; index < section.built.end; index++) {
        struct template_occurrence row = {
            .plan = p,
            .at = {site->region, site->path, &site->context},
            .depth = site->depth,
            .previous = self->previous,
            .writes = writes,
            .keyed = &section.rows->at[index],
            .index = index,
            .charged = 0,
        };
        struct rendered rendered_row = {};
        TRY(self->program->links.occurrence(self->program->program, &row, scope, live, hook, &rendered_row,
                                            error));
        bytes += rendered_row.bytes;
        PUSH(&counts, rendered_row.nodes.count);
        EXTEND(&nodes, rendered_row.nodes);
    }
    section_push_gap(&nodes, &section, site, 1);
    section.nodes = counts;
    self->built = (struct section_option){true, section};
    *out = (struct core_tree_node_plan_value_list_size_pair){nodes, bytes};
    return true;
}

// section.rs:468-471
struct u32_option list_list_section_rows(const struct plan *p, uint32_t list, uint32_t region) {
    struct u32_u32_pair_option found = lists_section_rows(p, region);
    if (!found.some || found.value.first != list)
        return (struct u32_option){};
    return (struct u32_option){true, found.value.second};
}

// section.rs:473-476
const struct section *list_list_section(struct list_list *self, size_t row) {
    const struct template_keyed *keyed = list_list_get_row(self, row);
    if (!keyed)
        return nullptr;
    return sections_get(&self->sections, keyed->identity);
}

// section.rs:479-495
struct section_band list_list_band(struct list_list *self, size_t row, double share) {
    double at, port;
    struct f64_x2 lead = {};
    if (!self->port.some) {
        at = 0.;
        port = OPENING;
    } else if (self->jump_buffer.some) {
        at = self->offset;
        port = self->port.value.first;
        lead = (struct f64_x2){{0.25, 0.35}};
    } else {
        at = self->offset;
        port = self->port.value.first;
        lead = self->lead_mult;
    }
    struct f64_option prefix = size_index_prefix(self->index, row);
    struct f64_option height = size_index_height(self->index, row);
    double top = prefix.some ? prefix.value : 0.;
    double end = top + (height.some ? height.value : 0.);
    bool bottom = end <= at;
    double base = bottom ? end : top;
    return (struct section_band){
        .from = at - lead.at[0] * share * port - base,
        .to = at + port + lead.at[1] * share * port - base,
        .bottom = bottom,
    };
}

// section.rs:497-513
struct section_slice_option list_list_slice(struct list_list *self, size_t row,
                                            const struct rows_program *program,
                                            const struct instances_instances_plan_value *previous) {
    if (!sections_grouped(&self->sections))
        return (struct section_slice_option){};
    return (struct section_slice_option){true,
                                         {
                                             .program = program,
                                             .previous = previous,
                                             .item = &list_list_row(self, row)->item,
                                             .known = list_list_section(self, row),
                                             .estimate = sections_estimate(&self->sections),
                                             .band = list_list_band(self, row, 1.),
                                             .keys_only = false,
                                             .built = {},
                                         }};
}

// section.rs:517-525
bool list_list_section_stands(struct list_list *self, size_t row) {
    const struct section *section = list_list_section(self, row);
    if (!section || !section_sliced(section))
        return true;
    if (!range_within(section_slice(section, list_list_band(self, row, 0.5)), section->built))
        return false;
    if (!range_within(section->built, section_slice(section, list_list_band(self, row, 2.))))
        return false;
    struct f64_x2 spacers = section_wanted_spacers(section);
    return section->spacers.at[0] == spacers.at[0] && section->spacers.at[1] == spacers.at[1];
}

// section.rs:528-533
void list_list_take_section(struct list_list *self, size_t row, struct section_option section) {
    if (sections_grouped(&self->sections))
        sections_put(&self->sections, list_list_row(self, row)->identity, section);
}

// section.rs:536-543
void list_list_place_section(struct list_list *self, size_t row, struct section_option section,
                             struct list_list *scene) {
    if (section.some) {
        const struct section *known = sections_get(&scene->sections, list_list_row(self, row)->identity);
        section_enter(&section.value, known);
    }
    list_list_take_section(self, row, section);
}

// Whether the index still has a row with this key.
static bool section_key_listed(void *context, struct slice key) {
    const struct list_list *self = context;
    return size_index_position(self->index, key).some;
}

// section.rs:545-548
void list_list_drop_sections(struct list_list *self) {
    sections_retain(&self->sections, section_key_listed, self);
}

// section.rs:551-557
void list_list_expect_section(struct list_list *self, size_t row, struct section section) {
    struct size_list mounted = list_list_mounted_row_indices(self);
    bool is_mounted = false;
    EACH (m, mounted)
        if (*m == row)
            is_mounted = true;
    if (!is_mounted) {
        enum index_error ignored;
        list_list_expect_height(self, self->index, row, section_height(&section), &ignored);
    }
    list_list_take_section(self, row, (struct section_option){true, section});
}

// section.rs:560-569
bool list_list_expect_height(struct list_list *self, struct size_index *index, size_t row, double height,
                             enum index_error *error) {
    (void)self;
    struct measurement_token_option token = size_index_measurement_token_at(index, row);
    if (!token.some) {
        *error = INDEX_ERROR_INVALID_GEOMETRY;
        return false;
    }
    bool changed = false;
    return size_index_set_measured_height_at(index, row, token.value, height, &changed, error);
}

// section.rs:572-574
bool list_list_rows_measured(struct list_list *self, const struct size_index *index, struct size_range rows) {
    return size_index_range_measured(index, rows) && list_list_sections_measured(self);
}

// section.rs:577-588
struct f64_x2_option list_list_span(struct list_list *self, const struct size_index *index, size_t row,
                                    struct size_section_ref_pair_option inside) {
    (void)self;
    struct f64_option prefix = size_index_prefix(index, row);
    if (!prefix.some)
        return (struct f64_x2_option){};
    double top = prefix.value;
    if (inside.some) {
        struct f64_x2 edges = section_span(inside.value.second, inside.value.first);
        return (struct f64_x2_option){true, {{top + edges.at[0], top + edges.at[1]}}};
    }
    struct f64_option height = size_index_height(index, row);
    if (!height.some)
        return (struct f64_x2_option){};
    return (struct f64_x2_option){true, {{top, top + height.value}}};
}

// section.rs:590-593
static struct size_section_ref_pair_list list_list_mounted_sections(struct list_list *self) {
    struct size_section_ref_pair_list out = {};
    struct size_list rows = list_list_mounted_row_indices(self);
    EACH (row, rows) {
        const struct section *section = list_list_section(self, *row);
        if (section)
            PUSH(&out, {*row, section});
    }
    return out;
}

// section.rs:595-598
bool list_list_sections_stand(struct list_list *self) {
    struct size_list rows = list_list_mounted_row_indices(self);
    EACH (row, rows)
        if (!list_list_section_stands(self, *row))
            return false;
    return true;
}

// section.rs:600-603
bool list_list_sections_measured(struct list_list *self) {
    EACH (mounted, list_list_mounted_sections(self))
        if (!section_settled(mounted->second))
            return false;
    return true;
}

// section.rs:607-617
struct f64_option list_list_measure_section(struct list_list *self, const struct core_session *core, size_t row, struct slot_id wrapper) {
    const struct section *current = list_list_section(self, row);
    if (!current)
        return (struct f64_option){};
    struct section_option measured = section_measure(current, core, wrapper);
    if (!measured.some)
        return (struct f64_option){};
    struct section section = measured.value;
    struct f64_option height = {};
    if (section_sliced(&section))
        height = (struct f64_option){true, section_height(&section)};
    list_list_take_section(self, row, (struct section_option){true, section});
    return height;
}

// section.rs:621-631
struct size_f64_pair_option list_list_read_section(struct list_list *self, const struct size_index *index,
                                                   double offset) {
    if (!sections_grouped(&self->sections) || list_list_follow_anchor(self) || offset <= 0.)
        return (struct size_f64_pair_option){};
    size_t row;
    if (self->placement.shown.some) {
        if (!self->placement.section.some)
            return (struct size_f64_pair_option){};
        struct size_option position = size_index_position(index, self->placement.section.value);
        if (!position.some)
            return (struct size_f64_pair_option){};
        row = position.value;
    } else {
        struct size_option found = {};
        enum index_error error;
        if (!size_index_row_at(index, offset, &found, &error) || !found.some)
            return (struct size_f64_pair_option){};
        row = found.value;
    }
    if (!list_list_section(self, row))
        return (struct size_f64_pair_option){};
    struct f64_option prefix = size_index_prefix(index, row);
    if (!prefix.some)
        return (struct size_f64_pair_option){};
    return (struct size_f64_pair_option){true, {row, offset - prefix.value}};
}

// section.rs:634-644
double list_list_moved_inside(struct list_list *self, struct size_f64_pair arg1, double port,
                              const struct section *after) {
    const struct section *before = list_list_section(self, arg1.first);
    if (before && after)
        return section_moved(before, after, arg1.second, port);
    return 0.;
}

// section.rs:647-658
struct f64_x2_list list_list_unbuilt(struct list_list *self, const struct size_index *index) {
    struct f64_x2_list out = {};
    EACH (mounted, list_list_mounted_sections(self)) {
        const struct section *section = mounted->second;
        struct f64_option prefix = size_index_prefix(index, mounted->first);
        double top = (prefix.some ? prefix.value : 0.) + section->lead;
        section_push_unbuilt(&out, section, top, 0, section->built.start);
        section_push_unbuilt(&out, section, top, section->built.end, section->rows->count);
    }
    return out;
}
