// engine/core/src/keyed/siblings.rs
#include "../core.h"

static bool siblings_is_child(struct slice node, struct slice part);

// Whether no item of `a` is in `b`.
static bool siblings_disjoint(struct size_set a, struct size_set b) {
    EACH (x, a)
        if (size_set_has(b, *x))
            return false;
    return true;
}

// Whether every item of `items` is in `set`.
static bool siblings_superset(struct size_set set, struct size_set items) {
    EACH (x, items)
        if (!size_set_has(set, *x))
            return false;
    return true;
}

// The closure of one run of bound fields in a row: each value that differs from the stored one is
// published, in order.
struct siblings_publish_run {
    struct size_properties_field_pair_list run;
    struct plan_value_list now;
    struct properties_field_plan_value_option_pair_list old;
    bool (*same)(const struct plan_value *, const struct plan_value *);
    bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id,
                    const struct plan_value *, struct core_fault *error);
    void *publish_context;
    struct slot_id id;
};

static bool siblings_publish_run_apply(void *context, struct core_turn *turn, struct core_fault *error) {
    struct siblings_publish_run *r = context;
    for (uint32_t i = 0; i < r->run.count; i++) {
        size_t at = r->run.at[i].first;
        if (at >= r->old.count) {
            *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
            return false;
        }
        const struct plan_value *value = &r->now.at[i];
        const struct plan_value_option *held = &r->old.at[at].second;
        if (held->some && r->same(&held->value, value))
            continue;
        if (!r->publish(r->publish_context, r->run.at[i].second, turn, r->id, value, error))
            return false;
    }
    return true;
}

// siblings.rs:15-22
struct siblings_subscriptions_plan_value siblings_subscriptions_plan_value_new(
    struct size_set cells, struct siblings_plan_value *siblings) {
    struct siblings_part_plan_value_list parts = {};
    if (siblings)
        parts = siblings->parts;
    return (struct siblings_subscriptions_plan_value){.cells = BOX(cells), .parts = parts};
}

// siblings.rs:24-26
bool siblings_subscriptions_plan_value_reads_any(const struct siblings_subscriptions_plan_value *self,
                                                 struct size_set changed) {
    return !siblings_disjoint(changed, *self->cells);
}

// siblings.rs:29-40
struct siblings_plan_value *siblings_subscriptions_plan_value_candidate(
    const struct siblings_subscriptions_plan_value *self, struct size_set changed,
    struct slice_u32_plan_value_map_map writes) {
    struct siblings_plan_value *out = NEW(struct siblings_plan_value);
    out->parts = siblings_part_plan_value_list_clone(self->parts);
    out->changed = size_set_clone(changed);
    EACH (entry, writes)
        PUSH(&out->writes, entry->key);
    return out;
}

// siblings.rs:76-82
struct refreshed_plan_value refreshed_plan_value_new(struct size_properties_field_pair_list fields,
                                                     struct plan_value_list values) {
    return (struct refreshed_plan_value){.fields = fields, .values = values};
}

// siblings.rs:97-101
struct slot_id_plan_value_list_pair_list refreshed_plan_value_rows(struct refreshed_plan_value *self) {
    struct slot_id_plan_value_list_pair_list out = {};
    struct slot_id_list slots = self->slots.some ? self->slots.value : (struct slot_id_list){};
    uint32_t width = self->fields.count ? self->fields.count : 1;
    uint32_t chunks = self->values.count / width;
    for (uint32_t i = 0; i < slots.count && i < chunks; i++)
        PUSH(&out, {slots.at[i], {self->values.at + i * width, width, 0}});
    return out;
}

// siblings.rs:104-133
bool refreshed_plan_value_publish(struct refreshed_plan_value *self, struct core_turn *turn,
                                  const struct instances_instances_plan_value *previous,
                                  bool (*same)(const struct plan_value *, const struct plan_value *),
                                  bool (*publish)(void *context, struct properties_field, struct core_turn *,
                                                  struct slot_id, const struct plan_value *,
                                                  struct core_fault *error),
                                  void *context, struct core_fault *error) {
    struct slot_id_plan_value_list_pair_list rows = refreshed_plan_value_rows(self);
    EACH (row, rows) {
        struct properties_field_plan_value_option_pair_list old =
            instances_instances_plan_value_fields(previous, row->first);
        uint32_t used = 0, first = 0;
        while (first < self->fields.count) {
            uint32_t end = first + 1;
            while (end < self->fields.count && properties_field_styles(self->fields.at[end - 1].second)
                   && properties_field_styles(self->fields.at[end].second))
                end++;
            uint32_t len = end - first;
            struct siblings_publish_run run = {
                .run = {self->fields.at + first, len, 0},
                .now = {row->second.at + used, len, 0},
                .old = old,
                .same = same,
                .publish = publish,
                .publish_context = context,
                .id = row->first,
            };
            used += len;
            if (properties_field_styles(self->fields.at[first].second)) {
                if (!core_turn_with_style_run(turn, row->first, (struct slot_id_option){}, len,
                                              siblings_publish_run_apply, &run, error))
                    return false;
            } else if (!siblings_publish_run_apply(&run, turn, error)) {
                return false;
            }
            first = end;
        }
    }
    return true;
}

// siblings.rs:136-147
void refreshed_plan_value_install(
    struct refreshed_plan_value self,
    struct directory_directory_properties_field_plan_value_option_pair_list *stored) {
    struct slot_id_list ids = self.slots.some ? self.slots.value : (struct slot_id_list){};
    uint32_t next = 0;
    EACH (id, ids) {
        struct properties_field_plan_value_option_pair_list *row =
            directory_directory_properties_field_plan_value_option_pair_list_get_mut(stored,
                                                                                     slot_id_bits(*id));
        if (!row)
            panic(TEXT("a refreshed row's fields"));
        for (uint32_t k = 0; k < self.fields.count && next < self.values.count; k++) {
            size_t at = self.fields.at[k].first;
            if (at >= row->count)
                panic(format("index out of bounds: the len is {} but the index is {}", row->count, at));
            row->at[at].second = (struct plan_value_option){true, self.values.at[next++]};
        }
    }
}

// siblings.rs:188-194
void siblings_part_plan_value_merge_reads(const struct siblings_part_plan_value *self,
                                          struct size_set *reads) {
    if (!self->reads)
        return;
    if (!reads->count) {
        *reads = size_set_clone(*self->reads);
        return;
    }
    if (!siblings_superset(*reads, *self->reads))
        EACH (x, *self->reads)
            size_set_add(reads, *x);
}

// siblings.rs:197-199
struct siblings_part_plan_value_list siblings_part_plan_value_child_slice(
    const struct siblings_part_plan_value *self) {
    return self->children.some ? self->children.value : (struct siblings_part_plan_value_list){};
}

// siblings.rs:203-206
bool siblings_holds(struct slice part, struct slice path) {
    struct slice rest;
    if (!slice_strip_prefix(path, part, &rest))
        return false;
    return !rest.length || rest.at[0] == '/' || rest.at[0] == ':';
}

// siblings.rs:209-212
// Whether the site at `part` is one of the children of the node at `node`.
static bool siblings_is_child(struct slice node, struct slice part) {
    struct slice position, digits;
    if (!slice_strip_prefix(part, node, &position) || !slice_strip_prefix(position, TEXT("/"), &digits))
        return false;
    for (uint32_t i = 0; i < digits.length; i++)
        if (!is_ascii_digit((uint8_t)digits.at[i]))
            return false;
    return true;
}

// siblings.rs:215-225
void siblings_along(struct siblings_part_plan_value_list *parts, struct slice path,
                    void (*edit)(void *context, struct siblings_part_plan_value *), void *context) {
    uint32_t at = 0;
    while (at < parts->count && !siblings_holds(parts->at[at].path, path))
        at++;
    if (at == parts->count)
        return;
    struct siblings_part_plan_value *part = &parts->at[at];
    edit(context, part);
    if (part->children.some) {
        struct siblings_part_plan_value_list below =
            siblings_part_plan_value_list_clone(part->children.value);
        siblings_along(&below, path, edit, context);
        part->children = (struct siblings_part_plan_value_list_option){true, below};
    }
}

// The byte that follows `path` in `write`, when `write` starts with `path` and is longer.
static bool siblings_next_byte(struct slice write, struct slice path, uint8_t *byte) {
    struct slice rest;
    if (!slice_strip_prefix(write, path, &rest) || !rest.length)
        return false;
    *byte = (uint8_t)rest.at[0];
    return true;
}

// siblings.rs:228-247
bool siblings_has_write_under(struct slice_list writes, struct slice path) {
    uint32_t start = 0, end = writes.count;
    while (start < end) {
        uint32_t mid = start + (end - start) / 2;
        if (slice_compare(writes.at[mid], path) < 0)
            start = mid + 1;
        else
            end = mid;
    }
    if (start == writes.count)
        return false;
    struct slice first;
    if (!slice_strip_prefix(writes.at[start], path, &first))
        return false;
    if (!first.length || first.at[0] == '/' || first.at[0] == ':')
        return true;
    // Neighboring names can share the whole prefix. Seek each delimiter
    // within that run instead of scanning every name before it.
    static const uint8_t SEPARATORS[] = {'/', ':'};
    for (uint32_t s = 0; s < 2; s++) {
        uint8_t separator = SEPARATORS[s];
        if ((uint8_t)first.at[0] >= separator)
            continue;
        uint32_t lo = start, hi = writes.count;
        while (lo < hi) {
            uint32_t mid = lo + (hi - lo) / 2;
            uint8_t byte;
            if (siblings_next_byte(writes.at[mid], path, &byte) && byte < separator)
                lo = mid + 1;
            else
                hi = mid;
        }
        uint8_t byte;
        if (lo < writes.count && siblings_next_byte(writes.at[lo], path, &byte) && byte == separator)
            return true;
    }
    return false;
}

// siblings.rs:255-260
struct siblings_part_plan_value siblings_plan_value_part(struct slice path) {
    return (struct siblings_part_plan_value){.path = path};
}

// siblings.rs:251-253
bool siblings_plan_value_can_select(const struct siblings_plan_value *self, struct size_set reads) {
    return siblings_disjoint(self->changed, reads) && self->parts.count > 0 && !self->parts.at[0].volatile_;
}

// siblings.rs:263-267
void siblings_plan_value_invalidate(struct siblings_plan_value *self) {
    struct siblings_frame_plan_value *frame = LAST(self->stack);
    if (frame)
        frame->volatile_ = true;
}

// siblings.rs:270-272
bool siblings_plan_value_is_empty(const struct siblings_plan_value *self) {
    return self->parts.count == 0;
}

// siblings.rs:275-277
void siblings_plan_value_clear(struct siblings_plan_value *self) {
    self->parts.count = 0;
}

// siblings.rs:280-285
bool siblings_plan_value_stand(const struct siblings_plan_value *self) {
    if (siblings_plan_value_is_empty(self) || self->writes.count)
        return false;
    for (uint32_t i = 0; i < self->parts.count; i++)
        if (self->parts.at[i].reads && !siblings_disjoint(self->changed, *self->parts.at[i].reads))
            return false;
    return true;
}

// siblings.rs:288-290
void siblings_plan_value_retain_writes(struct siblings_plan_value *self,
                                       bool (*kept)(void *context, struct slice), void *context) {
    RETAIN(w, &self->writes, kept(context, *w));
}

// siblings.rs:293-295
size_t siblings_plan_value_bytes(const struct siblings_plan_value *self) {
    size_t sum = 0;
    for (uint32_t i = 0; i < self->parts.count; i++)
        sum += self->parts.at[i].bytes;
    return sum;
}

static void siblings_set_volatile(void *context, struct siblings_part_plan_value *part) {
    (void)context;
    part->volatile_ = true;
}

// siblings.rs:298-300
void siblings_plan_value_renew(struct siblings_plan_value *self, struct slice path) {
    siblings_along(&self->parts, path, siblings_set_volatile, nullptr);
}

struct siblings_count_edit {
    struct slice node;
    ptrdiff_t rows, bytes;
};

static void siblings_count_part(void *context, struct siblings_part_plan_value *part) {
    struct siblings_count_edit *edit = context;
    part->bytes += (size_t)edit->bytes;
    if (siblings_is_child(edit->node, part->path)) {
        part->rows += (size_t)edit->rows;
        part->old_rows += (size_t)edit->rows;
    }
}

// siblings.rs:304-312
void siblings_plan_value_count(struct siblings_plan_value *self, struct slice node, struct slice path,
                               ptrdiff_t rows, ptrdiff_t bytes) {
    struct siblings_count_edit edit = {node, rows, bytes};
    siblings_along(&self->parts, path, siblings_count_part, &edit);
}

// siblings.rs:316-331
struct offset_option siblings_plan_value_moved(const struct siblings_plan_value *self, struct slice node,
                                               struct slice path) {
    struct siblings_part_plan_value_list parts = self->parts;
    for (;;) {
        uint32_t at = 0;
        while (at < parts.count && !siblings_holds(parts.at[at].path, path))
            at++;
        if (at == parts.count)
            return (struct offset_option){};
        if (parts.at[at].reuse) {
            uint32_t earlier = siblings_is_child(node, parts.at[at].path) ? at : 0;
            ptrdiff_t sum = 0;
            for (uint32_t i = 0; i < earlier; i++)
                sum += (ptrdiff_t)parts.at[i].rows - (ptrdiff_t)parts.at[i].old_rows;
            return (struct offset_option){true, sum};
        }
        parts = siblings_part_plan_value_child_slice(&parts.at[at]);
    }
}

// siblings.rs:335-345
size_t siblings_plan_value_standing_before(const struct siblings_plan_value *self, struct slice node,
                                           struct slice path) {
    struct siblings_part_plan_value_list parts = self->parts;
    for (;;) {
        uint32_t at = 0;
        while (at < parts.count && !siblings_holds(parts.at[at].path, path))
            at++;
        if (at == parts.count)
            return 0;
        if (siblings_is_child(node, parts.at[at].path)) {
            struct siblings_part_plan_value_list before = {parts.at, at, 0};
            size_t rows = 0;
            EACH (p, siblings_spans(before))
                if ((*p)->reuse)
                    rows += (*p)->rows;
            return rows;
        }
        parts = siblings_part_plan_value_child_slice(&parts.at[at]);
    }
}

// siblings.rs:349-354
bool siblings_plan_value_require_complete(struct siblings_plan_value *self) {
    self->parts.count = 0;
    self->refreshed.count = 0;
    self->disabled = true;
    return TAKE(&self->reused) != 0;
}

// siblings.rs:358-363
bool siblings_plan_value_restart(struct siblings_plan_value *self, struct size_set *reads) {
    EACH (frame, self->stack)
        EACH (x, frame->earlier)
            size_set_add(reads, *x);
    self->stack.count = 0;
    return siblings_plan_value_require_complete(self);
}

// siblings.rs:368-385
void siblings_plan_value_occurrences(struct siblings_plan_value *self, struct slice_list paths,
                                     struct plan_value_list items,
                                     bool (*same)(const struct plan_value *, const struct plan_value *)) {
    if (self->disabled)
        return;
    bool same_paths = self->parts.count == paths.count;
    for (uint32_t i = 0; same_paths && i < paths.count; i++)
        same_paths = slice_equal(self->parts.at[i].path, paths.at[i]);
    if (!same_paths) {
        struct siblings_part_plan_value_list parts = {};
        for (uint32_t i = 0; i < paths.count; i++)
            PUSH(&parts, siblings_plan_value_part(paths.at[i]));
        self->parts = parts;
    }
    uint32_t n = self->parts.count < items.count ? self->parts.count : items.count;
    for (uint32_t i = 0; i < n; i++) {
        struct siblings_part_plan_value *part = &self->parts.at[i];
        const struct plan_value *item = &items.at[i];
        if (part->item.some && same(&part->item.value, item))
            continue;
        // Descendants can capture this binding without reading a cell.
        // Keep the row span, but rebuild everything below it.
        part->children = (struct siblings_part_plan_value_list_option){};
        part->item = (struct plan_value_option){true, plan_value_clone(item)};
        part->volatile_ = true;
    }
}
