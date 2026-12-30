// engine/core-data/src/pages/projection.rs
#include "../core-data.h"

static struct plan_value projection_view_collect_iter(struct projection_view *self,
                                                      struct plan_value_ref_list pages);
static bool projection_within_steps(size_t pages, size_t items);

// projection.rs:15-23
struct plan_value_list_option projection_chunk(const struct plan_value *page, size_t field) {
    if (page->kind != PLAN_VALUE_RECORD || field >= page->record.count)
        return (struct plan_value_list_option){};
    const struct plan_value *items = &page->record.at[field];
    if (items->kind != PLAN_VALUE_LIST)
        return (struct plan_value_list_option){};
    return (struct plan_value_list_option){true, items->list};
}

// projection.rs:36-38
const struct plan_value *projection_view_committed(struct projection_view *self,
                                                   struct plan_value_list chunks) {
    if (!self->value.some) {
        struct plan_value_ref_list pages = {};
        for (uint32_t i = 0; i < chunks.count; i++)
            PUSH(&pages, &chunks.at[i]);
        self->value = (struct plan_value_option){true, projection_view_collect_iter(self, pages)};
    }
    return &self->value.value;
}

// projection.rs:40-53
static struct plan_value projection_view_collect_iter(struct projection_view *self,
                                                      struct plan_value_ref_list pages) {
    struct plan_value_list out = {};
    EACH (page, pages) {
        struct plan_value_list_option chunk = projection_chunk(*page, self->flat.field);
        if (!chunk.some)
            UNREACHABLE("checked page");
        EACH (item, chunk.value)
            PUSH(&out, plan_value_clone(item));
    }
    return plan_value_list(out);
}

// projection.rs:66-68
size_t projection_length_index(struct size_option field) {
    return field.some ? field.value + 1 : 0;
}

// projection.rs:71-75
size_t costs_length(struct costs *self, size_t field) {
    size_t at = projection_length_index((struct size_option){true, field});
    if (at >= self->lengths.count)
        UNREACHABLE("index out of bounds");
    struct f64_option number = plan_value_as_number(&self->lengths.at[at]);
    if (!number.some)
        UNREACHABLE("page length");
    return (size_t)number.value;
}

// projection.rs:81-87
struct plan_value_option core_data_question_page_lengths(const struct core_data_question *self) {
    struct pages_change *change = core_data_question_page_change(self);
    if (!change)
        return (struct plan_value_option){};
    if (change->delta.kind == DELTA_PUT)
        return (struct plan_value_option){
            true, plan_value_list(plan_value_list_clone(change->delta.put.costs.lengths))};
    if (change->delta.kind == DELTA_CLEAR)
        return (struct plan_value_option){true, plan_value_list((struct plan_value_list){})};
    return (struct plan_value_option){};
}

// projection.rs:95-114
struct size_size_projection_view_map_map projection_group_views(const struct plan *p) {
    struct size_size_projection_view_map_map grouped = {};
    for (uint32_t i = 0; i < p->derives.count; i++) {
        struct page_projection_option flat = bytecode_page_derive(p, i);
        if (!flat.some)
            continue;
        struct derives_row *row = &p->derives.at[i];
        struct size_option maximum = {};
        struct u32_option declared = plan_list_maximum(p, row->ty);
        if (declared.some)
            maximum = (struct size_option){true, declared.value};
        struct size_projection_view_map *views =
            size_size_projection_view_map_map_entry(&grouped, flat.value.resource, nullptr);
        size_projection_view_map_put(views, i,
                                     (struct projection_view){.flat = flat.value, .maximum = maximum});
    }
    return grouped;
}

// projection.rs:117-119
struct projection_cache projection_cache_new(struct size_projection_view_map views) {
    return (struct projection_cache){views, {}};
}

// projection.rs:121-126
struct bounds_size projection_cache_prefix_size(struct projection_cache *self, size_t previous) {
    if (self->costs.some && previous != 0)
        return self->costs.value.size;
    return bounds_size_container();
}

// projection.rs:128-169
bool projection_cache_project(struct projection_cache *self, const struct plan_value *page, size_t previous,
                              struct bounds_size size, struct costs *out, struct trap *error) {
    struct costs *prefix = self->costs.some && previous != 0 ? &self->costs.value : nullptr;
    // Each projected list is a subtree of the page. Its flattened result
    // cannot exceed the aggregate's depth, node count or string bytes.
    struct plan_value_list fields = {};
    if (page->kind == PLAN_VALUE_RECORD)
        fields = page->record;
    struct plan_value_list lengths = {};
    PUSH(&lengths, {.kind = PLAN_VALUE_NUMBER, .number = (double)(previous + 1)});
    for (uint32_t i = 0; i < fields.count; i++) {
        size_t old = prefix ? costs_length(prefix, i) : 0;
        size_t n = fields.at[i].kind == PLAN_VALUE_LIST ? old + fields.at[i].list.count : 0;
        PUSH(&lengths, {.kind = PLAN_VALUE_NUMBER, .number = (double)n});
    }
    EACH (entry, self->views) {
        struct projection_view *view = &entry->value;
        struct page_projection *flat = &view->flat;
        size_t at = projection_length_index((struct size_option){true, flat->field});
        struct f64_option number =
            at < lengths.count ? plan_value_as_number(&lengths.at[at]) : (struct f64_option){};
        if (!number.some) {
            *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {flat->pc}};
            return false;
        }
        size_t n = (size_t)number.value;
        if (!projection_within_steps(previous + 1, n)) {
            *error = (struct trap){.kind = TRAP_ITERATION_LIMIT, .iteration_limit = {flat->pc}};
            return false;
        }
        if (view->maximum.some && n > view->maximum.value) {
            *error = (struct trap){.kind = TRAP_VALUE_TOO_LARGE, .value_too_large = {flat->pc}};
            return false;
        }
    }
    *out = (struct costs){.size = size, .lengths = lengths};
    return true;
}

// projection.rs:171-181
void projection_cache_invalidate(struct projection_cache *self, bool reset) {
    (void)reset;
    self->costs = (struct costs_option){};
    EACH (entry, self->views)
        entry->value.value = (struct plan_value_option){};
}

// projection.rs:183-189
void projection_cache_commit_reads(struct projection_cache *self, struct size_plan_value_map reads) {
    EACH (entry, reads) {
        struct projection_view *view = size_projection_view_map_get(self->views, entry->key);
        if (!view)
            UNREACHABLE("projected view");
        if (!view->value.some)
            view->value = (struct plan_value_option){true, entry->value};
    }
}

// projection.rs:191-193
void projection_cache_install(struct projection_cache *self, struct costs costs) {
    self->costs = (struct costs_option){true, costs};
}

// projection.rs:214-216
static bool projection_within_steps(size_t pages, size_t items) {
    return items + 2 * pages <= (size_t)MAX_LIST_STEPS;
}

// projection.rs:218-221
struct size_option projection_resource_at(size_t local_slots, size_t cell) {
    if (cell < local_slots)
        return (struct size_option){};
    size_t offset = cell - local_slots;
    if (offset % 4 != RESOURCE_PART_VALUE)
        return (struct size_option){};
    return (struct size_option){true, offset / 4};
}

// The cache of a resource's pages, when it has pages (Book::page_projections).
static struct projection_cache *projection_cache_of(struct book *book, size_t resource) {
    struct resource_rows rows = book->resources(book->self);
    if (resource >= rows.rows.count)
        return nullptr;
    struct core_data_pages_pages *pages = resource_pages(&rows.rows.at[resource]);
    return pages ? &pages->projection : nullptr;
}

// projection.rs:224-228
const struct plan_value *projection_committed(struct book *book, size_t resource, size_t derive) {
    struct resource_rows rows = book->resources(book->self);
    if (resource >= rows.rows.count)
        return nullptr;
    struct core_data_pages_pages *pages = resource_pages(&rows.rows.at[resource]);
    if (!pages)
        return nullptr;
    struct projection_view *view = size_projection_view_map_get(pages->projection.views, derive);
    if (!view)
        return nullptr;
    return projection_view_committed(view, pages->chunks);
}

// projection.rs:230-260
struct plan_value_option projection_read(struct resource_list rows, size_t local_slots, size_t cell,
                                         size_t derive, struct size_core_data_question_map_option questions) {
    struct size_option resource = projection_resource_at(local_slots, cell);
    if (!resource.some || resource.value >= rows.count)
        return (struct plan_value_option){};
    struct core_data_pages_pages *pages = resource_pages(&rows.at[resource.value]);
    if (!pages)
        return (struct plan_value_option){};
    struct projection_view *view = size_projection_view_map_get(pages->projection.views, derive);
    if (!view)
        return (struct plan_value_option){};
    struct core_data_question *question =
        questions.some ? size_core_data_question_map_get(questions.value, resource.value) : nullptr;
    if (question && core_data_question_list_changed(question)) {
        struct pages_change *change = core_data_question_page_change(question);
        if (change) {
            // Share a full read within the draft. A refusal discards it with the new page.
            struct plan_value *shared = size_plan_value_map_get(change->projections, derive);
            if (!shared) {
                struct plan_value value;
                if (change->delta.kind == DELTA_CLEAR) {
                    value = projection_view_collect_iter(view, (struct plan_value_ref_list){});
                } else {
                    if (change->delta.kind != DELTA_PUT)
                        UNREACHABLE("internal error: entered unreachable code");
                    size_t index = change->delta.put.index;
                    if (index > pages->chunks.count)
                        UNREACHABLE("range end index out of range for slice");
                    struct plan_value_ref_list refs = {};
                    for (size_t i = 0; i < index; i++)
                        PUSH(&refs, &pages->chunks.at[i]);
                    PUSH(&refs, &change->delta.put.page);
                    value = projection_view_collect_iter(view, refs);
                }
                shared = size_plan_value_map_put(&change->projections, derive, value);
            }
            return (struct plan_value_option){true, plan_value_clone(shared)};
        }
    }
    return (struct plan_value_option){true, plan_value_clone(projection_view_committed(view, pages->chunks))};
}

// projection.rs:268-270
struct size_option key_charges_get(struct key_charges *self, uint32_t region) {
    size_t *bytes = u32_size_map_get(self->value, region);
    return bytes ? (struct size_option){true, *bytes} : (struct size_option){};
}

// projection.rs:272-274
void key_charges_record(struct key_charges *self, uint32_t region, size_t bytes) {
    u32_size_map_put(&self->value, region, bytes);
}

// projection.rs:283-332
struct projection_landing_option projection_landing(struct book *book, const struct plan *p, uint32_t region,
                                                    struct size_core_data_question_map questions,
                                                    struct size_option kept) {
    if (region >= p->regions.count)
        return (struct projection_landing_option){};
    struct u8_list body = plan_code_at(p, p->regions.at[region].subject);
    struct bytecode_instruction_bytecode_decode_error_result_list code = bytecode_instructions(body);
    if (code.count < 2 || !code.at[0].ok || !code.at[1].ok)
        return (struct projection_landing_option){};
    struct bytecode_instruction first = code.at[0].value;
    bool direct = code.at[1].value.op == OPCODE_RETURN && code.count == 2;
    size_t resource;
    struct size_option field = {};
    if (direct && first.op == OPCODE_LOAD_RESOURCE) {
        resource = first.args.at[0];
    } else {
        struct page_projection flat;
        if (direct && first.op == OPCODE_LOAD_DERIVE) {
            struct page_projection_option derived = bytecode_page_derive(p, first.args.at[0]);
            if (!derived.some)
                return (struct projection_landing_option){};
            flat = derived.value;
        } else {
            struct page_projection_option projected = bytecode_page_projection(p, body);
            if (!projected.some)
                return (struct projection_landing_option){};
            flat = projected.value;
        }
        resource = flat.resource;
        field = (struct size_option){true, flat.field};
    }
    struct core_data_question *question = size_core_data_question_map_get(questions, resource);
    if (!question)
        return (struct projection_landing_option){};
    struct pages_change *change = core_data_question_page_change(question);
    if (!change || change->delta.kind != DELTA_PUT)
        return (struct projection_landing_option){};
    size_t index = change->delta.put.index;
    struct plan_value_list_size_pair_option append = {};
    struct projection_cache *cache = projection_cache_of(book, resource);
    if (kept.some && index != 0 && cache && cache->costs.some) {
        struct costs *prefix = &cache->costs.value;
        size_t len = kept.value;
        struct plan_value_list items = {};
        bool fits;
        if (field.some) {
            struct plan_value_list_option chunk = projection_chunk(&change->delta.put.page, field.value);
            fits = chunk.some && len == costs_length(prefix, field.value)
                   && projection_within_steps(index + 1, len + chunk.value.count);
            items = chunk.value;
        } else {
            fits = len == index;
            items = (struct plan_value_list){.at = &change->delta.put.page, .count = 1, .room = 1};
        }
        struct size_option key = key_charges_get(&prefix->keys, region);
        if (fits && key.some)
            append = (struct plan_value_list_size_pair_option){true, {items, key.value}};
    }
    return (struct projection_landing_option){
        true,
        {
            .cell = book->cell(book->self, resource, RESOURCE_PART_VALUE),
            .keys = &change->delta.put.costs.keys,
            .append = append,
        }};
}
