// layout/api/src/incremental/calculations.rs
#include "../layout.h"

// The bits of each part of an entry, which the sharing compares and hashes.
static bool calculation_bits_equal(struct calc_expression a, struct calc_expression b) {
    struct u64_u64_authored_percentage_triple x = calculations_bits(a), y = calculations_bits(b);
    return x.first == y.first && x.second == y.second && x.third.coeff_lo == y.third.coeff_lo
           && x.third.coeff_hi == y.third.coeff_hi && x.third.exponent == y.third.exponent;
}

// The hash of the entries as the Rust `DefaultHasher` gives it, with its `finish`.
static uint64_t calculations_hash(const struct calc_expression *value, size_t len) {
    struct default_hasher hasher = default_hasher_new();
    for (size_t i = 0; i < len; i++) {
        struct u64_u64_authored_percentage_triple bits = calculations_bits(value[i]);
        default_hasher_write_u64(&hasher, bits.first);
        default_hasher_write_u64(&hasher, bits.second);
        default_hasher_write_u32(&hasher, bits.third.coeff_lo);
        default_hasher_write_u32(&hasher, bits.third.coeff_hi);
        default_hasher_write_i32(&hasher, bits.third.exponent);
    }
    return hasher.value ^ (hasher.value >> 32);
}

struct share_context {
    struct calculations_owners *owners;
    const struct calc_expression *stored;
    const struct calc_expression *value;
    size_t len;
};

static bool share_equal(void *context, uint32_t number) {
    struct share_context *c = context;
    struct layout_calculations_record *record =
        calc_id_layout_calculations_record_map_get(c->owners->records, (struct calc_id){number});
    if (record->len != c->len)
        return false;
    for (size_t i = 0; i < c->len; i++) {
        if (!calculation_bits_equal(c->stored[number + i], c->value[i]))
            return false;
    }
    return true;
}

// calculations.rs:67-74
struct calculations_owners calculations_owners_new(size_t kept) {
    return (struct calculations_owners){.kept = kept};
}

// calculations.rs:62-64
struct u64_u64_authored_percentage_triple calculations_bits(struct calc_expression e) {
    return (struct u64_u64_authored_percentage_triple){double_bits(e.px), double_bits(e.fraction), e.percent};
}

// calculations.rs:78-109
struct calc_id_use_option_pair calculations_owners_share(struct calculations_owners *self,
                                                         struct calc_expression_list *entries,
                                                         struct calc_id added) {
    size_t start = added.value;
    const struct calc_expression *value = entries->at + start;
    size_t len = entries->count - start;
    uint64_t hash = calculations_hash(value, len);
    struct share_context context = {self, entries->at, value, len};
    uint32_t found = hash_index_find(self->ids, hash, share_equal, &context);
    if (found != NONE) {
        entries->count = (uint32_t)start;
        return (struct calc_id_use_option_pair){{found}, {}};
    }
    struct calc_id_list *spare = size_calc_id_list_map_get(self->spare, len);
    struct calc_id *reused = spare ? POP(spare) : nullptr;
    struct calc_id id = reused ? *reused : added;
    if (reused) {
        if (entries->count > start)
            memmove(entries->at + id.value, entries->at + start,
                    (entries->count - start) * sizeof *entries->at);
        entries->count = (uint32_t)start;
    }
    struct layout_calculations_record record = {hash, len, 0};
    calc_id_layout_calculations_record_map_put(&self->records, id, record);
    hash_index_add(&self->ids, hash, id.value);
    struct use stored = {.kind = USE_STORED, .stored = {.appended = reused == nullptr}};
    return (struct calc_id_use_option_pair){id, {true, stored}};
}

// calculations.rs:112-123
struct layout_calculations_record_option calculations_owners_detach(struct calculations_owners *self,
                                                                    struct calc_id id) {
    struct layout_calculations_record *record = calc_id_layout_calculations_record_map_get(self->records, id);
    if (!record)
        return (struct layout_calculations_record_option){};
    record->users -= 1;
    if (record->users != 0)
        return (struct layout_calculations_record_option){};
    struct layout_calculations_record removed = {};
    calc_id_layout_calculations_record_map_remove(&self->records, id, &removed);
    hash_index_remove(&self->ids, removed.hash, id.value);
    return (struct layout_calculations_record_option){true, removed};
}

// calculations.rs:127-148
struct calc_id calculations_owners_intern(struct calculations_owners *self, struct calc_table *calc,
                                          struct txn_state *txn, struct calc_id added) {
    struct calc_id_use_option_pair shared = calculations_owners_share(self, &calc->expressions, added);
    struct calc_id id = shared.first;
    struct use_option stored = shared.second;
    if (stored.some || !txn->active)
        calc_id_layout_calculations_record_map_get(self->records, id)->users += 1;
    if (!stored.some)
        return id;
    // An adjusted comparison is a user of the comparison it adjusts.
    struct calc_id root = calc_table_adjustment(calc, id).first;
    if (root.value != id.value) {
        struct layout_calculations_record *record =
            calc_id_layout_calculations_record_map_get(self->records, root);
        if (record)
            record->users += 1;
    }
    if (txn->active) {
        txn->other_dirty = true;
        incremental_chunked_txn_undo_push(&txn->undo, (struct txn_undo){
                                                          .kind = TXN_UNDO_CALCULATION,
                                                          .calculation = {id, stored.value},
                                                      });
    }
    return id;
}

struct change_context {
    struct calculations_owners *owners;
    struct incremental_chunked_txn_undo *undo;
    struct use change;
};

static void change_read(void *context, struct length_value value) {
    struct change_context *c = context;
    if (value.kind != LENGTH_VALUE_CALC)
        return;
    struct layout_calculations_record *record =
        calc_id_layout_calculations_record_map_get(c->owners->records, value.calc);
    if (!record)
        return;
    record->users += c->change.kind == USE_ATTACHED;
    incremental_chunked_txn_undo_push(c->undo, (struct txn_undo){
                                                   .kind = TXN_UNDO_CALCULATION,
                                                   .calculation = {value.calc, c->change},
                                               });
}

// calculations.rs:150-164
void calculations_owners_change(struct calculations_owners *self, struct incremental_chunked_txn_undo *undo,
                                struct use change, struct calculations_lengths lengths) {
    struct change_context context = {self, undo, change};
    if (lengths.kind == CALCULATIONS_LENGTHS_BOX)
        style_box_style_visit_all_lengths(lengths.box, change_read, &context);
    else
        style_text_style_visit_lengths(lengths.text, change_read, &context);
}

// calculations.rs:166-195
void calculations_owners_end(struct calculations_owners *self, struct calc_table *calc, struct calc_id id,
                             struct use change, bool commit) {
    bool ends = change.kind == USE_STORED || (change.kind == USE_ATTACHED && !commit)
                || (change.kind == USE_DETACHED && commit);
    if (!ends)
        return;
    struct layout_calculations_record_option detached = calculations_owners_detach(self, id);
    if (!detached.some)
        return;
    struct layout_calculations_record record = detached.value;
    struct calc_id root = calc_table_adjustment(calc, id).first;
    size_t start = id.value;
    size_t end = start + record.len;
    if (!commit && change.kind == USE_STORED && change.stored.appended) {
        if (start < calc->expressions.count)
            calc->expressions.count = (uint32_t)start;
    } else {
        for (size_t i = start; i < end; i++)
            calc->expressions.at[i] = (struct calc_expression){};
        struct calc_id_list *spare = size_calc_id_list_map_entry(&self->spare, record.len, nullptr);
        PUSH(spare, id);
    }
    if (root.value != id.value) {
        calculations_owners_end(self, calc, root, (struct use){.kind = USE_DETACHED}, true);
    } else if (commit && self->records.count == 0) {
        size_t kept = self->kept;
        if (kept < calc->expressions.count)
            calc->expressions.count = (uint32_t)kept;
        calculations_owners_restart(self, kept);
    }
}

// calculations.rs:197-199
void calculations_owners_restart(struct calculations_owners *self, size_t kept) {
    *self = calculations_owners_new(kept);
}

static void is_named_by_read(void *context, struct length_value value) {
    if (value.kind == LENGTH_VALUE_CALC)
        *(bool *)context = true;
}

// calculations.rs:201-205
bool calculations_owners_is_named_by(const struct calculations_owners *self,
                                     const struct style_box_style *style) {
    (void)self;
    bool found = false;
    style_box_style_visit_all_lengths(style, is_named_by_read, &found);
    return found;
}

// calculations.rs:207-220
void calculations_owners_state_text(const struct calculations_owners *self, struct builder *out) {
    bool spare_used = false;
    EACH (spare, self->spare) {
        if (spare->value.count)
            spare_used = true;
    }
    if (!self->records.count && !spare_used)
        return;
    put(out, TEXT("calculation users ["));
    bool first = true;
    EACH (record, self->records) {
        if (!first)
            put(out, TEXT(", "));
        first = false;
        put_format(out, "(CalcId({}), Record {{ hash: {}, len: {}, users: {} }})", record->key.value,
                   record->value.hash, record->value.len, record->value.users);
    }
    put(out, TEXT("] spare ["));
    first = true;
    EACH (spare, self->spare) {
        if (!spare->value.count)
            continue;
        if (!first)
            put(out, TEXT(", "));
        first = false;
        put_format(out, "({}, [", spare->key);
        bool first_id = true;
        EACH (id, spare->value) {
            if (!first_id)
                put(out, TEXT(", "));
            first_id = false;
            put_format(out, "CalcId({})", id->value);
        }
        put(out, TEXT("])"));
    }
    put(out, TEXT("]\n"));
}

// calculations.rs:227-232
void layout_job_share_calculations(struct layout_job *self) {
    struct calc_table *calc = &self->tree.calc;
    if (!calc->owners)
        calc->owners = BOX(calculations_owners_as_calculations_sharing(
            BOX(calculations_owners_new(calc->expressions.count))));
}

// calculations.rs:235-243
struct calc_id layout_job_interned(struct layout_job *self, struct calc_id added) {
    struct calc_table *calc = &self->tree.calc;
    struct calculations_sharing *owners = calc->owners;
    if (!owners)
        return calc_table_find(calc, added);
    calc->owners = nullptr;
    struct calc_id id = owners->intern(owners->self, calc, &self->state.txn, added);
    calc->owners = owners;
    return id;
}

struct use_change_context {
    struct calculations_sharing *owners;
    struct incremental_chunked_txn_undo *undo;
};

static void use_change(void *context, struct use change, struct calculations_lengths lengths) {
    struct use_change_context *c = context;
    c->owners->change(c->owners->self, c->undo, change, lengths);
}

// calculations.rs:248-263
void layout_job_use_calculations(
    struct layout_job *self,
    void (*edit)(void *context, struct simple_tree *,
                 void (*)(void *context, struct use, struct calculations_lengths), void *),
    void *context) {
    if (!self->state.txn.active)
        return;
    struct calculations_sharing *owners = self->tree.calc.owners;
    if (!owners)
        return;
    self->tree.calc.owners = nullptr;
    struct use_change_context change = {owners, &self->state.txn.undo};
    edit(context, &self->tree, use_change, &change);
    self->tree.calc.owners = owners;
}

// calculations.rs:266-272
void layout_job_end_use(struct layout_job *self, struct calc_id id, struct use change, bool commit) {
    struct calculations_sharing *owners = self->tree.calc.owners;
    if (!owners)
        return;
    self->tree.calc.owners = nullptr;
    owners->end(owners->self, &self->tree.calc, id, change, commit);
    self->tree.calc.owners = owners;
}
