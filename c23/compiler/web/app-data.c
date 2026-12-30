// web/src/app_data.rs (LLP 1177.023 §5.4 and §6)
#include "app-data.h"
#include "publish.h"
#include "../base/file.h"

// Match the complete pure export. Its only free literal is a canonical UTF-16 code unit.
static bool count_source(struct slice directory, struct slice name, uint16_t *unit, struct slice *bytes) {
    struct slice path, source;
    struct file_information status;
    if (!path_canonical(path_join(directory, TEXT("app.ts")), &path, nullptr)
        || !path_starts_with(path, directory) || !file_status(path, &status, nullptr)
        || status.kind != FILE_REGULAR || status.size > 1024 || !file_read_text(path, &source, nullptr)
        || source.length > 1024)
        return false;
    *bytes = source;
    struct slice prefix =
        format("export function {}(text: string): number {{\n  let total = 0;\n"
               "  for (let index = 0; index < text.length; index++) {{\n"
               "    if (text.charCodeAt(index) === ", name);
    struct slice suffix = TEXT(") total++;\n  }\n  return total;\n}");
    struct slice rest, literal;
    return slice_strip_prefix(slice_trim(source), prefix, &rest) && slice_strip_suffix(rest, suffix, &literal)
           && slice_u16(literal, unit) && slice_equal(literal, format("{}", (uint32_t)*unit));
}

static uint32_t count_units(struct slice text, uint16_t unit) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t c = next_code_point(text, &i);
        if (c < 0x10000) {
            count += c == unit;
        } else {
            c -= 0x10000;
            count += (0xd800u + (c >> 10)) == unit;
            count += (0xdc00u + (c & 1023)) == unit;
        }
    }
    return count;
}

struct baked_answers {
    struct plan *plan;
    struct u32_list ids;
    struct u32_option failure;
    uint32_t settled, idle;
    bool invalid;
};

// A load of a resource and a load of a derive both encode a four-byte index.
// Walk only reachable bodies. Earlier lowering may leave dead code in the pool.
static void fold_body(void *raw, struct plan_code body) {
    struct baked_answers *answers = raw;
    struct u8_list code = plan_code_at(answers->plan, body);
    EACH (step, bytecode_instructions_of(code)) {
        if (!step->ok) {
            answers->invalid = true;
            return;
        }
        uint32_t derive;
        switch (step->value.op) {
        case OPCODE_LOAD_RESOURCE:
            if (step->value.args.at[0] >= answers->ids.count) {
                answers->invalid = true;
                return;
            }
            derive = answers->ids.at[step->value.args.at[0]];
            break;
        case OPCODE_CURRENT_RESOURCE:
            derive = answers->settled;
            break;
        case OPCODE_PENDING_RESOURCE:
        case OPCODE_FAILED_RESOURCE:
            derive = answers->idle;
            break;
        case OPCODE_FAILURE_RESOURCE:
            if (!answers->failure.some) {
                answers->invalid = true;
                return;
            }
            derive = answers->failure.value;
            break;
        case OPCODE_REFRESH:
            answers->invalid = true;
            return;
        default:
            continue;
        }
        size_t at = step->value.pc;
        if (at + 5 > code.count) {
            answers->invalid = true;
            return;
        }
        code.at[at] = OPCODE_LOAD_DERIVE;
        for (uint32_t i = 0; i < 4; i++)
            code.at[at + i + 1] = (uint8_t)(derive >> (8 * i));
    }
}

static uint32_t constant(struct plan_builder *builder, struct slice name, uint32_t ty,
                         struct plan_value value) {
    struct plan_code body = plan_builder_constant(builder, &value);
    return plan_builder_derive(builder, name, ty, body);
}

static bool owned(const struct manifest *manifest) {
    const struct json *modules = json_get(&manifest->json, TEXT("modules"));
    if (modules && modules->kind == JSON_ARRAY)
        EACH (tag, modules->array)
            if (tag->kind == JSON_STRING && slice_is(tag->string, "app-sources"))
                return true;
    return false;
}

bool web_specialize_data(struct plan *plan, const struct source_map *map, const struct manifest *manifest,
                         struct slice directory, struct web_build *build, struct slice *error) {
    if (!manifest)
        return true;
    struct json rust = json_member(&manifest->json, TEXT("rust"));
    struct json module = json_member(&rust, TEXT("module"));
    struct json package = json_member(&module, TEXT("package"));
    if (package.kind == JSON_STRING)
        return web_rust_data(plan, map, manifest, directory, package.string, build, error);
    struct web_recording *recording = build->recording;
    if ((recording && recording->test_hooks) || plan->mutations.count || !plan->resources.count || owned(manifest))
        return true;
    struct slice name = {};
    EACH (source, plan->sources) {
        struct slice candidate = plan_str(plan, source->name);
        if (!web_app_data_source(plan, candidate))
            continue;
        if (name.length)
            return true;
        name = candidate;
    }
    uint16_t unit;
    struct slice bytes;
    if (!name.length || !count_source(directory, name, &unit, &bytes))
        return true;

    struct plan_builder builder = plan_builder_from_plan(plan_clone(plan));
    struct baked_answers answers = {.plan = &builder.plan};
    EACH (row, plan->resources) {
        if (!slice_equal(plan_str(plan, row->source), name) || row->reader || row->keep || row->transient
            || row->placeholder.some || row->each.len || row->gate.len || plan->resource_pages.count
            || row->args.len != 1 || plan_type(plan, row->ty)->kind != TYPE_KIND_NUMBER) {
            *error = format("Use {} with one fixed string argument and a numeric result", name);
            return false;
        }
        struct plan_code arg = plan_arg(plan, row->args.start)->expr;
        struct u32_option id = bytecode_direct(plan_code(plan, arg), OPCODE_STR);
        if (!id.some || id.value >= plan->strings.count || plan->strings.at[id.value].length > 16 * 1024 * 1024) {
            *error = format("Use one string literal of at most 16 MiB for {}", name);
            return false;
        }
        struct plan_value answer = {.kind = PLAN_VALUE_NUMBER,
                                    .number = count_units(plan->strings.at[id.value], unit)};
        PUSH(&answers.ids, constant(&builder, plan_str(plan, row->name), row->ty, answer));
    }
    uint32_t flag = plan_builder_primitive(&builder, TYPE_KIND_BOOL);
    answers.settled = constant(&builder, TEXT("#app-data-current"), flag,
                               (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = true});
    answers.idle = constant(&builder, TEXT("#app-data-idle"), flag,
                            (struct plan_value){.kind = PLAN_VALUE_BOOL});
    for (uint32_t i = 0; i < plan->types.count; i++) {
        if (!slice_is(plan_str(plan, plan->types.at[i].name), "Failure"))
            continue;
        uint32_t ty = plan_builder_option(&builder, i);
        answers.failure = (struct u32_option){true, constant(&builder, TEXT("#app-data-failure"), ty,
                                                           PLAN_VALUE_NONE)};
        break;
    }
    plan_each_code(&builder.plan, fold_body, &answers);
    if (answers.invalid) {
        *error = format("Remove refresh and use fixed reads of {}", name);
        return false;
    }
    builder.plan.resources = (struct resources_row_list){};
    struct plan_error invalid = {};
    if (!plan_builder_finish(builder, plan, &invalid)) {
        *error = format("Cannot publish {} as a fixed answer. Check resource references", name);
        return false;
    }
    if (recording)
        slice_slice_map_put(&recording->inputs, TEXT("app.ts"), bytes);
    return true;
}
