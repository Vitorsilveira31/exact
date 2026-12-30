// engine/core-plan/src/theme.rs
#include "core-plan.h"

LIST(font_member_list, struct font_member);

static struct support_lower_option theme_image_lookup(struct slice key, bool paint_order, bool contextual);

// theme.rs:317-319
struct plan_value_option theme_paint_value(const struct plan *p, enum generated_style_id id,
                                           struct slice name) {
    struct u8_slice_pair_option token = theme_paint_token(p, (uint16_t)id, name);
    if (!token.some)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, theme_value(token.value, theme_takes_number((uint16_t)id))};
}

// theme.rs:331-333
struct plan_value theme_themed(const struct plan *p, struct u32_list order, struct properties_field field,
                               struct plan_value v) {
    struct plan_value_option resolved = theme_resolve(p, order, field, &v);
    return resolved.some ? resolved.value : v;
}

// theme.rs:335-354
struct plan_value_option theme_resolve(const struct plan *p, struct u32_list order,
                                       struct properties_field field, const struct plan_value *v) {
    bool number;
    switch (field.kind) {
    case PROPERTIES_FIELD_STYLE:
        if (field.style.id.value == STYLE_PROP_ID_FIELD_SIZING.value
            || field.style.id.value == STYLE_PROP_ID_LINE_HEIGHT.value)
            return (struct plan_value_option){};
        number = field.style.id.value == STYLE_PROP_ID_OPACITY.value
                 || field.style.id.value == STYLE_PROP_ID_FLEX_GROW.value;
        break;
    case PROPERTIES_FIELD_BORDER:
        number = false;
        break;
    case PROPERTIES_FIELD_HOST_STYLE:
        if (field.host_style == GENERATED_STYLE_ID_COLOR_SCHEME)
            return (struct plan_value_option){};
        number = theme_takes_number(field.host_style);
        break;
    default:
        return (struct plan_value_option){};
    }
    struct slice_option name = plan_value_as_str(v);
    if (!name.some)
        return (struct plan_value_option){};
    const struct theme_row *row = theme_find(p, order, name.value);
    if (!row)
        return (struct plan_value_option){};
    if (field.kind == PROPERTIES_FIELD_STYLE && field.style.id.value == STYLE_PROP_ID_COLOR.value) {
        struct slice_option colour = theme_fixed_colour(p, row);
        if (!colour.some)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_STR, .str = colour.value}};
    }
    if (field.kind == PROPERTIES_FIELD_STYLE && field.style.id.value == STYLE_PROP_ID_FONT_FAMILY.value) {
        struct u16_option family = theme_fixed_family(p, row);
        if (!family.some)
            return (struct plan_value_option){};
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_NUMBER, .number = family.value}};
    }
    struct u8_slice_pair_option token = theme_read_token(p, row, false);
    if (!token.some)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, theme_value(token.value, number)};
}

// theme.rs:357-359
struct slice_option theme_any_token(const struct plan *p, struct slice name) {
    const struct theme_row *row = theme_entry(p, name);
    if (!row)
        return (struct slice_option){};
    return (struct slice_option){true, plan_str(p, row->value)};
}

// The batch of a theme: the link runs `run` once with the context, and the parser runs in `run`.
// A parser that returns a value keeps it with `some`, so that a missing run is seen.
struct theme_batch_inks {
    struct inks (*parse)(void *context);
    void *context;
    bool some;
    struct inks value;
};

static void theme_batch_inks_run(void *context) {
    struct theme_batch_inks *b = context;
    struct inks (*parse)(void *context) = b->parse;
    b->parse = nullptr;
    b->some = false;
    if (parse) {
        b->value = parse(b->context);
        b->some = true;
    }
}

struct theme_batch_modes {
    struct modes (*parse)(void *context);
    void *context;
    bool some;
    struct modes value;
};

static void theme_batch_modes_run(void *context) {
    struct theme_batch_modes *b = context;
    struct modes (*parse)(void *context) = b->parse;
    b->parse = nullptr;
    b->some = false;
    if (parse) {
        b->value = parse(b->context);
        b->some = true;
    }
}

struct theme_batch_u32_u8_map {
    struct u32_u8_map (*parse)(void *context);
    void *context;
    bool some;
    struct u32_u8_map value;
};

static void theme_batch_u32_u8_map_run(void *context) {
    struct theme_batch_u32_u8_map *b = context;
    struct u32_u8_map (*parse)(void *context) = b->parse;
    b->parse = nullptr;
    b->some = false;
    if (parse) {
        b->value = parse(b->context);
        b->some = true;
    }
}

struct theme_batch_state_session {
    bool (*parse)(void *context, struct state_session *out, struct slice *error);
    void *context;
    bool some, ok;
    struct state_session value;
    struct slice error;
};

static void theme_batch_state_session_run(void *context) {
    struct theme_batch_state_session *b = context;
    bool (*parse)(void *context, struct state_session *out, struct slice *error) = b->parse;
    b->parse = nullptr;
    b->some = false;
    if (parse) {
        b->ok = parse(b->context, &b->value, &b->error);
        b->some = true;
    }
}

struct theme_batch_vm_admission {
    bool (*parse)(void *context, struct vm_admission *out, struct slice *error);
    void *context;
    bool some, ok;
    struct vm_admission value;
    struct slice error;
};

static void theme_batch_vm_admission_run(void *context) {
    struct theme_batch_vm_admission *b = context;
    bool (*parse)(void *context, struct vm_admission *out, struct slice *error) = b->parse;
    b->parse = nullptr;
    b->some = false;
    if (parse) {
        b->ok = parse(b->context, &b->value, &b->error);
        b->some = true;
    }
}

// theme.rs:371-383
struct inks theme_in_batch_inks(const struct core_plan_links *links, const struct plan *plan,
                                struct inks (*parse)(void *context), void *context) {
    if (!links->theme.some || !links->theme.value.batch || !plan->theme.count)
        return parse(context);
    struct theme_batch_inks batch = {parse, context};
    links->theme.value.batch(plan, theme_batch_inks_run, &batch);
    if (!batch.some)
        UNREACHABLE("a theme batch must run its parser exactly once");
    return batch.value;
}

// theme.rs:371-383
struct modes theme_in_batch_modes(const struct core_plan_links *links, const struct plan *plan,
                                  struct modes (*parse)(void *context), void *context) {
    if (!links->theme.some || !links->theme.value.batch || !plan->theme.count)
        return parse(context);
    struct theme_batch_modes batch = {parse, context};
    links->theme.value.batch(plan, theme_batch_modes_run, &batch);
    if (!batch.some)
        UNREACHABLE("a theme batch must run its parser exactly once");
    return batch.value;
}

// theme.rs:371-383
bool theme_in_batch_state_session_slice_result(const struct core_plan_links *links, const struct plan *plan,
                                               bool (*parse)(void *context, struct state_session *out,
                                                             struct slice *error),
                                               void *context, struct state_session *out,
                                               struct slice *error) {
    if (!links->theme.some || !links->theme.value.batch || !plan->theme.count)
        return parse(context, out, error);
    struct theme_batch_state_session batch = {parse, context};
    links->theme.value.batch(plan, theme_batch_state_session_run, &batch);
    if (!batch.some)
        UNREACHABLE("a theme batch must run its parser exactly once");
    if (!batch.ok) {
        *error = batch.error;
        return false;
    }
    *out = batch.value;
    return true;
}

// theme.rs:371-383
struct u32_u8_map theme_in_batch_u32_u8_map(const struct core_plan_links *links, const struct plan *plan,
                                            struct u32_u8_map (*parse)(void *context), void *context) {
    if (!links->theme.some || !links->theme.value.batch || !plan->theme.count)
        return parse(context);
    struct theme_batch_u32_u8_map batch = {parse, context};
    links->theme.value.batch(plan, theme_batch_u32_u8_map_run, &batch);
    if (!batch.some)
        UNREACHABLE("a theme batch must run its parser exactly once");
    return batch.value;
}

// theme.rs:371-383
bool theme_in_batch_vm_admission_slice_result(const struct core_plan_links *links, const struct plan *plan,
                                              bool (*parse)(void *context, struct vm_admission *out,
                                                            struct slice *error),
                                              void *context, struct vm_admission *out, struct slice *error) {
    if (!links->theme.some || !links->theme.value.batch || !plan->theme.count)
        return parse(context, out, error);
    struct theme_batch_vm_admission batch = {parse, context};
    links->theme.value.batch(plan, theme_batch_vm_admission_run, &batch);
    if (!batch.some)
        UNREACHABLE("a theme batch must run its parser exactly once");
    if (!batch.ok) {
        *error = batch.error;
        return false;
    }
    *out = batch.value;
    return true;
}

// theme.rs:387-389
bool theme_contextual(struct core_plan_links links) {
    return links.theme.some && links.theme.value.contextual;
}

// theme.rs:392-408
// Origin/image node and property entries selected when `IMAGES` or contextual theme is active.
static struct support_lower_option theme_image_lookup(struct slice key, bool paint_order, bool contextual) {
    if (slice_is(key, "node.Image"))
        return (struct support_lower_option){true, {.kind = SUPPORT_LOWER_NODE, .node = LAYOUT_KIND_IMAGE}};
    if (slice_is(key, "node.Head") && contextual)
        return (struct support_lower_option){true,
                                             {.kind = SUPPORT_LOWER_NODE, .node = LAYOUT_KIND_METADATA}};
    if (slice_is(key, "prop.imageSource"))
        return (struct support_lower_option){
            true,
            {.kind = SUPPORT_LOWER_PROPERTY,
             .property = {.kind = PROPERTIES_FIELD_STRING, .string = STRING_PROPERTY_IMAGE_SOURCE}}};
    if (slice_is(key, "layout.image-paint-order") && paint_order)
        return (struct support_lower_option){true, {.kind = SUPPORT_LOWER_METADATA}};
    if (slice_in(key, "style.mode", "style.widows", "style.orphans") && contextual)
        return (struct support_lower_option){true, {.kind = SUPPORT_LOWER_METADATA}};
    return (struct support_lower_option){};
}

// theme.rs:411-425
struct support_lower_option theme_lookup_extra(struct core_plan_links links, struct slice key) {
    // IMAGE_NODES is set, so the image branch always runs; SELECT is u32::MAX.
    bool paint_order = (links.property_mask & PAINT_ORDER) != 0;
    return theme_image_lookup(key, paint_order, theme_contextual(links));
}

// theme.rs:429-445
struct stack_member_kind_u16_pair_option theme_generic_font_stack(struct slice name) {
    name = slice_ascii_lower(name);
    if (slice_is(name, "-apple-system"))
        return (struct stack_member_kind_u16_pair_option){true, {STACK_MEMBER_KIND_SYSTEM_UI, 0}};
    for (uint32_t i = 1; i < STACK_MEMBER_KIND_ALL.count; i++) {
        enum stack_member_kind kind = STACK_MEMBER_KIND_ALL.at[i];
        if (slice_equal(name, stack_member_kind_name(kind)))
            return (struct stack_member_kind_u16_pair_option){true, {kind, (uint16_t)(i - 1)}};
    }
    return (struct stack_member_kind_u16_pair_option){};
}

// The member of a parsed font family: its name, and the generic family it stands for, if any.
// A quoted name is one that starts and ends with the same quote mark.
static void theme_font_member_push(struct slice trimmed, uint32_t *start, uint32_t end,
                                   struct font_member_list *parsed) {
    struct slice raw = slice_trim(slice_range(trimmed, *start, end));
    *start = end + 1;
    struct font_member member = {};
    bool quoted = raw.length >= 2
                  && ((raw.at[0] == '"' && raw.at[raw.length - 1] == '"')
                      || (raw.at[0] == '\'' && raw.at[raw.length - 1] == '\''));
    if (quoted) {
        member.name = slice_trim(slice_range(raw, 1, raw.length - 1));
    } else {
        member.name = raw;
        member.generic = theme_generic_font_stack(raw);
    }
    if (member.name.length)
        PUSH(parsed, member);
}

// Whether the stack member `id` is the family `family`.
static bool theme_member_is_family(const struct plan *plan, uint32_t id, uint32_t family) {
    const struct stack_members_row *member = plan_stack_member(plan, id);
    return member->family.some && member->family.value == family;
}

// Whether the stack member `id` answers to the parsed font family `part`.
static bool theme_font_member_matches(const struct plan *plan, uint32_t id, const struct font_member *part) {
    const struct stack_members_row *member = plan_stack_member(plan, id);
    if (part->generic.some)
        return member->kind == part->generic.value.first && !member->family.some;
    if (member->kind != STACK_MEMBER_KIND_FAMILY || !member->family.some)
        return false;
    const struct families_row *family = plan_familie(plan, member->family.value);
    return slice_equal_ignore_case(plan_str(plan, family->name), part->name);
}

// Whether the stack has exactly the parsed members, in order.
static bool theme_font_stack_is(const struct plan *plan, const struct stacks_row *stack,
                                const struct font_member_list *parsed) {
    if (stack->members.len != parsed->count)
        return false;
    for (uint32_t k = 0; k < parsed->count; k++)
        if (!theme_font_member_matches(plan, stack->members.start + k, &parsed->at[k]))
            return false;
    return true;
}

// The first family with this name, by its position in the plan.
static bool theme_family_named(const struct plan *plan, struct slice name, uint32_t *out) {
    for (uint32_t f = 0; f < plan->families.count; f++)
        if (slice_equal_ignore_case(plan_str(plan, plan->families.at[f].name), name)) {
            *out = f;
            return true;
        }
    return false;
}

// The stack that starts with the family, else the first stack that has it among its members.
static bool theme_stack_of_family(const struct plan *plan, uint32_t family, uint32_t *out) {
    for (uint32_t s = 0; s < plan->stacks.count; s++) {
        const struct stacks_row *stack = &plan->stacks.at[s];
        if (stack->members.len && theme_member_is_family(plan, stack->members.start, family)) {
            *out = s;
            return true;
        }
    }
    for (uint32_t s = 0; s < plan->stacks.count; s++) {
        const struct stacks_row *stack = &plan->stacks.at[s];
        for (uint32_t k = 0; k < stack->members.len; k++)
            if (theme_member_is_family(plan, stack->members.start + k, family)) {
                *out = s;
                return true;
            }
    }
    return false;
}

// theme.rs:453-528
struct u16_option theme_font_family_stack(const struct plan *plan, struct slice text) {
    struct slice trimmed = slice_trim(text);
    struct slice digits = slice_starts(trimmed, TEXT("#")) ? slice_from(trimmed, 1) : trimmed;
    uint16_t index;
    if (slice_u16(digits, &index))
        return index < plan->stacks.count ? (struct u16_option){true, index} : (struct u16_option){};

    struct font_member_list parsed = {};
    uint32_t start = 0;
    bool quoted = false;
    uint8_t quote = 0;
    for (uint32_t i = 0; i < trimmed.length; i++) {
        uint8_t byte = (uint8_t)trimmed.at[i];
        if (quoted) {
            if (byte == quote)
                quoted = false;
        } else if (byte == '"' || byte == '\'') {
            quoted = true;
            quote = byte;
        } else if (byte == ',') {
            theme_font_member_push(trimmed, &start, i, &parsed);
        }
    }
    theme_font_member_push(trimmed, &start, trimmed.length, &parsed);
    if (!parsed.count)
        return (struct u16_option){};

    // A stack that matches the whole list exactly comes first.
    for (uint32_t s = 0; s < plan->stacks.count; s++)
        if (theme_font_stack_is(plan, &plan->stacks.at[s], &parsed))
            return (struct u16_option){true, (uint16_t)s};

    // Otherwise the authored order decides, and a family leads the stack that starts with it.
    for (uint32_t k = 0; k < parsed.count; k++) {
        const struct font_member *part = &parsed.at[k];
        if (part->generic.some) {
            uint16_t generic = part->generic.value.second;
            return generic < plan->stacks.count ? (struct u16_option){true, generic} : (struct u16_option){};
        }
        uint32_t family;
        if (!theme_family_named(plan, part->name, &family))
            continue;
        uint32_t stack;
        if (theme_stack_of_family(plan, family, &stack))
            return (struct u16_option){true, (uint16_t)stack};
    }
    return (struct u16_option){};
}

// Whether the code is a literal, which the scan reads without a plan value.
static bool theme_is_literal(const struct plan *p, struct plan_code code) {
    struct code_scan scan = {};
    struct code_value value;
    struct expression_error error;
    return code_scan_literal(&scan, plan_code_at(p, code), &value, &error);
}

// theme.rs:531-542
struct properties_field_option theme_dynamic_control_field(const struct plan *p, struct bindings_row b) {
    if (theme_is_literal(p, b.expr))
        return (struct properties_field_option){};
    return (struct properties_field_option){
        true, {.kind = PROPERTIES_FIELD_COLUMN, .column = {GENERATED_PROP_ID_TYPE, COLUMNS_KIND_STR}}};
}

// theme.rs:546-557
bool theme_dynamic_text_input_type(const struct plan *p, struct bindings_row b) {
    if (b.kind != BINDING_KIND_PROP || b.id != GENERATED_PROP_ID_TYPE || theme_is_literal(p, b.expr))
        return false;
    EACH (n, p->nodes) {
        if (n->node_type != GENERATED_NODE_TYPE_TEXT_INPUT)
            continue;
        for (uint32_t k = 0; k < n->bindings.len; k++) {
            struct bindings_row row = plan_binding(p, n->bindings.start + k);
            if (row.kind == b.kind && row.id == b.id && plan_code_equal(row.expr, b.expr))
                return true;
        }
    }
    return false;
}

// theme.rs:559-571
bool theme_skips_table(struct core_plan_links links, struct slice key) {
    return theme_contextual(links)
           && slice_in(key, "table.faces", "table.families", "table.axes", "table.theme_slices",
                       "table.sequences", "table.surfaces", "table.surface_args");
}
