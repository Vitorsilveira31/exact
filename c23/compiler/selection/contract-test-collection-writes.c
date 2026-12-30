// engine/origin/src/hook.rs and engine/origin-state/src/capture.rs
#include "contract-test-collection.h"
#include "../base/command.h"

struct marked_action {
    // A marked step can recover its action without changing any scope callbacks.
    struct core_eval_scope scope;
    struct test_collection *store;
    struct core_eval_step_list original;
    struct u8_list code;
    struct plan_value_list slots;
};

static bool refuse(struct trap *error, size_t pc, struct slice reason) {
    *error = (struct trap){.kind = TRAP_MISSING_CAPABILITY, .missing_capability = {pc, reason}};
    return false;
}

static struct u32_list_option markers(void *context, uint32_t action) {
    struct test_collection *store = context;
    struct u32_list offsets = {};
    EACH (site, store->declaration->sites)
        if (site->action == action)
            PUSH(&offsets, site->statement_offset);
    return (struct u32_list_option){offsets.count != 0, offsets};
}

static bool make_key(struct plan_value *key) {
    uint8_t random[16];
    struct file_error error;
    if (!random_fill(random, sizeof(random), &error))
        return false;
    const char *digits = "0123456789abcdef";
    char hex[32];
    for (unsigned i = 0; i < sizeof(random); i++) {
        hex[i * 2] = digits[random[i] >> 4];
        hex[i * 2 + 1] = digits[random[i] & 15];
    }
    *key = plan_value_str(slice_copy((struct slice){hex, sizeof(hex)}));
    return true;
}

static bool valid_field(const struct plan *plan, uint32_t id, const struct plan_value *value) {
    switch (plan_type(plan, plan_field(plan, id)->ty)->kind) {
    case TYPE_KIND_NUMBER:
        return value->kind == PLAN_VALUE_NUMBER && isfinite(value->number);
    case TYPE_KIND_STRING:
        return plan_value_as_str(value).some;
    case TYPE_KIND_BOOL:
        return value->kind == PLAN_VALUE_BOOL;
    default:
        return false;
    }
}

static bool place(struct plan_value_list rows, uint32_t key, struct slice wanted, uint32_t *index) {
    uint32_t lo = 0, hi = rows.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        struct slice id = plan_value_as_str(&rows.at[mid].record.at[key]).value;
        int order = slice_order(&id, &wanted);
        if (!order) {
            *index = mid;
            return true;
        }
        if (order < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    *index = lo;
    return false;
}

static void reject(struct test_collection *store, struct slice reason, struct slice message) {
    if (!store->reason.length) {
        store->reason = reason;
        store->message = message;
    }
}

// An absent put becomes visible only on readback. An absent set rejects
// the entire edit, including any other rows the action already displayed.
static void change(struct test_collection *store, struct plan_value_list *rows, enum collection_operation op,
                   struct slice key, struct plan_value value, struct u32_list places, bool preview) {
    uint32_t at;
    bool present = place(*rows, store->key, key, &at);
    if (!present) {
        if (op == COLLECTION_OPERATION_ADD || (op == COLLECTION_OPERATION_PUT && (!preview || store->projected)))
            INSERT(rows, at, value);
        else if (op == COLLECTION_OPERATION_SET && !preview)
            reject(store, TEXT("KeyMissing"), format("no row has this key at write {}. Use add or put", store->points));
    } else if (op == COLLECTION_OPERATION_ADD) {
        if (!preview)
            reject(store, TEXT("KeyPresent"), format("key exists at write {}. Use put", store->points));
    } else if (op == COLLECTION_OPERATION_REMOVE) {
        REMOVE(rows, at, 1);
    } else if (op == COLLECTION_OPERATION_PUT) {
        rows->at[at] = value;
    } else {
        struct plan_value_list edited = COPY(rows->at[at].record);
        for (uint32_t i = 0; i < places.count; i++)
            edited.at[places.at[i]] = value.record.at[i + 1];
        rows->at[at] = plan_value_record(edited);
    }
}

static bool apply_point(struct test_collection *store, const struct plan *plan, const struct write_site *site,
                        struct plan_value value, struct plan_value made) {
    const struct collection_declaration *d = store->declaration;
    struct fields_range fields = plan_type(plan, d->shape)->fields;
    struct slice_option key;
    struct u32_list places = {};
    switch (site->operation) {
    case COLLECTION_OPERATION_ADD:
    case COLLECTION_OPERATION_PUT:
        if (value.kind != PLAN_VALUE_RECORD)
            return false;
        if (site->operation == COLLECTION_OPERATION_ADD) {
            if (value.record.count + 1 != fields.len || store->key >= fields.len)
                return false;
            value.record = COPY(value.record);
            INSERT(&value.record, store->key, made);
        }
        if (value.record.count != fields.len)
            return false;
        for (uint32_t i = 0; i < fields.len; i++)
            if (!valid_field(plan, fields.start + i, &value.record.at[i]))
                return false;
        if (store->stamp) {
            size_t field = store->order.index;
            double prior = -INFINITY;
            EACH (row, store->staged)
                prior = fmax(prior, row->record.at[field].number);
            double stamp = fmax(value.record.at[field].number, nextafter(prior, INFINITY));
            if (!isfinite(stamp))
                return false;
            value.record = COPY(value.record);
            value.record.at[field].number = stamp;
        }
        key = plan_value_as_str(&value.record.at[store->key]);
        break;
    case COLLECTION_OPERATION_SET: {
        struct collection_error problem;
        uint32_t visits = 0;
        if (value.kind != PLAN_VALUE_RECORD
            || !collection_declaration_set_fields(d, plan, site, &visits, &places, &problem)
            || value.record.count != places.count + 1)
            return false;
        key = plan_value_as_str(&value.record.at[0]);
        for (uint32_t i = 0; i < places.count; i++) {
            uint32_t field = places.at[i];
            if (field >= fields.len || field == store->key
                || !valid_field(plan, fields.start + field, &value.record.at[i + 1]))
                return false;
        }
        break;
    }
    case COLLECTION_OPERATION_REMOVE:
        key = plan_value_as_str(&value);
        break;
    }
    if (!key.some)
        return false;
    // Primary family prefix and terminator, with a second byte for each escaped NUL.
    size_t bytes = 7 + 2 + key.value.length;
    for (size_t i = 0; i < key.value.length && bytes <= 1024; i++)
        bytes += key.value.at[i] == 0;
    if (bytes > 1024)
        reject(store, TEXT("InvalidWrite"), format("correct write {} (Length)", store->points));
    change(store, &store->staged, site->operation, key.value, value, places, false);
    change(store, &store->preview, site->operation, key.value, value, places, true);
    return true;
}

static bool marker(struct core_eval_frame *frame, const struct core_eval_step *step, struct trap *error) {
    struct marked_action *action = (struct marked_action *)frame->scope;
    const struct core_eval_step *original = &action->original.at[frame->next - 1];
    if (frame->callbacks.count)
        return original->run(frame, original, error);
    struct test_collection *store = action->store;
    const struct write_site *site = &store->declaration->sites.at[step->operand];
    bool binds = step->pc + 1 < action->code.count && action->code.at[step->pc + 1] == OPCODE_BIND_LOCAL;
    if (store->points == 8)
        return refuse(error, step->pc, TEXT("at most eight collection points in one turn: split the action"));
    struct plan_value made = {};
    if (site->operation == COLLECTION_OPERATION_ADD && !make_key(&made))
        return refuse(error, step->pc, TEXT("the platform could not supply a collection key"));
    struct fuel fuel = {};
    struct core_eval_frame arg = core_eval_frame_new(store->arguments[step->operand], frame->plan,
                                                     frame->scope, &fuel);
    arg.locals = COPY(frame->locals);
    struct plan_value value;
    TRY(core_eval_execute(&arg, &value, error));
    if (store->points == 0) {
        store->staged = COPY(store->rows);
        store->preview = COPY(store->rows);
    }
    if (!apply_point(store, frame->plan, site, value, made))
        return refuse(error, step->pc, TEXT("a collection write with a valid row and key"));
    store->points++;
    if (site->pending.some && site->result.some) {
        uint32_t pending = site->pending.value, result = site->result.value;
        bool seen = false;
        EACH (named, store->named)
            seen |= named->result == result;
        if (!seen)
            PUSH(&store->named, {pending, result, {action->slots.at[pending], action->slots.at[result]}});
    }
    if (!binds)
        return original->run(frame, original, error);
    if (site->operation != COLLECTION_OPERATION_ADD)
        return refuse(error, step->pc, TEXT("only an add can bind a new collection key"));
    PUSH(&frame->stack, made);
    return true;
}

static bool capture(void *context, const struct plan *plan, uint32_t id, struct core_eval_step_list steps,
                    struct core_eval_scope *scope, struct plan_value_list slots,
                    struct u32_plan_value_pair_list *writes, struct slice_list *journal, struct trap *error) {
    (void)journal;
    struct test_collection *store = context;
    struct marked_action action = {*scope, store, steps, plan_code_at(plan, plan_action(plan, id)->body), slots};
    struct core_eval_step_list marked = COPY(steps);
    for (uint32_t i = 0; i < store->declaration->sites.count; i++) {
        const struct write_site *site = &store->declaration->sites.at[i];
        if (site->action != id)
            continue;
        bool found = false;
        EACH (step, marked) {
            if (step->pc != site->statement_offset)
                continue;
            step->run = marker;
            step->operand = i;
            found = true;
            break;
        }
        if (!found)
            return refuse(error, site->statement_offset, TEXT("the action does not contain its collection marker"));
    }
    uint32_t before = store->points;
    uint32_t names = store->named.count;
    struct fuel fuel = {};
    struct core_eval_frame frame = core_eval_frame_new(marked, plan, &action.scope, &fuel);
    struct plan_value ignored;
    TRY(core_eval_execute(&frame, &ignored, error));
    if (before == store->points)
        return true;
    for (uint32_t i = names; i < store->named.count; i++) {
        struct origin_state_named named = store->named.at[i];
        PUSH(writes, {named.pending, {.kind = PLAN_VALUE_BOOL, .bool_ = true}});
        PUSH(writes, {named.result, {.kind = PLAN_VALUE_OPTION}});
    }
    PUSH(writes, {store->window, contract_test_window(store, store->preview)});
    return true;
}

static void conclude(void *context, bool refused) {
    struct test_collection *store = context;
    if (refused) {
        store->reason = store->message = (struct slice){};
    } else if (store->points) {
        if (!store->reason.length)
            store->rows = store->staged;
        store->posted = true;
        EXTEND(&store->pending, store->named);
    }
    store->points = 0;
    store->named.count = 0;
    store->preview = store->staged = (struct plan_value_list){};
}

struct action_hook contract_test_collection_hook(struct test_collection *store) {
    return (struct action_hook){store, markers, capture, conclude};
}
