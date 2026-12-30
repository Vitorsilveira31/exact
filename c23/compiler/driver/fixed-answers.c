// web/src/app_data_snapshot.rs and app_data_rust_plan.rs
#include "fixed-answers.h"
#include "../base/file.h"
#include "../base/command.h"

enum { snapshot_limit = 16 << 20, call_limit = 1024 };

static bool refuse(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static bool read_input(struct slice root, struct slice file, struct slice *out, struct slice *error) {
    struct slice path = path_join(root, file), actual;
    struct file_information info;
    if (!path_canonical(path, &actual, nullptr) || !slice_equal(actual, path)
        || !file_status(path, &info, nullptr) || info.kind != FILE_REGULAR)
        return refuse(error, format("Expected a regular app file at {}", file));
    if (info.size > snapshot_limit)
        return refuse(error, format("{} exceeds 16 MiB", file));
    if (!file_read_text(path, out, nullptr))
        return refuse(error, format("Could not read {}", file));
    return out->length <= snapshot_limit || refuse(error, format("{} exceeds 16 MiB", file));
}

static struct slice digest_text(struct u8_x32 bytes) {
    return hex_text(bytes.at, sizeof bytes.at);
}

static bool artifact_digest(struct json value) {
    if (value.kind != JSON_STRING || value.string.length != 64)
        return false;
    for (uint32_t i = 0; i < value.string.length; i++)
        if (!is_ascii_hex(value.string.at[i]))
            return false;
    return true;
}

static void add_segment(struct sha256 *hash, struct slice bytes) {
    char size[8];
    for (unsigned i = 0; i < 8; i++)
        size[i] = (char)((uint64_t)bytes.length >> (8 * i));
    sha256_add(hash, (struct slice){size, sizeof size});
    sha256_add(hash, bytes);
}

static void add_number(struct sha256 *hash, uint32_t value) {
    char bytes[4];
    for (unsigned i = 0; i < 4; i++)
        bytes[i] = (char)(value >> (8 * i));
    add_segment(hash, (struct slice){bytes, sizeof bytes});
}

// A type's key includes field order and list bounds, independent of the plan's table indices.
static bool shape_key(const struct plan *plan, struct shape_key *keys, uint32_t id, uint32_t depth,
                      bool numeric_kind, struct slice *error) {
    if (keys[id].array.kind == JSON_ARRAY)
        return true;
    if (depth > 64)
        return refuse(error, TEXT("Type exceeds 64 levels. Simplify the nested type."));
    const struct types_row *type = plan_type(plan, id);
    struct json element = json_null();
    if (type->elem.some) {
        TRY(shape_key(plan, keys, type->elem.value, depth + 1, numeric_kind, error));
        element = keys[type->elem.value].array;
    }
    struct json_list fields = {};
    for (uint32_t i = 0; i < type->fields.len; i++) {
        const struct fields_row *field = plan_field(plan, type->fields.start + i);
        TRY(shape_key(plan, keys, field->ty, depth + 1, numeric_kind, error));
        PUSH(&fields, JSON_LIST(json_text(plan_str(plan, field->name)), keys[field->ty].array));
    }
    struct u32_option bound = plan_list_maximum(plan, id);
    struct json kind = numeric_kind ? json_u64(type->kind) : json_text(type_kind_name(type->kind));
    struct json shape = JSON_LIST(kind, json_text(plan_str(plan, type->name)),
                                  bound.some ? json_u64(bound.value) : json_null(), element, json_array(fields));
    keys[id].digest = sha256(json_print(shape));
    struct json_list bytes = {};
    for (unsigned i = 0; i < 32; i++)
        PUSH(&bytes, json_u64(keys[id].digest.at[i]));
    keys[id].array = json_array(bytes);
    return true;
}

bool web_shape_key(const struct plan *plan, struct shape_key *keys, uint32_t id, bool numeric_kind,
                   struct slice *error) {
    return shape_key(plan, keys, id, 0, numeric_kind, error);
}

static bool bind_inputs(struct slice root, struct slice package, const struct plan *plan,
                        struct slice *out, struct slice *error) {
    struct slice cargo, rust;
    TRY(read_input(root, TEXT("rust/Cargo.toml"), &cargo, error));
    TRY(read_input(root, TEXT("rust/src/lib.rs"), &rust, error));
    struct sha256 hash = sha256_start();
    add_segment(&hash, TEXT("exact-rust-answers-1/wasm32/64MiB/10000000/record-order-1"));
    add_number(&hash, 1);
    add_segment(&hash, package);
    add_segment(&hash, cargo);
    add_segment(&hash, rust);
    struct slice_u32_map sources = {};
    for (uint32_t i = 0; i < plan->sources.count; i++) {
        struct slice name = plan_str(plan, plan->sources.at[i].name);
        if (!sources_host_owned_source(name))
            slice_u32_map_put(&sources, name, i);
    }
    if (!sources.count)
        return refuse(error, TEXT("The plan selects no Rust data source"));
    struct shape_key *keys = allocate(sizeof(*keys) * plan->types.count);
    EACH (entry, sources) {
        const struct sources_row *source = &plan->sources.at[entry->value];
        add_segment(&hash, entry->key);
        add_number(&hash, source->params.len);
        for (uint32_t i = 0; i <= source->params.len; i++) {
            uint32_t ty = i == source->params.len ? source->ty : plan_source_param(plan, source->params.start + i)->ty;
            TRY(web_shape_key(plan, keys, ty, false, error));
            add_segment(&hash, (struct slice){(const char *)keys[ty].digest.at, 32});
        }
    }
    *out = digest_text(sha256_finish(&hash));
    return true;
}

struct fixed_reply {
    struct slice encoded;
    struct plan_value_option value;
};

struct snapshot {
    struct slice module;
    bool bake_viewport;
    struct slice_u32_map indices;
    struct fixed_reply *replies;
    uint32_t used;
};

static bool read_snapshot(struct slice root, struct slice package, const struct plan *plan,
                          struct snapshot *snapshot, struct slice *error) {
    struct slice text, expected;
    TRY(read_input(root, TEXT("rust/answers.json"), &text, error));
    struct json file;
    if (!json_parse(text, &file, error) || file.kind != JSON_ARRAY || file.array.count != 2
        || file.array.at[0].kind != JSON_STRING || file.array.at[1].kind != JSON_OBJECT
        || file.array.at[1].object.count != 3)
        return refuse(error, TEXT("Malformed Rust answers"));
    struct json *record = &file.array.at[1];
    struct json inputs = json_member(record, TEXT("inputs"));
    struct json module = json_member(record, TEXT("module"));
    struct json calls = json_member(record, TEXT("calls"));
    if (inputs.kind != JSON_STRING || !artifact_digest(module) || calls.kind != JSON_ARRAY)
        return refuse(error, TEXT("Malformed Rust answers"));
    TRY(bind_inputs(root, package, plan, &expected, error));
    if (!slice_equal(expected, inputs.string))
        return refuse(error, TEXT("Rust inputs changed"));
    if (calls.array.count > call_limit)
        return refuse(error, TEXT("Too many Rust answers"));
    snapshot->module = module.string;
    snapshot->replies = allocate(sizeof(*snapshot->replies) * calls.array.count);
    for (uint32_t i = 0; i < calls.array.count; i++) {
        struct json pair = calls.array.at[i];
        if (pair.kind != JSON_ARRAY || pair.array.count != 2 || pair.array.at[0].kind != JSON_STRING
            || pair.array.at[1].kind != JSON_STRING)
            return refuse(error, TEXT("Malformed Rust answer"));
        struct slice request = pair.array.at[0].string;
        if (i && slice_order(&snapshot->indices.at[i - 1].key, &request) >= 0)
            return refuse(error, TEXT("Damaged or duplicate Rust answers"));
        slice_u32_map_put(&snapshot->indices, request, i);
        snapshot->replies[i].encoded = pair.array.at[1].string;
    }
    // serde_json writes struct members in declaration order.
    struct slice json = format("{{\"inputs\":{},\"module\":{},\"calls\":{}}}",
                               json_print(inputs), json_print(module), json_print(calls));
    if (!slice_equal(file.array.at[0].string, digest_text(sha256(json))))
        return refuse(error, TEXT("Damaged or duplicate Rust answers"));
    return true;
}

static const struct types_row *record_type(const struct plan *plan, uint32_t ty) {
    const struct types_row *type = plan_type(plan, ty);
    while (type->kind == TYPE_KIND_LIST || type->kind == TYPE_KIND_OPTION)
        type = plan_type(plan, type->elem.value);
    return type->kind == TYPE_KIND_RECORD ? type : nullptr;
}

static bool check_fields(const struct plan *plan, const struct types_row *type, struct plan_value_list *orders) {
    if (!orders->count || orders->at->kind != PLAN_VALUE_LIST)
        return false;
    struct plan_value_list fields = orders->at->list;
    if (fields.count != type->fields.len)
        return false;
    orders->count--;
    orders->at++;
    for (uint32_t i = 0; i < fields.count; i++) {
        const struct fields_row *field = plan_field(plan, type->fields.start + i);
        if (fields.at[i].kind != PLAN_VALUE_STR || !slice_equal(fields.at[i].str, plan_str(plan, field->name)))
            return false;
        const struct types_row *child = record_type(plan, field->ty);
        if (child && !check_fields(plan, child, orders))
            return false;
    }
    return true;
}

static bool query(struct snapshot *snapshot, const struct plan *plan, struct slice name, uint32_t ty,
                  struct plan_value args, struct plan_value *out, struct slice *error) {
    struct plan_value request = plan_value_record(LIST_OF(struct plan_value_list, plan_value_str(name), args));
    struct slice key = base64_text(text_of_bytes(plan_value_to_bytes(&request)), BASE64_STANDARD);
    const uint32_t *index = slice_u32_map_get(snapshot->indices, key);
    if (!index)
        return refuse(error, format("Missing Rust answer for {} with these arguments", name));
    struct fixed_reply *reply = &snapshot->replies[*index];
    if (!reply->value.some) {
        struct u8_list bytes;
        struct plan_error invalid = {};
        struct plan_value_option decoded;
        const struct u64_size_pair limits = {1000000, snapshot_limit};
        if (!base64_bytes(reply->encoded, BASE64_STANDARD, &bytes, error)
            || !plan_value_from_bytes_bounded(bytes, limits, &decoded, &invalid)
            || !decoded.some || !slice_equal(text_of_bytes(bytes), text_of_bytes(plan_value_to_bytes(&decoded.value))))
            return refuse(error, TEXT("Expected one bounded, canonical answer"));
        const struct types_row *type = record_type(plan, ty);
        struct plan_value value = decoded.value;
        if (type) {
            if (value.kind != PLAN_VALUE_RECORD || value.record.count != 2
                || value.record.at[0].kind != PLAN_VALUE_LIST)
                return refuse(error, format("Missing record field order for {}", name));
            struct plan_value_list orders = value.record.at[0].list;
            if (!check_fields(plan, type, &orders) || orders.count)
                return refuse(error, format("Match the Rust field order to the shape of {}", name));
            value = value.record.at[1];
        }
        if (!plan_value_conforms(&value, plan, ty))
            return refuse(error, format("The Rust answer for {} is outside its declared shape", name));
        reply->value = (struct plan_value_option){true, value};
        snapshot->used++;
    }
    *out = reply->value.value;
    return true;
}

struct fixed_row {
    bool selected;
    uint32_t index;
    struct plan_value answer;
};

struct fold {
    struct plan *plan;
    struct fixed_row *rows;
    struct u32_set rewritten;
    uint32_t current, idle;
    struct u32_option failure;
    bool invalid;
};

static bool evaluate(struct plan_builder *builder, struct snapshot *snapshot, struct fixed_row *rows,
                     struct slice *error) {
    const struct plan *plan = &builder->plan;
    struct slice_set used = {};
    for (uint32_t i = 0; i < plan->resources.count; i++) {
        struct resources_row *row = &plan->resources.at[i];
        struct slice name = plan_str(plan, row->source);
        // The native plan includes the first-frame sample at contract::LINT_VIEWPORT.
        // Browser documents receive their own viewport from the client.
        if (snapshot->bake_viewport && slice_is(name, "exactViewport") && !row->each.len
            && !slice_equal(plan_str(plan, plan_type(plan, row->ty)->name), PLAN_SPLIT_READ)) {
            struct core_data_viewport_sample sample =
                core_data_viewport_sample_from_points((struct f32_x2){{390, 844}});
            struct plan_value_option value = viewport_project(plan, row->ty, &sample);
            if (!value.some || row->args.len)
                return refuse(error, TEXT("Expected a viewport shape without arguments"));
            struct plan_value args = plan_value_list((struct plan_value_list){});
            row->reader = true;
            row->initial = plan_builder_data(builder, &value.value);
            row->initial_args = plan_builder_data(builder, &args);
        }
        if (sources_host_owned_source(name))
            continue;
        if (row->reader || row->keep || row->transient || row->placeholder.some || row->each.len || row->gate.len)
            return refuse(error, format("{} needs a runtime provider", name));
        slice_set_add(&used, name);
        struct plan_value_list values = {};
        for (uint32_t j = 0; j < row->args.len; j++) {
            struct plan_code expr = plan_arg(plan, row->args.start + j)->expr;
            struct plan_value_option value = computed_scalar_value(plan, expr);
            if (!value.some)
                return refuse(error, format("Use fixed arguments for {}", name));
            PUSH(&values, value.value);
        }
        struct plan_value args = plan_value_list(values);
        rows[i].selected = true;
        TRY(query(snapshot, plan, name, row->ty, args, &rows[i].answer, error));
        row->initial = plan_builder_data(builder, &rows[i].answer);
        row->initial_args = plan_builder_data(builder, &args);
    }
    EACH (source, plan->sources) {
        struct slice name = plan_str(plan, source->name);
        if (!sources_host_owned_source(name) && !slice_set_has(used, name))
            return refuse(error, TEXT("Every app source must have a fixed Rust query"));
    }
    if (snapshot->used != snapshot->indices.count)
        return refuse(error, TEXT("Unexpected Rust answers"));
    return true;
}

static void push_value(struct plan_builder *builder, struct asm_ *body, uint32_t ty, const struct plan_value *value) {
    const struct types_row *type = plan_type(&builder->plan, ty);
    switch (value->kind) {
    case PLAN_VALUE_NUMBER:
        asm__number(body, value->number);
        break;
    case PLAN_VALUE_BOOL:
        asm__bool(body, value->bool_);
        break;
    case PLAN_VALUE_STR:
        asm__str(body, plan_builder_str(builder, value->str));
        break;
    case PLAN_VALUE_UNIT:
        asm__simple(body, OPCODE_UNIT);
        break;
    case PLAN_VALUE_OPTION:
        if (value->option)
            push_value(builder, body, type->elem.value, value->option);
        asm__simple(body, value->option ? OPCODE_SOME : OPCODE_NONE);
        break;
    case PLAN_VALUE_LIST:
        EACH (item, value->list)
            push_value(builder, body, type->elem.value, item);
        asm__list(body, value->list.count);
        break;
    case PLAN_VALUE_RECORD:
        for (uint32_t i = 0; i < type->fields.len; i++) {
            uint32_t field = plan_field(&builder->plan, type->fields.start + i)->ty;
            push_value(builder, body, field, &value->record.at[i]);
        }
        asm__record(body, ty);
        break;
    }
}

static uint32_t flag(struct plan_builder *builder, struct slice name, bool value) {
    uint32_t ty = plan_builder_primitive(builder, TYPE_KIND_BOOL);
    struct plan_value v = {.kind = PLAN_VALUE_BOOL, .bool_ = value};
    struct plan_code body = plan_builder_constant(builder, &v);
    return plan_builder_derive(builder, name, ty, body);
}

// Only an alias chain ending in a single boolean field can remove an inactive arm.
static bool guard_value(const struct plan *plan, const struct fixed_row *rows, struct plan_code subject, bool *out) {
    for (uint32_t depth = 0; depth <= plan->derives.count; depth++) {
        struct u8_list code = plan_code_at(plan, subject);
        struct u32_option alias = bytecode_direct(code, OPCODE_LOAD_DERIVE);
        if (alias.some) {
            subject = plan_derive(plan, alias.value)->body;
            continue;
        }
        auto steps = bytecode_instructions_of(code);
        if (steps.count != 3 || !steps.at[0].ok || !steps.at[1].ok || !steps.at[2].ok
            || steps.at[0].value.op != OPCODE_LOAD_RESOURCE || steps.at[1].value.op != OPCODE_FIELD
            || steps.at[2].value.op != OPCODE_RETURN)
            return false;
        const struct fixed_row *row = &rows[steps.at[0].value.args.at[0]];
        size_t index = steps.at[1].value.args.at[0];
        if (!row->selected || row->answer.kind != PLAN_VALUE_RECORD || index >= row->answer.record.count)
            return false;
        const struct plan_value *field = &row->answer.record.at[index];
        if (field->kind != PLAN_VALUE_BOOL)
            return false;
        *out = field->bool_;
        return true;
    }
    return false;
}

static struct plan_code *mark_guards(struct plan_builder *builder, const struct fixed_row *rows) {
    const struct plan *plan = &builder->plan;
    struct plan_code *guards = allocate(sizeof(*guards) * plan->regions.count);
    struct plan_code codes[2] = {};
    for (uint32_t i = 0; i < plan->regions.count; i++) {
        const struct regions_row *row = &plan->regions.at[i];
        bool value;
        if (row->kind != REGION_KIND_WHEN || !guard_value(plan, rows, row->subject, &value))
            continue;
        if (!codes[value].len) {
            struct slice name = value ? TEXT("#app-data-guard-true") : TEXT("#app-data-guard-false");
            struct asm_ body = asm__new();
            asm__load_derive(&body, flag(builder, name, value));
            codes[value] = plan_builder_code(builder, body);
        }
        guards[i] = codes[value];
    }
    return guards;
}

static void rewrite_body(void *context, struct plan_code body) {
    struct fold *fold = context;
    struct u8_list code = plan_code_at(fold->plan, body);
    EACH (step, bytecode_instructions_of(code)) {
        if (!step->ok) {
            fold->invalid = true;
            return;
        }
        struct generated_operand_list operands = opcode_operands(step->value.op);
        if (operands.count != 1 || operands.at[0].kind != GENERATED_OPERAND_IDX
            || !slice_is(operands.at[0].idx, "resources"))
            continue;
        uint32_t pc = body.offset + step->value.pc;
        if (!u32_set_add(&fold->rewritten, pc))
            continue;
        const struct fixed_row *row = &fold->rows[step->value.args.at[0]];
        uint32_t id = row->index;
        uint8_t *bytes = plan_code_mut(fold->plan)->at + pc;
        if (row->selected) {
            switch (step->value.op) {
            case OPCODE_LOAD_RESOURCE:
                break;
            case OPCODE_CURRENT_RESOURCE:
                id = fold->current;
                break;
            case OPCODE_PENDING_RESOURCE:
            case OPCODE_FAILED_RESOURCE:
                id = fold->idle;
                break;
            case OPCODE_FAILURE_RESOURCE:
                if (!fold->failure.some)
                    fold->invalid = true;
                id = fold->failure.value;
                break;
            default:
                fold->invalid = true;
                return;
            }
            *bytes = OPCODE_LOAD_DERIVE;
        }
        for (unsigned i = 0; i < 4; i++)
            bytes[i + 1] = (uint8_t)(id >> (8 * i));
    }
}

static bool fold_answers(struct plan *plan, struct snapshot *snapshot, struct slice *error) {
    struct plan_builder builder = plan_builder_from_plan(plan_clone(plan));
    struct fold fold = {.plan = &builder.plan, .rows = allocate(sizeof(*fold.rows) * plan->resources.count)};
    TRY(evaluate(&builder, snapshot, fold.rows, error));
    struct plan_code *guards = mark_guards(&builder, fold.rows);
    uint32_t retained = 0;
    for (uint32_t i = 0; i < plan->resources.count; i++) {
        const struct resources_row *row = &plan->resources.at[i];
        struct fixed_row *fixed = &fold.rows[i];
        if (fixed->selected) {
            struct asm_ body = asm__new();
            push_value(&builder, &body, row->ty, &fixed->answer);
            struct plan_code code = plan_builder_code(&builder, body);
            fixed->index = plan_builder_derive(&builder, plan_str(plan, row->name), row->ty, code);
        } else {
            fixed->index = retained++;
        }
    }
    fold.current = flag(&builder, TEXT("#app-data-current"), true);
    fold.idle = flag(&builder, TEXT("#app-data-idle"), false);
    for (uint32_t i = 0; i < plan->types.count; i++) {
        if (slice_is(plan_str(plan, plan->types.at[i].name), "Failure")) {
            uint32_t ty = plan_builder_option(&builder, i);
            struct plan_value none = PLAN_VALUE_NONE;
            struct plan_code body = plan_builder_constant(&builder, &none);
            uint32_t failure = plan_builder_derive(&builder, TEXT("#app-data-failure"), ty, body);
            fold.failure = (struct u32_option){true, failure};
            break;
        }
    }
    plan_each_code(&builder.plan, rewrite_body, &fold);
    if (fold.invalid)
        return refuse(error, TEXT("A fixed Rust call can refresh at runtime"));
    for (uint32_t i = 0; i < plan->regions.count; i++)
        if (guards[i].len)
            builder.plan.regions.at[i].subject = guards[i];
    for (uint32_t i = 0; i < plan->resources.count; i++) {
        if (fold.rows[i].selected)
            continue;
        struct resources_row row = builder.plan.resources.at[i];
        if (row.placeholder.some) {
            struct fixed_row replacement = fold.rows[row.placeholder.value];
            if (replacement.selected)
                return refuse(error, TEXT("A fixed Rust call cannot supply a live placeholder"));
            row.placeholder.value = replacement.index;
        }
        builder.plan.resources.at[fold.rows[i].index] = row;
    }
    builder.plan.resources.count = retained;
    EACH (guard, builder.plan.route_guards) {
        struct builder ids = {};
        EACH (id, plan_route_guard_resources(&builder.plan, guard)) {
            if (!fold.rows[*id].selected) {
                if (ids.length)
                    put_byte(&ids, ',');
                put_format(&ids, "{}", fold.rows[*id].index);
            }
        }
        guard->resources = plan_builder_str(&builder, built(&ids));
    }
    retained = 0;
    EACH (source, builder.plan.sources)
        if (sources_host_owned_source(plan_str(plan, source->name)))
            builder.plan.sources.at[retained++] = *source;
    builder.plan.sources.count = retained;
    struct plan_error invalid = {};
    if (!plan_builder_finish(builder, plan, &invalid))
        return refuse(error, plan_error_text(&invalid));
    return true;
}

static bool apply_snapshot(struct plan *plan, const struct manifest *manifest, struct slice directory,
                           bool native, struct slice *digest, struct slice *error) {
    if (!manifest || !path_is_directory(path_join(directory, TEXT("rust"))))
        return true;
    struct json rust = json_member(&manifest->json, TEXT("rust"));
    struct json *module = json_get(&rust, TEXT("module"));
    if (!module)
        return true;
    struct json host = json_member(&manifest->json, TEXT("host"));
    struct json linux_host = json_member(&host, TEXT("linux"));
    if (path_exists(path_join(directory, TEXT("app.ts"))) || path_exists(path_join(directory, TEXT("store.rs")))
        || json_get(&linux_host, TEXT("store")) || json_get(&linux_host, TEXT("local")))
        return refuse(error, TEXT("A Rust snapshot cannot supply calls alongside a script or native store"));
    if (path_exists(path_join(directory, TEXT("app.ibc"))) || path_exists(path_join(directory, TEXT("logic"))))
        return refuse(error, TEXT("A Rust snapshot cannot supply calls alongside app.ibc or live logic"));
    struct json package = json_member(module, TEXT("package"));
    if (package.kind != JSON_STRING || !package.string.length)
        return refuse(error, TEXT("Declare rust.module.package in app.json"));
    if (plan->fetches.count || plan->modules.count || plan->mutations.count || plan->tools.count
        || plan->resource_pages.count)
        return refuse(error, TEXT("Every app source must have a fixed Rust query"));
    struct slice root;
    if (!path_canonical(directory, &root, nullptr))
        return refuse(error, TEXT("Cannot resolve the Rust app directory"));
    struct snapshot snapshot = {.bake_viewport = native};
    TRY(read_snapshot(root, package.string, plan, &snapshot, error));
    TRY(fold_answers(plan, &snapshot, error));
    if (digest)
        *digest = snapshot.module;
    return true;
}

// exact-web-bake reads the plan from stdin. Its first output line identifies the
// compiled Wasm artifact, followed by the specialized plan in its binary format.
static bool web_bake(struct plan *plan, struct slice directory, struct slice package,
                     struct slice tool, struct slice *digest, struct rust_answer_refusal *error) {
    struct process command = {
        .words = TEXTS(tool, TEXT("plan"), directory, package),
        .input = {true, text_of_bytes(plan_encode(plan))},
        .output = PROCESS_CAPTURED,
        .errors = PROCESS_CAPTURED,
    };
    struct process_result result;
    struct file_error io;
    if (!process_run(&command, &result, &io)) {
        error->id = TEXT("web.rust-bake-tool");
        return refuse(&error->detail, format("Cannot start exact-web-bake: {}", io.text));
    }
    error->id = TEXT("web.rust-bake-protocol");
    struct slice line, bytes;
    struct json response;
    if (!slice_split_once(result.output, TEXT("\n"), &line, &bytes))
        return refuse(&error->detail, TEXT("Evaluator exchange failed: missing response line"));
    if (!json_parse(line, &response, &error->detail))
        return refuse(&error->detail, format("Evaluator exchange failed: {}", error->detail));
    if (result.code != 0) {
        struct json id = json_member(&response, TEXT("id"));
        struct json detail = json_member(&response, TEXT("detail"));
        struct json source = json_member(&response, TEXT("source"));
        if (id.kind != JSON_STRING || detail.kind != JSON_STRING
            || (source.kind != JSON_STRING && source.kind != JSON_NULL))
            return refuse(&error->detail, TEXT("Evaluator exchange failed: expected an evaluator diagnostic"));
        error->id = id.string;
        if (source.kind == JSON_STRING)
            error->source = source.string;
        return refuse(&error->detail, detail.string);
    }
    if (!artifact_digest(response))
        return refuse(&error->detail, TEXT("Evaluator exchange failed: invalid artifact digest"));
    struct plan_error invalid = {};
    struct plan decoded;
    if (!plan_decode(bytes_of_text(bytes), &decoded, &invalid))
        return refuse(&error->detail, format("Evaluator exchange failed: {}", plan_error_text(&invalid)));
    *plan = decoded;
    if (digest)
        *digest = response.string;
    return true;
}

bool fixed_rust_answers(struct plan *plan, const struct manifest *manifest, struct slice directory,
                        struct slice package, struct slice *digest, struct rust_answer_refusal *error) {
    struct slice_option configured = environment(TEXT("EXACT_WEB_BAKE"));
    struct slice tool = configured.value;
    if (!configured.some) {
        struct slice executable;
        if (!program_path(&executable, nullptr)) {
            error->id = TEXT("web.rust-bake-tool");
            return refuse(&error->detail, TEXT("Set EXACT_WEB_BAKE to the exact-web-bake executable"));
        }
        struct slice file = EXACT_WINDOWS ? TEXT("exact-web-bake.exe") : TEXT("exact-web-bake");
        tool = path_join(path_parent(executable).value, file);
        if (!path_is_file(tool) && path_exists(path_join(directory, TEXT("rust/answers.json")))) {
            error->id = TEXT("rust.snapshot");
            return apply_snapshot(plan, manifest, directory, false, digest, &error->detail);
        }
    }
    return web_bake(plan, directory, package, tool, digest, error);
}

bool select_fixed_answers(struct slice target, struct plan *plan, const struct source_map *map, struct slice *error) {
    if (!slice_is(target, "ios"))
        return true;
    struct slice_option account = plan_account_call(plan);
    if (account.some)
        return refuse(error, format("On iOS, `{}()` requires an origin collection with `partition account "
                                    "keep-sealed`. Display its rows in a virtualized list and build the standalone "
                                    "app, or remove the account calls.", account.value));
    if (!map->sources || !map->sources->manifest.some)
        return true;
    const struct manifest *manifest = &map->sources->manifest.value;
    if (!json_get(&manifest->json, TEXT("rust")))
        return true;
    struct slice root = {};
    struct compile_error_list errors = {};
    if (!map->sources->paths.count || !driver_app_root(map->sources->paths.at[0], &root, &errors))
        return refuse(error, TEXT("Cannot resolve the app directory"));
    if (!apply_snapshot(plan, manifest, root, true, nullptr, error)) {
        *error = format("Rust snapshot failed. {}. Prepare rust/answers.json with exact-web-bake snapshot APP.",
                        *error);
        return false;
    }
    return true;
}
