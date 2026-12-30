// android/tool/src/tool.rs and main.rs
#include "android.h"
#include "../origin-state/origin-state.h"
#include "../plan/bytecode/trace.h"
#include "../types/types.h"

bool android_single_line_inputs(const struct plan *plan) {
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_TEXT_INPUT)
            continue;
        bool multiline = false;
        EACH (binding, sites_node_bindings(plan, node)) {
            if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_SEMANTIC_TAG))
                continue;
            struct slice_option tag = bindings_row_direct_text(*binding, plan);
            if (tag.some && slice_is(tag.value, "textarea")) {
                multiline = true;
                break;
            }
        }
        if (!multiline)
            return true;
    }
    return false;
}

bool android_field_length(const struct plan *plan) {
    return native_tables_node_has(plan, GENERATED_NODE_TYPE_TEXT_INPUT, GENERATED_PROP_ID_MAXLENGTH);
}

static bool any_action(void *, uint32_t) {
    return true;
}

bool android_tap_positions(const struct plan *plan) {
    struct handlers_row_ref_list taps = {};
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_DBLCLICK)
            PUSH(&taps, handler);
    return (taps.count && plan_takes_record(plan, taps, 0, any_action, nullptr))
           || select_press_detail(plan) || select_context_menus(plan);
}

struct offset_scan {
    const struct plan *plan;
    bool found;
};

// A read of the whole clock record exposes utcOffset too.
static void reads_offset(void *context, struct plan_code code) {
    struct offset_scan *scan = context;
    if (scan->found)
        return;
    const struct plan *plan = scan->plan;
    struct size_option field = {};
    EACH (step, bytecode_instructions_of(plan_code_at(plan, code))) {
        if (!step->ok)
            continue;
        struct bytecode_instruction op = step->value;
        if (field.some && (op.op != OPCODE_FIELD || op.args.at[0] == field.value)) {
            scan->found = true;
            return;
        }
        field.some = false;
        if (op.op == OPCODE_LOAD_RESOURCE) {
            const struct resources_row *row = plan_resource(plan, (uint32_t)op.args.at[0]);
            if (slice_equal(plan_str(plan, row->source), TIME_SOURCE))
                field = plan_field_index(plan, row->ty, TEXT("utcOffset"));
        }
    }
    scan->found = field.some;
}

bool android_offset_wake(const struct plan *plan) {
    EACH (node, plan->nodes) {
        bool datetime = false, relative = false;
        EACH (binding, sites_node_bindings(plan, node)) {
            datetime |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_DATETIME);
            if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_TIME_FORMAT)) {
                struct slice_option text = bindings_row_direct_text(*binding, plan);
                relative |= text.some && slice_in(text.value, "relative", "timer", "countdown");
            }
        }
        if (datetime && !relative)
            return true;
    }
    struct offset_scan scan = {.plan = plan};
    plan_each_code(plan, reads_offset, &scan);
    return scan.found;
}

bool android_shared_streams(const struct plan *plan) {
    EACH (module, plan->modules)
        if (queries_shares_stream(plan, module))
            return true;
    return false;
}

// engine/core-link/src/lengths.rs, loaded_input for a binding or a derive.
struct input_scope {
    const struct plan *plan;
    struct u32_option arm;
    size_t depth;
};

static struct stack_input_option declared(uint32_t ty) {
    return (struct stack_input_option){true, {STACK_INPUT_DECLARED, .declared = ty}};
}

static struct stack_input_option known(enum type_kind kind) {
    return (struct stack_input_option){
        true, {STACK_INPUT_KNOWN, .known = {kind, {.kind = DETAIL_PLAIN}}}};
}

static struct stack_input_option load(void *context, enum opcode op, uint32_t id) {
    const struct plan *plan = context;
    if (op == OPCODE_LOAD_SLOT && id < plan->slots.count)
        return declared(plan->slots.at[id].ty);
    if (op == OPCODE_LOAD_DERIVE && id < plan->derives.count)
        return declared(plan->derives.at[id].ty);
    if (op == OPCODE_LOAD_RESOURCE && id < plan->resources.count)
        return declared(plan->resources.at[id].ty);
    return (struct stack_input_option){};
}

static struct stack_input_option loaded_input(void *context, struct bytecode_instruction step) {
    const struct input_scope *scope = context;
    const struct plan *plan = scope->plan;
    if (step.op == OPCODE_LOAD_INDEX)
        return known(TYPE_KIND_NUMBER);
    if (step.op != OPCODE_LOAD_RESOURCE && core_eval_reads_resource(step.op))
        return known(TYPE_KIND_BOOL);
    if (step.op != OPCODE_LOAD_ITEM && step.op != OPCODE_LOAD_BOUND)
        return load((void *)plan, step.op, (uint32_t)step.args.at[0]);
    const struct regions_row *source =
        display_scope_guard_payload(false, plan, nullptr, scope->arm, step.args.at[0], step.op);
    if (!source)
        return (struct stack_input_option){};
    struct stack_input_option input = stack_input_direct_payload(plan, source, step.op, load, (void *)plan);
    if (input.some || !scope->depth)
        return input;
    struct input_scope parent = {plan, source->arm, scope->depth - 1};
    struct stack_types types = {};
    struct type_kind_detail_pair_option result = stack_types_trace(
        &types, plan, plan_code_at(plan, source->subject), (struct stack_trace){&parent, loaded_input, nullptr});
    if (!result.some)
        return (struct stack_input_option){};
    struct type_kind_detail_pair_option item = stack_types_element(&types, plan, result.value.second);
    if (!item.some)
        return (struct stack_input_option){};
    enum type_kind kind = item.value.first;
    if (kind == TYPE_KIND_RECORD && item.value.second.kind == DETAIL_TYPED)
        return declared(item.value.second.typed);
    if (kind == TYPE_KIND_STRING || kind == TYPE_KIND_NUMBER || kind == TYPE_KIND_BOOL)
        return known(kind);
    return (struct stack_input_option){};
}

// contract/cli/src/image_sources.rs. Only the first operand of a concatenation can
// rule out a raster data URL. Its literal may be just part of the header.
enum image_part { IMAGE_FACES, IMAGE_SOURCE, IMAGE_START };

static bool starts_as_header(struct slice text, enum image_part part) {
    text = slice_trim_start_of(text, TEXT(" "));
    EACH (header, RASTER_DATA_IMAGE_PREFIXES) {
        uint32_t n = text.length < header->length ? text.length : header->length;
        if ((n == header->length || part == IMAGE_START)
            && slice_equal_ignore_case(slice_to(text, n), slice_to(*header, n)))
            return true;
    }
    return false;
}

static void check_literal(void *context, struct slice text) {
    *(bool *)context |= starts_as_header(text, IMAGE_SOURCE);
}

static struct u32_option face_icon(const struct plan *plan, uint32_t ty) {
    const struct types_row *type = plan_type(plan, ty);
    struct u32_option icon = {};
    if (type->fields.len != ATOM_FACE_FIELDS.count)
        return icon;
    for (uint32_t i = 0; i < type->fields.len; i++) {
        struct slice name = plan_str(plan, plan_field(plan, type->fields.start + i)->name);
        if (!slice_equal(name, ATOM_FACE_FIELDS.at[i]))
            return (struct u32_option){};
        if (slice_is(name, "icon"))
            icon = (struct u32_option){true, i};
    }
    return icon;
}

static bool holds_faces(const struct plan *plan, uint32_t ty) {
    for (uint32_t n = 0; n < plan->types.count; n++) {
        if (face_icon(plan, ty).some)
            return true;
        struct u32_option elem = plan_type(plan, ty)->elem;
        if (!elem.some)
            return false;
        ty = elem.value;
    }
    return true;
}

struct image_start {
    enum { IMAGE_WITH_LEFT, IMAGE_DERIVE, IMAGE_NEVER } kind;
    union {
        struct detail left;
        uint32_t derive;
    };
};
MAP(image_starts, uint32_t, struct image_start, u32_order);

struct image_text {
    struct detail detail;
    enum image_part part;
};
struct image_trace {
    struct input_scope scope;
    bool faces, open;
    struct image_starts starts;
    struct u32_list lists;
    ARRAY(struct image_text) texts;
};

static struct stack_input_option read_source(void *context, struct bytecode_instruction step) {
    struct image_trace *trace = context;
    struct stack_input_option input = loaded_input(&trace->scope, step);
    if (trace->faces && input.some && input.value.kind == STACK_INPUT_DECLARED
        && holds_faces(trace->scope.plan, input.value.declared)) {
        if (step.op == OPCODE_LOAD_DERIVE)
            PUSH(&trace->lists, (uint32_t)step.args.at[0]);
        else
            trace->open = true;
    }
    return input;
}

static void inspect_source(void *context, struct bytecode_instruction step, struct type_kind_detail_pair_list stack) {
    struct image_trace *trace = context;
    const struct plan *plan = trace->scope.plan;
    uint32_t id = (uint32_t)step.args.at[0];
    const struct type_kind_detail_pair *top = LAST(stack);
    struct image_start start;
    if (step.op == OPCODE_CONCAT && stack.count >= 2) {
        start = (struct image_start){IMAGE_WITH_LEFT, .left = stack.at[stack.count - 2].second};
    } else if (step.op == OPCODE_CALL && top && (top->first == TYPE_KIND_NUMBER || top->first == TYPE_KIND_BOOL)
               && (uint8_t)id == STDLIB_TO_STRING) {
        start = (struct image_start){.kind = IMAGE_NEVER};
    } else if (step.op == OPCODE_LOAD_DERIVE) {
        start = (struct image_start){IMAGE_DERIVE, .derive = id};
    } else if (step.op == OPCODE_RECORD && trace->faces) {
        struct u32_option icon = face_icon(plan, id);
        if (icon.some) {
            uint32_t tail = ATOM_FACE_FIELDS.count - icon.value;
            if (stack.count >= tail)
                PUSH(&trace->texts, {stack.at[stack.count - tail].second, IMAGE_SOURCE});
        }
        return;
    } else if (step.op == OPCODE_FIELD && trace->faces && top && top->second.kind == DETAIL_TYPED) {
        const struct types_row *type = plan_type(plan, top->second.typed);
        if (id < type->fields.len)
            trace->open |= holds_faces(plan, plan_field(plan, type->fields.start + id)->ty);
        return;
    } else {
        return;
    }
    image_starts_put(&trace->starts, (uint32_t)step.pc, start);
}

struct image_body {
    struct plan_code code;
    struct u32_option arm;
    enum image_part part;
};
struct image_sources {
    const struct plan *plan;
    ARRAY(struct image_body) pending;
    struct u32_u32_u32_u32_tuple_set seen;
};

static bool follow_derive(struct image_sources *sources, uint32_t id, enum image_part part) {
    const struct plan *plan = sources->plan;
    struct u32_u32_pair_option prop = plan_component_prop(plan, id);
    if (!prop.some) {
        if (id >= plan->derives.count)
            return false;
        const struct derives_row *row = &plan->derives.at[id];
        PUSH(&sources->pending, {row->body, row->owner, part});
        return true;
    }
    EACH (use, plan->component_uses) {
        if (use->def != prop.value.first)
            continue;
        if (prop.value.second >= use->args.len)
            return false;
        const struct args_row *arg = plan_arg(plan, use->args.start + prop.value.second);
        PUSH(&sources->pending, {arg->expr, use->arm, part});
    }
    return true;
}

static bool can_be_data(const struct plan *plan, struct image_body root) {
    struct image_sources sources = {.plan = plan};
    PUSH(&sources.pending, root);
    while (sources.pending.count) {
        struct image_body body = *POP(&sources.pending);
        struct u32_u32_u32_u32_tuple key = {
            body.code.offset, body.code.len, body.arm.some ? body.arm.value : UINT32_MAX, body.part};
        if (!u32_u32_u32_u32_tuple_set_add(&sources.seen, key))
            continue;
        struct image_trace trace = {.scope = {plan, body.arm, MAX_SITE_DEPTH}, .faces = body.part == IMAGE_FACES};
        struct stack_types types = {};
        struct type_kind_detail_pair_option result = stack_types_trace(
            &types, plan, plan_code_at(plan, body.code), (struct stack_trace){&trace, read_source, inspect_source});
        if (!result.some || trace.open)
            return true;
        if (!trace.faces)
            PUSH(&trace.texts, {result.value.second, body.part});
        EACH (id, trace.lists)
            if (!follow_derive(&sources, *id, IMAGE_FACES))
                return true;
        while (trace.texts.count) {
            struct image_text text = *POP(&trace.texts);
            if (text.detail.kind == DETAIL_CHOICE) {
                struct detail_detail_pair choice = types.choices.at[text.detail.choice];
                PUSH(&trace.texts, {choice.first, text.part});
                PUSH(&trace.texts, {choice.second, text.part});
            } else if (text.detail.kind == DETAIL_LITERAL) {
                if (starts_as_header(plan_str(plan, text.detail.literal), text.part))
                    return true;
            } else if (text.detail.kind == DETAIL_SOURCE) {
                const struct image_start *start = image_starts_get(trace.starts, (uint32_t)text.detail.source);
                if (!start)
                    return true;
                if (start->kind == IMAGE_WITH_LEFT)
                    PUSH(&trace.texts, {start->left, IMAGE_START});
                if (start->kind == IMAGE_DERIVE && !follow_derive(&sources, start->derive, text.part))
                    return true;
            } else {
                return true;
            }
        }
    }
    return false;
}

bool android_image_data(const struct plan *plan) {
    for (uint32_t i = 0; i < plan->bindings.count; i++) {
        struct bindings_row binding = plan_binding(plan, i);
        bool faces = bindings_row_is_prop(binding, GENERATED_PROP_ID_ATOM_FACES);
        if (!faces && !bindings_row_is_prop(binding, GENERATED_PROP_ID_IMAGE_SOURCE)
            && !bindings_row_is_prop(binding, GENERATED_PROP_ID_POSTER))
            continue;
        bool found = false;
        if (!faces && code_closed_string_words(plan, binding, check_literal, &found)) {
            if (found)
                return true;
            continue;
        }
        struct u32_option arm = {};
        EACH (node, plan->nodes) {
            if (i >= node->bindings.start && i - node->bindings.start < node->bindings.len) {
                arm = node->arm;
                break;
            }
        }
        if (can_be_data(plan, (struct image_body){binding.expr, arm, faces ? IMAGE_FACES : IMAGE_SOURCE}))
            return true;
    }
    return false;
}
