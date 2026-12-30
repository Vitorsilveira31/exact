// web/src/grouped.rs. The publication digest sees the compiler's grouped
// metrics in the neutral column. Authored strings and code stay unchanged.
#include "projection.h"

static struct slice css_length(struct slice text) {
    struct relative_unit_option unit = relative_named_length(text);
    if (!unit.some || unit.value.kind != RELATIVE_UNIT_RAMP)
        return text;
    struct env_env env = env_env_default();
    return format("{}rem", relative_unit_basis(&unit.value, MEDIUM, MEDIUM, 1, &env) / MEDIUM);
}

static bool target(enum opcode op) {
    return op == OPCODE_JUMP || op == OPCODE_JUMP_IF_FALSE || op == OPCODE_JUMP_IF_NONE || op == OPCODE_MAP
           || op == OPCODE_FILTER;
}

struct metric_change {
    bool some;
    struct metric_value value;
};

static bool specialize(struct plan *plan, struct plan_code *expr, struct u32_u32_map *strings) {
    struct u8_list code = plan_code_at(plan, *expr);
    struct bytecode_instruction_list ops = {};
    EACH (step, bytecode_instructions(code)) {
        if (!step->ok)
            return false;
        if (target(step->value.op) && step->value.args.at[0] > code.count)
            return false;
        PUSH(&ops, step->value);
    }
    // A branch that feeds a return can carry the metric on either side.
    // A condition, consumed by its own jump, cannot be that value.
    bool *needed = allocate(code.count + 1);
    struct metric_change *changes = allocate(ops.count * sizeof *changes);
    uint32_t next = code.count;
    bool resolved = false;
    for (uint32_t i = ops.count; i--;) {
        struct bytecode_instruction op = ops.at[i];
        bool result = op.op == OPCODE_RETURN || needed[op.op == OPCODE_JUMP ? op.args.at[0] : next];
        next = op.pc;
        if (!result)
            continue;
        if (op.op == OPCODE_RETURN || op.op == OPCODE_DROP_LOCAL || op.op == OPCODE_JUMP) {
            needed[op.pc] = true;
            continue;
        }
        if (op.op != OPCODE_STR)
            continue;
        struct slice name = plan_str(plan, (struct str_id){op.args.at[0]});
        struct sheet_metric_option metric = metrics_sheet(name);
        if (!metric.some || !slice_starts(metric.value.row->name, TEXT("grouped-")))
            continue;
        struct metric_value value = sheet_metric_value(&metric.value, METRICS_COLUMN_NEUTRAL);
        if (value.kind == METRIC_VALUE_TEXT && slice_is(value.text, "unset") && ops.count == 2) {
            *expr = (struct plan_code){};
            return true;
        }
        changes[i] = (struct metric_change){true, value};
        resolved = true;
    }
    if (!resolved)
        return true;
    // A number takes four more bytes than the string id it replaces.
    uint32_t *moved = allocate((code.count + 1) * sizeof *moved);
    uint32_t shift = 0;
    for (uint32_t i = 0; i < ops.count; ++i) {
        moved[ops.at[i].pc] = ops.at[i].pc + shift;
        if (changes[i].some && changes[i].value.kind == METRIC_VALUE_NUMBER)
            shift += 4;
    }
    moved[code.count] = code.count + shift;
    struct asm_ out = asm__new();
    for (uint32_t i = 0; i < ops.count; ++i) {
        struct bytecode_instruction op = ops.at[i];
        if (changes[i].some) {
            struct metric_value value = changes[i].value;
            if (value.kind == METRIC_VALUE_NUMBER)
                asm__number(&out, value.number);
            else if (value.kind == METRIC_VALUE_TEXT) {
                bool fresh;
                uint32_t *id = u32_u32_map_entry(strings, op.args.at[0], &fresh);
                if (fresh) {
                    *id = plan->strings.count;
                    PUSH(&plan->strings, css_length(value.text));
                }
                asm__str(&out, (struct str_id){*id});
            } else
                return false;
        } else if (target(op.op)) {
            asm__emit(&out, op.op, (struct u8_list){});
            bytes_writer_u32(&out.w, moved[op.args.at[0]]);
        } else {
            uint32_t end = i + 1 < ops.count ? ops.at[i + 1].pc : code.count;
            asm__emit(&out, op.op, SUBLIST(code, op.pc + 1, end));
        }
    }
    struct u8_list *pool = plan_code_mut(plan);
    *expr = (struct plan_code){pool->count, out.w.buf.count};
    EXTEND(pool, out.w.buf);
    return true;
}

static void remap(struct bindings_range *range, const uint32_t *kept) {
    uint32_t start = kept[range->start];
    range->len = kept[range->start + range->len] - start;
    range->start = start;
}

bool web_grouped_record(const struct plan *input, struct plan *out, struct slice *error) {
    bool selected = false;
    EACH (binding, input->bindings)
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_LIST_STYLE)) {
            selected = true;
            break;
        }
    if (!selected) {
        *out = *input;
        return true;
    }
    *out = *input;
    out->strings = slice_list_clone(input->strings);
    out->code = u8_list_clone(input->code);
    out->bindings = bindings_row_list_clone(input->bindings);
    struct u32_u32_map strings = {};
    struct u64_u32_map bodies = {};
    uint32_t *kept = allocate((input->bindings.count + 1) * sizeof *kept);
    uint32_t count = 0;
    for (uint32_t i = 0; i < input->bindings.count; ++i) {
        struct bindings_row binding = input->bindings.at[i];
        if (binding.kind == BINDING_KIND_STYLE && !binding.written) {
            uint64_t key = (uint64_t)binding.expr.offset << 32 | binding.expr.len;
            bool fresh;
            uint32_t *slot = u64_u32_map_entry(&bodies, key, &fresh);
            if (fresh) {
                if (!specialize(out, &binding.expr, &strings)) {
                    *error = TEXT("Invalid grouped list style expression");
                    return false;
                }
                *slot = binding.expr.len ? count : UINT32_MAX;
            } else if (*slot == UINT32_MAX)
                binding.expr = (struct plan_code){};
            else
                binding.expr = out->bindings.at[*slot].expr;
        }
        if (binding.expr.len || !input->bindings.at[i].expr.len)
            out->bindings.at[count++] = binding;
        kept[i + 1] = count;
    }
    if (count < input->bindings.count) {
        out->bindings.count = count;
        out->nodes = nodes_row_list_clone(input->nodes);
        out->looks = looks_row_list_clone(input->looks);
        EACH (node, out->nodes)
            remap(&node->bindings, kept);
        EACH (look, out->looks)
            remap(&look->bindings, kept);
    }
    return true;
}
