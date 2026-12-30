// plan/src/collection/account.rs
#include "../plan.h"

static struct slice_option plan_account_resource(const struct plan *self);
static bool account_length(const struct collection_plan *plan, size_t len, uint32_t *out,
                           struct collection_error *error);

// account.rs:12-16
struct account_partition account_partition_keep_sealed(void) {
    return (struct account_partition){ACCOUNT_POLICY_KEEP_SEALED};
}

// account.rs:18-54
bool account_partition_validate(struct account_partition self, const struct collection_plan *plan,
                                struct collection_error *error) {
    const struct collection_declaration *decl = collection_plan_declaration(plan);
    if (decl->authority != ORIGIN || decl->served.some) {
        *error = collection_named(decl->name, (struct collection_refusal){.kind = COLLECTION_REFUSAL_AUTHORITY});
        return false;
    }
    if (self.policy != ACCOUNT_POLICY_KEEP_SEALED) {
        *error = collection_named(decl->name, (struct collection_refusal){.kind = COLLECTION_REFUSAL_ACCOUNT_POLICY});
        return false;
    }
    const struct plan *inner = collection_plan_plan(plan);
    EACH (row, inner->fetches) {
        struct slice name = plan_str(inner, plan_source(inner, row->source)->name);
        if (sources_is_account_source(name)) {
            *error = collection_named(decl->name, (struct collection_refusal){
                                                      .kind = COLLECTION_REFUSAL_ACCOUNT_FETCH,
                                                      .account_fetch = name,
                                                  });
            return false;
        }
    }
    bool found = false;
    EACH (row, inner->resources) {
        if (!slice_is(plan_str(inner, row->source), "exactAccount"))
            continue;
        found = true;
        const struct types_row *ty = plan_type(inner, row->ty);
        bool bad = ty->kind != TYPE_KIND_RECORD || ty->fields.len == 0;
        for (uint32_t i = 0; !bad && i < ty->fields.len; i++) {
            const struct fields_row *field = plan_field(inner, ty->fields.start + i);
            struct type_kind_option kind = sources_account_field(plan_str(inner, field->name));
            bad = !(kind.some && kind.value == plan_type(inner, field->ty)->kind);
        }
        if (bad) {
            *error = collection_named(decl->name,
                                      (struct collection_refusal){.kind = COLLECTION_REFUSAL_ACCOUNT_PROJECTION});
            return false;
        }
    }
    if (!found) {
        *error = collection_named(decl->name, (struct collection_refusal){.kind = COLLECTION_REFUSAL_ACCOUNT_SOURCE});
        return false;
    }
    return true;
}

// account.rs:117-152
bool collection_plan_from_plan_account(struct plan plan, struct collection_declaration declaration,
                                       struct account_partition partition,
                                       struct collection_plan_u8_list_pair *out,
                                       struct collection_error *error) {
    struct collection_plan_u8_list_pair made = {};
    if (!collection_plan_from_plan(plan, declaration, &made, error))
        return false;
    struct collection_plan wrapped = made.first;
    struct u8_list origin = made.second;
#if PLAN_ACCOUNT_WORK
    size_t inner = write_site_list_visits(wrapped.declaration.sites);
#endif
    if (!account_partition_validate(partition, &wrapped, error))
        return false;
    wrapped.account = (struct account_partition_option){true, partition};
    struct bytes_writer settings = bytes_writer_with_capacity(8);
    account_partition_write_fields(partition, &settings);
    struct u8_list settings_bytes = bytes_writer_into_vec(settings);
    struct bytes_writer frame = bytes_writer_with_capacity(20 + settings_bytes.count + origin.count);
    bytes_writer_bytes(&frame,
                       (struct u8_list){(uint8_t *)COLLECTION_MAGIC->at, sizeof COLLECTION_MAGIC->at, 0});
    bytes_writer_u64(&frame, ACCOUNT_ORIGIN_DIGEST);
    struct u8_list blocks[2] = {settings_bytes, origin};
    EACH (index, ACCOUNT_BLOCK_ORDER) {
        struct u8_list part = blocks[*index];
        uint32_t length = 0;
        if (!account_length(&wrapped, part.count, &length, error))
            return false;
        bytes_writer_u32(&frame, length);
        bytes_writer_bytes(&frame, part);
#if PLAN_ACCOUNT_WORK
        wrapped.account_work.blocks++;
        wrapped.account_work.payload_bytes += part.count;
#endif
    }
    struct u8_list bytes = bytes_writer_into_vec(frame);
#if PLAN_ACCOUNT_WORK
    wrapped.account_work.frame_site_visits = write_site_list_visits(wrapped.declaration.sites) - inner;
    wrapped.account_work.bytes = bytes.count;
#endif
    *out = (struct collection_plan_u8_list_pair){wrapped, bytes};
    return true;
}

#if PLAN_ACCOUNT_WORK
struct account_frame_work collection_plan_account_frame_work(const struct collection_plan *self) {
    struct account_frame_work work = self->account_work;
    struct write_site_list sites = self->declaration.sites;
    work.encodes = sites.work ? atomic_load_explicit(&sites.work->encodes, memory_order_relaxed) : 0;
    work.site_visits = write_site_list_visits(sites);
    return work;
}
#endif

// account.rs:465-470
static struct slice_option plan_account_resource(const struct plan *self) {
    EACH (row, self->resources) {
        struct slice name = plan_str(self, row->source);
        if (sources_is_account_source(name))
            return (struct slice_option){true, name};
    }
    return (struct slice_option){};
}

// The state of the search for a Send to an account source in the code.
struct account_call_scan {
    const struct plan *plan;
    struct slice_option *found;
};

static void account_call_scan_code(void *context, struct plan_code code) {
    struct account_call_scan *scan = context;
    if (scan->found->some)
        return;
    const struct plan *self = scan->plan;
    struct u8_list bytes = plan_code_at(self, code);
    struct bytes_reader reader = bytes_reader_new(bytes);
    uint32_t visits = 0;
    while (!bytes_reader_is_empty(&reader)) {
        size_t pc = bytes_reader_position(&reader);
        struct opcode_u32_option_pair_option instruction = collection_instruction(&reader, &visits);
        if (!instruction.some)
            break;
        if (instruction.value.first == OPCODE_SEND) {
            struct slice name = plan_str(self, (struct str_id){collection_word(bytes, pc + 5)});
            if (sources_is_account_source(name)) {
                *scan->found = (struct slice_option){true, name};
                break;
            }
        }
    }
}

// account.rs:473-504
struct slice_option plan_account_call(const struct plan *self) {
    struct slice_option found = plan_account_resource(self);
    // Every Send names its source by an interned string ID.
    bool has_account_string = false;
    if (!found.some && self->mutations.count) {
        EACH (name, self->strings) {
            if (sources_is_account_source(*name)) {
                has_account_string = true;
                break;
            }
        }
    }
    if (has_account_string) {
        struct account_call_scan scan = {self, &found};
        plan_each_code(self, account_call_scan_code, &scan);
    }
    return found;
}

// Lists cannot reach u32::MAX entries here, so the length is never refused.
static bool account_length(const struct collection_plan *plan, size_t len, uint32_t *out,
                           struct collection_error *error) {
    (void)plan;
    (void)error;
    *out = len;
    return true;
}
