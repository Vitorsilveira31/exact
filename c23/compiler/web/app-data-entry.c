// web/src/app_data_rust_plan.rs and app_data_rust.rs
#include "app-data.h"
#include "publish.h"
#include "source-range.h"
#include "../driver/fixed-answers.h"
#include "../selection/check-diagnostics.h"

static bool fixed_lifetime(const struct resources_row *row) {
    return !row->reader && !row->keep && !row->transient && !row->placeholder.some
           && !row->each.len && !row->gate.len;
}

static bool reads_host(enum stdlib call) {
    switch (call) {
    case STDLIB_T:
    case STDLIB_PERFORMANCE_NOW:
    case STDLIB_SHARED_FILES:
    case STDLIB_FRAME:
    case STDLIB_MEASURE:
    case STDLIB_RANGE_FRAME:
    case STDLIB_ELEMENT_FROM_POINT:
    case STDLIB_ELEMENTS_FROM_POINT:
    case STDLIB_QUERY_SELECTOR_ALL:
    case STDLIB_SCROLL_METRICS:
    case STDLIB_LANG_OF:
        return true;
    default:
        return false;
    }
}

static void arguments(const struct plan *plan, struct args_range args, struct plan_code_list *pending) {
    for (uint32_t i = 0; i < args.len; i++)
        PUSH(pending, plan_arg(plan, args.start + i)->expr);
}

// A slot initializer matters at entry. Later writes affect the query only if
// its own inputs read the written slot, not if an initializer once read it.
static bool fixed_inputs(const struct plan *plan, const struct resources_row *row, const struct u32_set *writes) {
    struct plan_code_list pending = {};
    struct u64_set seen = {};
    arguments(plan, row->args, &pending);
    while (pending.count) {
        struct plan_code code = pending.at[--pending.count];
        if (!u64_set_add(&seen, ((uint64_t)code.offset << 32) | code.len))
            continue;
        EACH (result, bytecode_instructions_of(plan_code_at(plan, code))) {
            if (!result->ok)
                return false;
            enum opcode op = result->value.op;
            uint32_t id = (uint32_t)result->value.args.at[0];
            if (opcode_reads_mutation(op))
                return false;
            struct generated_operand_list operands = opcode_operands(op);
            if (operands.count == 1 && operands.at[0].kind == GENERATED_OPERAND_IDX
                && slice_is(operands.at[0].idx, "resources")) {
                const struct resources_row *input = plan_resource(plan, id);
                if (plan_pagination(plan, id) || !fixed_lifetime(input)
                    || !web_app_data_source(plan, plan_str(plan, input->source)))
                    return false;
                arguments(plan, input->args, &pending);
                continue;
            }
            switch (op) {
            case OPCODE_LOAD_SLOT: {
                const struct slots_row *slot = plan_slot(plan, id);
                if (slot->persist || slot->owner.some || slot->late || (plan->router.some && plan->router.value == id))
                    return false;
                if (!writes)
                    PUSH(&pending, slot->init);
                else if (u32_set_has(*writes, id))
                    return false;
                break;
            }
            case OPCODE_LOAD_DERIVE: {
                const struct derives_row *derive = plan_derive(plan, id);
                if (derive->owner.some)
                    return false;
                PUSH(&pending, derive->body);
                break;
            }
            case OPCODE_LOAD_PARAM:
            case OPCODE_LOAD_BOUND:
            case OPCODE_LOAD_ITEM:
            case OPCODE_LOAD_INDEX:
            case OPCODE_NATIVE_PROPS:
                return false;
            case OPCODE_CALL:
                if (reads_host((enum stdlib)id))
                    return false;
                break;
            default:
                break;
            }
        }
        EACH (result, plan->route_results) {
            if (!plan_code_equal(plan_action(plan, result->action)->body, code))
                continue;
            arguments(plan, result->args, &pending);
            if (result->receiver.some)
                PUSH(&pending, plan_action(plan, result->receiver.value)->body);
        }
    }
    return true;
}

struct refreshes {
    const struct plan *plan;
    struct u64_set visited;
    struct u32_set resources;
};

// Only live bodies can force a refresh. Unused code can retain resource
// indices from before lowering discarded an unread host resource.
static void collect_refreshes(void *raw, struct plan_code code) {
    struct refreshes *reads = raw;
    if (!u64_set_add(&reads->visited, ((uint64_t)code.offset << 32) | code.len))
        return;
    EACH (step, bytecode_instructions_of(plan_code_at(reads->plan, code)))
        if (step->ok && step->value.op == OPCODE_REFRESH)
            u32_set_add(&reads->resources, (uint32_t)step->value.args.at[0]);
}

static struct slice first_bound(const struct plan *plan, uint32_t ty, struct slice path,
                                struct u32_set *seen) {
    if (!u32_set_add(seen, ty))
        return (struct slice){};
    struct u32_option bound = plan_list_maximum(plan, ty);
    if (bound.some)
        return format(". The list `{}` declares a maximum of {} and this entry has no enforcing carrier",
                      path, bound.value);
    const struct types_row *row = plan_type(plan, ty);
    if (row->elem.some && (row->kind == TYPE_KIND_LIST || row->kind == TYPE_KIND_OPTION))
        return first_bound(plan, row->elem.value, row->kind == TYPE_KIND_LIST ? format("{}[]", path) : path, seen);
    if (row->kind == TYPE_KIND_RECORD) {
        for (uint32_t i = 0; i < row->fields.len; i++) {
            const struct fields_row *field = plan_field(plan, row->fields.start + i);
            struct slice message = first_bound(plan, field->ty, format("{}.{}", path, plan_str(plan, field->name)), seen);
            if (message.length)
                return message;
        }
    }
    return (struct slice){};
}

static bool missing(const struct plan *plan, struct rust_answer_refusal *error, struct slice source,
                    struct str_id name, uint32_t ty, struct slice reason) {
    struct u32_set seen = {};
    struct slice extra = {};
    if (plan->list_maxima.count)
        extra = first_bound(plan, ty, plan_str(plan, name), &seen);
    error->id = TEXT("web.rust-bake-carrier");
    error->source = source;
    error->detail = extra.length ? format("{}{}", reason, extra) : reason;
    return false;
}

static bool admitted(const struct plan *plan, struct rust_answer_refusal *error) {
    struct u32_set known = {}, writes = {};
    const struct resources_row *first = nullptr;
    EACH (row, plan->resources) {
        struct slice source = plan_str(plan, row->source);
        if (!first && slice_equal(source, error->source))
            first = row;
        uint32_t i = (uint32_t)(row - plan->resources.at);
        if (web_app_data_source(plan, source) && !plan_pagination(plan, i) && fixed_lifetime(row)
            && fixed_inputs(plan, row, nullptr))
            u32_set_add(&known, i);
    }
    if (!known.count) {
        struct slice reason = TEXT("Arguments are not known at publication");
        if (first)
            return missing(plan, error, error->source, first->name, first->ty, reason);
        error->id = TEXT("web.rust-bake-carrier");
        error->detail = reason;
        return false;
    }

    struct refreshes reads = {.plan = plan};
    plan_each_code(plan, collect_refreshes, &reads);
    EACH (row, plan->mutation_refreshes)
        u32_set_add(&reads.resources, row->resource);
    EACH (row, plan->resources)
        if (row->placeholder.some)
            u32_set_add(&reads.resources, row->placeholder.value);
    EACH (row, plan->mutations)
        u32_set_add(&writes, row->slot);
    const struct mutations_row *send = nullptr;
    struct slice target = {};
    EACH (step, bytecode_instructions(plan_code_bytes(plan))) {
        if (!step->ok)
            continue;
        if (step->value.op == OPCODE_STORE_SLOT)
            u32_set_add(&writes, (uint32_t)step->value.args.at[0]);
        if (!send && step->value.op == OPCODE_SEND) {
            struct slice source = plan_str(plan, (struct str_id){(uint32_t)step->value.args.at[1]});
            if (web_app_data_source(plan, source)) {
                target = source;
                send = plan_mutation(plan, (uint32_t)step->value.args.at[0]);
            }
        }
    }
    EACH (row, plan->resources) {
        struct slice source = plan_str(plan, row->source);
        if (!web_app_data_source(plan, source))
            continue;
        uint32_t i = (uint32_t)(row - plan->resources.at);
        if (!u32_set_has(known, i) || u32_set_has(reads.resources, i)
            || (writes.count && !fixed_inputs(plan, row, &writes)))
            return missing(plan, error, source, row->name, row->ty,
                           TEXT("The source still needs a carrier for runtime arguments or refresh"));
    }
    if (send)
        return missing(plan, error, target, send->name, send->ty, TEXT("An app mutation needs a runtime carrier"));
    return true;
}

static struct json declaration(const struct plan *plan, const struct source_map *map, struct slice directory,
                               struct slice source, bool check) {
    if (!map->sites || !map->sources)
        return json_null();
    struct slice name = source;
    EACH (row, plan->resources)
        if (slice_equal(plan_str(plan, row->source), source)) {
            name = plan_str(plan, row->name);
            break;
        }
    const struct sites *sites = map->sites;
    const struct sites_declared_list lists[] = {sites->slots, sites->derives, sites->resources, sites->actions};
    for (size_t i = 0; i < sizeof lists / sizeof *lists; i++) {
        EACH (site, lists[i]) {
            if (!slice_equal(site->name, name))
                continue;
            struct json range = web_source_range(map, directory, site->span, site->span);
            if (check && range.kind == JSON_OBJECT) {
                struct slice file = sources_sources_path(map->sources, site->span);
                json_set(&range, TEXT("file"), json_text(check_display_path(file)));
            }
            return range;
        }
    }
    return json_null();
}

static void report(struct json_list *findings, struct slice id, struct slice message, struct json range) {
    struct slice title = TEXT("Use a checked value-only source with fixed publication arguments, then rebuild");
    struct slice_list command = TEXTS(TEXT("exact"), TEXT("--static-web"), TEXT("build"), TEXT("<app>"),
                                      TEXT("--out"), TEXT("<directory>"));
    if (slice_starts(id, TEXT("toolchain."))) {
        title = TEXT("Check the app’s pinned toolchain release");
        command = TEXTS(TEXT("exact"), TEXT("update"), TEXT("--check"));
    } else if (slice_is(id, "web.rust-bake-tool")) {
        title = TEXT("Build exact-web-bake beside exact");
        command = TEXTS(TEXT("cargo"), TEXT("build"), TEXT("--release"), TEXT("-p"), TEXT("exact-web-bake"));
    }
    web_refusal(findings, id, TEXT("finding"), message, title, range, false);
    struct json *finding = &findings->at[findings->count - 1];
    json_set(finding, TEXT("host_fact"), json_null());
    struct json fixes = json_member(finding, TEXT("fixes"));
    struct json *action = json_get(&fixes.array.at[0], TEXT("action"));
    json_set(action, TEXT("argv"), json_texts(command));
}

bool web_rust_data(struct plan *plan, const struct source_map *map, const struct manifest *manifest,
                   struct slice directory, struct slice package, struct web_build *build, struct slice *error) {
    EACH (row, plan->sources) {
        struct slice source = plan_str(plan, row->name);
        if (!web_app_data_source(plan, source))
            continue;
        struct rust_answer_refusal failure = {.source = source};
        struct slice *digest = build->recording ? &build->recording->app_data_wasm_sha256 : nullptr;
        if (admitted(plan, &failure)
            && fixed_rust_answers(plan, manifest, directory, package, digest, &failure))
            return true;
        struct json range = declaration(plan, map, directory, failure.source, build->check_session != nullptr);
        *error = format("App source {}: {}", failure.source, failure.detail);
        report(&build->findings, failure.id, *error, range);
        return false;
    }
    return true;
}
