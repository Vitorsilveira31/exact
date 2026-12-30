// web/src/viewport_pointer.rs
#include "viewport-pointer.h"
#include "development.h"
#include "live-styles.h"
#include "editor.h"
#include "styles-caption.h"
#include "resources.h"
#include "host-sources.h"
#include "../core-regions/core-regions.h"

static const struct slice POINTERS[] = {TEXT("fine"), TEXT("coarse"), TEXT("none")};

struct web_pointer_sheet {
    struct u32_set nodes, regions, viewport, hosts, derives, sizes;
    struct u64_set lowered, defaults;
    struct u32_u32_map fields;
    struct u32_plan_value_map answers[3];
    struct u32_plan_value_map pointer_values, size_values;
    struct u32_set otherwise, omitted;
    bool only, pending, media;
    struct builder size_css;
};

static uint64_t style_key(uint32_t site, uint16_t id) {
    return ((uint64_t)site << 16) | id;
}

bool web_pointer_only(const struct web_projection *context) {
    return context->pointer && context->pointer->only;
}

bool web_pointer_unused(const struct web_projection *context, uint32_t resource) {
    return context->pointer && u32_set_has(context->pointer->omitted, resource);
}

bool web_pointer_region(const struct web_projection *context, uint32_t id) {
    return context->pointer && u32_set_has(context->pointer->regions, id);
}

bool web_pointer_style(const struct web_projection *context, uint32_t site, uint16_t id, bool initial) {
    const struct web_pointer_sheet *sheet = context->pointer;
    return sheet && u64_set_has(initial ? sheet->defaults : sheet->lowered, style_key(site, id));
}

void web_pointer_mark(struct web_projection *context, uint32_t site) {
    struct web_pointer_sheet *sheet = context->pointer;
    if (!sheet)
        return;
    if (u32_set_has(sheet->nodes, site)) {
        sheet->media = true;
        web_attribute(&context->page.markup, TEXT("data-exact-pointer"), format("{}", site));
    } else if (u32_set_has(sheet->sizes, site)) {
        sheet->media = true;
        web_attribute(&context->page.markup, TEXT("data-exact-size"), format("{}", site));
    }
}

struct slice web_pointer_sizes(const struct web_projection *context) {
    const struct web_pointer_sheet *sheet = context ? context->pointer : nullptr;
    return sheet && sheet->media ? built(&sheet->size_css) : (struct slice){};
}

static void inputs(const struct plan *plan, struct web_pointer_sheet *sheet) {
    EACH (row, plan->resources) {
        struct slice source = plan_str(plan, row->source);
        if (!web_host_source(source))
            continue;
        uint32_t id = (uint32_t)(row - plan->resources.at);
        // Preserve unsupported geometry for the publisher's diagnostic even if no view reads it.
        if (slice_in(source, "exactGeometry", "exactNativeChain")
            && !geometry_checked(plan, row, geometry_project).some)
            continue;
        u32_set_add(&sheet->hosts, id);
        if (!slice_is(source, "exactViewport") || row->gate.len || row->args.len
            || row->each.len || row->reader || row->keep || row->initial.len || row->placeholder.some
            || row->placeholder_value.len)
            continue;
        struct plan_value sample;
        if (!web_resource_initial(plan, id, &sample) || sample.kind != PLAN_VALUE_RECORD)
            continue;
        u32_set_add(&sheet->viewport, id);
        const struct types_row *type = plan_type(plan, row->ty);
        for (uint32_t field = 0; field < type->fields.len; ++field) {
            if (!slice_is(plan_str(plan, plan_field(plan, type->fields.start + field)->name), "pointer"))
                continue;
            u32_u32_map_put(&sheet->fields, id, field);
            for (uint32_t p = 0; p < 3; ++p) {
                struct plan_value_list fields = {};
                for (uint32_t i = 0; i < type->fields.len; ++i) {
                    struct plan_value value = i == field ? plan_value_str(POINTERS[p])
                                                        : (struct plan_value){.kind = PLAN_VALUE_UNIT};
                    PUSH(&fields, value);
                }
                u32_plan_value_map_put(&sheet->answers[p], id, plan_value_record(fields));
            }
        }
    }
}

// Accept only expressions whose sole input is the pointer field. The evaluator
// owns equality and branching, including through a chain of top-level derives.
static bool pointer_expression(const struct web_projection *context, struct plan_code code) {
    const struct web_pointer_sheet *sheet = context->pointer;
    const uint32_t *field = nullptr;
    bool reads = false;
    EACH (step, bytecode_instructions(plan_code(context->plan, code))) {
        if (!step->ok)
            return false;
        struct bytecode_instruction op = step->value;
        uint32_t id = (uint32_t)op.args.at[0];
        if (field) {
            if (op.op != OPCODE_FIELD || id != *field)
                return false;
            field = nullptr;
            reads = true;
            continue;
        }
        switch (op.op) {
        case OPCODE_LOAD_RESOURCE:
            field = u32_u32_map_get(sheet->fields, id);
            if (!field)
                return false;
            break;
        case OPCODE_LOAD_DERIVE:
            if (!u32_set_has(sheet->derives, id))
                return false;
            reads = true;
            break;
        case OPCODE_BOOL:
        case OPCODE_NUMBER:
        case OPCODE_STR:
        case OPCODE_EQ:
        case OPCODE_NE:
        case OPCODE_NOT:
        case OPCODE_JUMP:
        case OPCODE_JUMP_IF_FALSE:
        case OPCODE_RETURN:
            break;
        default:
            return false;
        }
    }
    return reads && !field;
}

static bool choices(const struct web_projection *context, struct plan_code code, struct plan_value values[3]) {
    TRY(pointer_expression(context, code));
    struct web_projection sample = *context;
    struct slice error = {};
    for (uint32_t i = 0; i < 3; i++) {
        sample.answers = context->pointer->answers[i];
        TRY(web_evaluate(&sample, code, &values[i], &error));
    }
    return true;
}

static bool can_print(const struct web_projection *context, struct bindings_row binding) {
    if (binding.kind != BINDING_KIND_STYLE || !binding.written || web_look_part(binding.id).some)
        return false;
    switch (binding.id) {
    case GENERATED_STYLE_ID_TEXT_COLOR:
        return !context->plan->axes.count;
    case GENERATED_STYLE_ID_TINT_COLOR:
    case GENERATED_STYLE_ID_LINE_CLAMP:
    case GENERATED_STYLE_ID_ROTATE_AXIS:
    case GENERATED_STYLE_ID_TRANSLATE_PERCENT:
    case GENERATED_STYLE_ID_TRANSLATE_Z:
    case GENERATED_STYLE_ID_MODE:
    case GENERATED_STYLE_ID_EXIT_ANIMATION:
    case GENERATED_STYLE_ID_LAYOUT_TRANSITION:
        return false;
    default:
        return true;
    }
}

static bool declaration(struct web_projection *context, uint32_t site, struct bindings_row binding,
                        struct plan_value value, struct slice *text) {
    const struct nodes_row *node = &context->plan->nodes.at[site];
    if (web_svg_region(node, binding.id))
        return false;
    if (value.kind == PLAN_VALUE_STR)
        EACH (role, context->plan->theme)
            if (slice_contains(value.str, plan_str(context->plan, role->name)))
                return false;
    struct slice css, error = {};
    TRY(web_style_value(context, node, binding, value, 0, &css, &error));
    struct builder extra = {};
    css = web_caption_place(web_button_caption(context, node), binding.id, css, &extra);
    css = web_editor_padding(context, node, binding.id, css);
    if (!css.length || (extra.length && binding.id != GENERATED_STYLE_ID_DISPLAY)
        || slice_contains(css, TEXT(";")))
        return false;
    *text = format("{}:{}", context->css_names[binding.id], slice_replace(css, TEXT("<"), TEXT("\\3c ")));
    return true;
}

static void pointer_styles(struct web_projection *context) {
    const struct plan *plan = context->plan;
    struct web_pointer_sheet *sheet = context->pointer;
    EACH (derive, plan->derives)
        if (!derive->owner.some && pointer_expression(context, derive->body))
            u32_set_add(&sheet->derives, (uint32_t)(derive - plan->derives.at));
    for (uint32_t site = 0; site < plan->nodes.count; ++site) {
        struct bindings_range range = plan->nodes.at[site].bindings;
        for (uint32_t index = range.start; index < range.start + range.len; index++) {
            struct bindings_row row = plan_binding(plan, index);
            const struct bindings_row *binding = &row;
            struct plan_value values[3];
            if (!can_print(context, *binding) || !choices(context, binding->expr, values))
                continue;
            struct slice css[3];
            bool ok = true;
            for (uint32_t i = 0; i < 3; ++i)
                ok &= declaration(context, site, *binding, values[i], &css[i]);
            if (!ok)
                continue;
            uint64_t key = style_key(site, binding->id);
            u64_set_add(&sheet->lowered, key);
            if (context->recording)
                u32_plan_value_map_put(&sheet->pointer_values, index, values[0]);
            if (slice_equal(css[0], css[1]) && slice_equal(css[0], css[2]))
                continue;
            u32_set_add(&sheet->nodes, site);
            struct builder *out = &context->page.look_css;
            struct slice selector = format("[data-exact-pointer=\"{}\"]", site);
            if (binding->id != GENERATED_STYLE_ID_DISPLAY) {
                u64_set_add(&sheet->defaults, key);
                put_format(out, "{}{{{}!important}}", selector, css[0]);
            }
            for (uint32_t i = 1; i < 3; i++)
                if (!slice_equal(css[i], css[0]))
                    put_format(out, "@media (pointer: {}){{{}{{{}!important}}}}", POINTERS[i], selector, css[i]);
        }
    }
}

// A hidden arm stays mounted. Do this only for passive presentation with no
// local state, event handlers, authored IDs or embedded component instances.
static bool passive(struct web_projection *context, struct schedule_group group, struct u32_list *roots,
                    uint32_t depth) {
    if (depth > MAX_SITE_DEPTH)
        return false;
    const struct plan *plan = context->plan;
    if (group.kind == SCHEDULE_GROUP_ARM) {
        EACH (slot, plan->slots)
            if (slot->owner.some && slot->owner.value == group.arm)
                return false;
        EACH (derive, plan->derives)
            if (derive->owner.some && derive->owner.value == group.arm)
                return false;
    }
    EACH (packed, topology_children(context->tree, group)) {
        struct schedule_site child = packed_site_unpack(*packed);
        if (child.kind == SCHEDULE_SITE_NODE) {
            const struct nodes_row *node = &plan->nodes.at[child.node];
            if (node->handlers.len || node->surface.some || (node->node_type != GENERATED_NODE_TYPE_VIEW
                                                            && node->node_type != GENERATED_NODE_TYPE_TEXT))
                return false;
            EACH (b, sites_node_bindings(plan, node))
                if (bindings_row_is_prop(*b, GENERATED_PROP_ID_ID)
                    || (!(b->kind == BINDING_KIND_STYLE && web_pointer_style(context, child.node, b->id, false))
                        && !unsettled_is_literal(plan, plan_code(plan, b->expr))))
                    return false;
            struct schedule_group next = {.kind = SCHEDULE_GROUP_NODE, .node = child.node};
            TRY(passive(context, next, nullptr, depth + 1));
            if (roots)
                PUSH(roots, child.node);
        } else if (child.kind == SCHEDULE_SITE_BRANCH) {
            const struct regions_row *region = plan_region(plan, child.branch);
            if (region->kind != REGION_KIND_WHEN
                || (!unsettled_is_literal(plan, plan_code(plan, region->subject))
                    && !pointer_expression(context, region->subject)))
                return false;
            for (uint32_t i = 0; i < region->arms.len; ++i) {
                struct schedule_group next = {.kind = SCHEDULE_GROUP_ARM, .arm = region->arms.start + i};
                TRY(passive(context, next, roots, depth + 1));
            }
        } else {
            return false;
        }
    }
    return true;
}

static void pointer_arms(struct web_projection *context) {
    const struct plan *plan = context->plan;
    struct web_pointer_sheet *sheet = context->pointer;
    uint8_t *hidden = allocate(plan->nodes.count);
    EACH (region, plan->regions) {
        struct plan_value values[3];
        if (region->kind != REGION_KIND_WHEN || region->arms.len != 2 || !choices(context, region->subject, values)
            || values[0].kind != PLAN_VALUE_BOOL || values[1].kind != PLAN_VALUE_BOOL
            || values[2].kind != PLAN_VALUE_BOOL)
            continue;
        struct u32_list roots[2] = {};
        bool ok = true;
        for (uint32_t arm = 0; arm < 2; arm++) {
            struct schedule_group group = {.kind = SCHEDULE_GROUP_ARM, .arm = region->arms.start + arm};
            ok &= passive(context, group, &roots[arm], 0);
        }
        if (!ok)
            continue;
        u32_set_add(&sheet->regions, (uint32_t)(region - plan->regions.at));
        if (roots[1].count)
            u32_set_add(&sheet->otherwise, region->arms.start + 1);
        for (uint32_t arm = 0; arm < 2; ++arm)
            EACH (site, roots[arm])
                for (uint32_t p = 0; p < 3; ++p)
                    if (values[p].bool_ != (arm == 0))
                        hidden[*site] |= 1 << p;
    }
    for (uint32_t site = 0; site < plan->nodes.count; ++site) {
        if (!hidden[site])
            continue;
        struct slice_list queries = {};
        for (uint32_t i = 0; i < 3; ++i)
            if (hidden[site] & (1 << i))
                PUSH(&queries, format("(pointer: {})", POINTERS[i]));
        u32_set_add(&sheet->nodes, site);
        put_format(&context->page.look_css, "@media {}{{[data-exact-pointer=\"{}\"]{{display:none!important}}}}",
                   slice_join(queries, TEXT(",")), site);
    }
}

struct viewport_reads {
    const struct plan *plan;
    struct u32_set viewport, unused;
    struct u32_u32_map resources;
    uint32_t *uses;
    bool sizes;
};

static void examine_reads(void *raw, struct plan_code code) {
    struct viewport_reads *reads = raw;
    if (!code.len)
        return;
    const struct plan *plan = reads->plan;
    const struct types_row *record = nullptr;
    EACH (step, bytecode_instructions(plan_code(plan, code))) {
        if (!step->ok)
            return;
        struct bytecode_instruction op = step->value;
        uint32_t id = op.args.at[0];
        if (record) {
            if (op.op != OPCODE_FIELD || id >= record->fields.len)
                reads->sizes = true;
            else {
                struct slice field = plan_str(plan, plan_field(plan, record->fields.start + id)->name);
                reads->sizes |= slice_in(field, "width", "height");
            }
            record = nullptr;
        }
        if (op.op == OPCODE_LOAD_DERIVE && reads->uses)
            reads->uses[id]++;
        struct generated_operand_list operands = opcode_operands(op.op);
        if (operands.count && operands.at[0].kind == GENERATED_OPERAND_IDX
            && slice_is(operands.at[0].idx, "resources")) {
            u32_u32_map_put(&reads->resources, code.offset + op.pc + 1, id);
            u32_set_remove(&reads->unused, id);
            if (op.op == OPCODE_LOAD_RESOURCE && u32_set_has(reads->viewport, id))
                record = plan_type(plan, plan_resource(plan, id)->ty);
        }
    }
}

// A page may also read other resources. Only reads of viewport dimensions keep a size binding live.
static bool viewport_live(struct web_projection *context) {
    struct web_pointer_sheet *sheet = context->pointer;
    struct plan plan = *context->plan;
    plan.bindings = bindings_row_list_clone(plan.bindings);
    plan.regions = regions_row_list_clone(plan.regions);
    for (uint32_t site = 0; site < plan.nodes.count; ++site) {
        struct bindings_range range = plan.nodes.at[site].bindings;
        for (uint32_t i = range.start; i < range.start + range.len; i++) {
            struct bindings_row *binding = &plan.bindings.at[i];
            if (binding->kind == BINDING_KIND_STYLE && web_pointer_style(context, site, binding->id, false))
                binding->expr = (struct plan_code){};
        }
    }
    EACH (id, sheet->regions)
        plan.regions.at[*id].subject = (struct plan_code){};
    if (sheet->derives.count && (sheet->regions.count || sheet->lowered.count)) {
        plan.derives = derives_row_list_clone(plan.derives);
        struct viewport_reads refs = {.plan = &plan,
                                      .uses = allocate(plan.derives.count * sizeof(uint32_t))};
        plan_each_code(&plan, examine_reads, &refs);
        EACH_BACK (id, sheet->derives) {
            if (refs.uses[*id])
                continue;
            struct derives_row *row = &plan.derives.at[*id];
            EACH (step, bytecode_instructions(plan_code(&plan, row->body)))
                if (step->ok && step->value.op == OPCODE_LOAD_DERIVE)
                    refs.uses[step->value.args.at[0]]--;
            row->body = (struct plan_code){};
        }
    }
    struct viewport_reads reads = {.plan = &plan, .viewport = sheet->viewport,
                                   .unused = u32_set_clone(sheet->hosts)};
    plan_each_code(&plan, examine_reads, &reads);
    EACH (row, plan.resources)
        if (row->placeholder.some)
            u32_set_remove(&reads.unused, row->placeholder.value);
    EACH (row, plan.mutation_refreshes)
        u32_set_remove(&reads.unused, row->resource);
    EACH (row, plan.resource_pages)
        u32_set_remove(&reads.unused, row->resource);
    EACH (guard, plan.route_guards)
        EACH (id, plan_route_guard_resources(&plan, guard))
            u32_set_remove(&reads.unused, *id);
    sheet->omitted = reads.unused;
    return reads.sizes;
}

struct size_rule {
    struct slice query, css;
};
LIST(size_rule_list, struct size_rule);

struct size_style {
    uint32_t site, binding;
    uint16_t id;
    bool dimension;
    struct slice base;
    struct plan_value value;
    struct size_rule_list rules;
};
LIST(size_styles, struct size_style);

static bool media_value(const struct plan *plan, struct bytecode_instruction op, bool dimension,
                        struct plan_value *value) {
    if (op.op == OPCODE_NUMBER && isfinite(op.number) && (!dimension || op.number >= 0)) {
        *value = (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = op.number};
        return true;
    }
    if (op.op != OPCODE_STR || dimension || op.args.at[0] >= plan->strings.count)
        return false;
    *value = plan_value_str(plan->strings.at[op.args.at[0]]);
    return true;
}

static bool media_query(const struct web_projection *context, const struct bytecode_instruction *ops,
                        struct slice *query) {
    if (ops[0].op != OPCODE_LOAD_RESOURCE || ops[1].op != OPCODE_FIELD || ops[2].op != OPCODE_NUMBER
        || !isfinite(ops[2].number) || trunc(ops[2].number) != ops[2].number)
        return false;
    uint32_t id = (uint32_t)ops[0].args.at[0];
    if (!u32_set_has(context->pointer->viewport, id))
        return false;
    const struct plan *plan = context->plan;
    const struct types_row *type = plan_type(plan, plan->resources.at[id].ty);
    uint32_t index = (uint32_t)ops[1].args.at[0];
    if (index >= type->fields.len)
        return false;
    struct slice name = plan_str(plan, plan_field(plan, type->fields.start + index)->name);
    if (!slice_in(name, "width", "height"))
        return false;
    struct slice comparison;
    switch (ops[3].op) {
    case OPCODE_GE:
        comparison = TEXT(">=");
        break;
    case OPCODE_GT:
        comparison = TEXT(">");
        break;
    case OPCODE_LE:
        comparison = TEXT("<=");
        break;
    case OPCODE_LT:
        comparison = TEXT("<");
        break;
    default:
        return false;
    }
    *query = format("({} {} {}px)", name, comparison, ops[2].number);
    return true;
}

// Each later media block wraps the previous expression in its false arm. Walk
// from the base out so overlapping conditions retain their order in the cascade.
static bool size_choices(struct web_projection *context, struct bindings_row binding,
                         struct size_style *style) {
    const struct plan *plan = context->plan;
    struct bytecode_instruction_list ops = {};
    EACH (step, bytecode_instructions(plan_code(plan, binding.expr))) {
        if (!step->ok)
            return false;
        PUSH(&ops, step->value);
    }
    if (ops.count < 9 || (ops.count - 2) % 7 || ops.at[ops.count - 1].op != OPCODE_RETURN)
        return false;
    struct bytecode_instruction base = ops.at[ops.count - 2];
    struct plan_value value;
    TRY(media_value(plan, base, style->dimension, &value));
    style->value = value;
    TRY(declaration(context, style->site, binding, value, &style->base));
    size_t next = base.pc;
    bool changed = false;
    for (uint32_t at = ops.count - 2; at; at -= 7) {
        const struct bytecode_instruction *arm = &ops.at[at - 7];
        if (arm[4].op != OPCODE_JUMP_IF_FALSE || arm[4].args.at[0] != next || arm[6].op != OPCODE_JUMP
            || arm[6].args.at[0] != ops.at[ops.count - 1].pc)
            return false;
        struct size_rule rule;
        TRY(media_query(context, arm, &rule.query));
        TRY(media_value(plan, arm[5], style->dimension, &value));
        TRY(declaration(context, style->site, binding, value, &rule.css));
        changed |= !slice_equal(rule.css, style->base);
        PUSH(&style->rules, rule);
        next = arm->pc;
    }
    return changed;
}

static void size_rules(struct web_projection *context) {
    const struct plan *plan = context->plan;
    struct web_pointer_sheet *sheet = context->pointer;
    struct size_styles styles = {};
    for (uint32_t site = 0; site < plan->nodes.count; ++site) {
        const struct nodes_row *node = &plan->nodes.at[site];
        struct bindings_range range = node->bindings;
        for (uint32_t index = range.start; index < range.start + range.len; index++) {
            struct bindings_row row = plan_binding(plan, index);
            const struct bindings_row *binding = &row;
            uint16_t id = binding->id;
            if (!can_print(context, *binding) || id == GENERATED_STYLE_ID_DIRECTION
                || web_pointer_style(context, site, id, false)
                || unsettled_is_literal(plan, plan_code(plan, binding->expr)))
                continue;
            bool dimension = id == GENERATED_STYLE_ID_WIDTH || id == GENERATED_STYLE_ID_HEIGHT;
            if (dimension && (node->node_type != GENERATED_NODE_TYPE_VIEW || node->arm.some))
                continue;
            if (!node->parent.some && (id == GENERATED_STYLE_ID_BACKGROUND_COLOR
                                       || id == GENERATED_STYLE_ID_COLOR_SCHEME))
                continue;
            struct size_style style = {.site = site, .binding = index, .id = id, .dimension = dimension};
            if (size_choices(context, *binding, &style)) {
                PUSH(&styles, style);
                u64_set_add(&sheet->lowered, style_key(site, id));
            }
        }
    }
    if (!styles.count)
        return;
    bool live = viewport_live(context);
    struct slice priority = live ? TEXT("") : TEXT("!important");
    struct builder *out = &sheet->size_css;
    EACH (style, styles) {
        uint64_t key = style_key(style->site, style->id);
        // A resize that updates content must commit pane dimensions in the same turn.
        if (live) {
            u64_set_remove(&sheet->lowered, key);
            if (style->dimension)
                continue;
        } else if (context->recording)
            u32_plan_value_map_put(&sheet->size_values, style->binding, style->value);
        u64_set_add(&sheet->defaults, key);
        u32_set_add(&sheet->sizes, style->site);
        struct slice attr = u32_set_has(sheet->nodes, style->site) ? TEXT("pointer") : TEXT("size");
        struct slice selector = format("[data-exact-{}=\"{}\"]", attr, style->site);
        struct builder extra = {};
        if (style->id == GENERATED_STYLE_ID_DISPLAY)
            web_caption_place(web_button_caption(context, &plan->nodes.at[style->site]),
                              style->id, (struct slice){}, &extra);
        put_format(out, "{}{{{}{}{}}}", selector, built(&extra), style->base, priority);
        EACH (rule, style->rules)
            put_format(out, "@media {}{{{}{{{}{}}}}}", rule->query, selector, rule->css, priority);
    }
}

static uint8_t pointer_differences(const struct web_projection *context, struct plan_code code) {
    struct plan_value values[3];
    if (!choices(context, code, values))
        return 0;
    uint8_t changed = 0;
    for (uint32_t i = 1; i < 3; i++)
        if (!plan_value_equal(&values[0], &values[i]))
            changed |= 1 << i;
    return changed;
}

// web/src/viewport_topology.rs. Hide an incorrect first frame only until
// the host has sampled a pointer-dependent text or an interactive branch.
static void guard_pointer(struct web_projection *context) {
    const struct plan *plan = context->plan;
    uint8_t changed = 0;
    bool autofocus = false;
    for (uint32_t site = 0; site < plan->nodes.count; ++site) {
        EACH (binding, sites_node_bindings(plan, &plan->nodes.at[site])) {
            autofocus |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_AUTOFOCUS);
            if (binding->kind != BINDING_KIND_STYLE || !web_pointer_style(context, site, binding->id, false))
                changed |= pointer_differences(context, binding->expr);
        }
    }
    EACH (region, plan->regions)
        if (!web_pointer_region(context, (uint32_t)(region - plan->regions.at)))
            changed |= pointer_differences(context, region->subject);
    if (!changed)
        return;
    struct slice_list queries = {};
    for (uint32_t i = 1; i < 3; ++i)
        if (changed & (1 << i))
            PUSH(&queries, format("(pointer: {})", POINTERS[i]));
    context->pointer->pending = true;
    struct builder *out = &context->page.markup;
    put(out, TEXT("<script>(()=>{const root=document.currentScript.parentElement,guard=document.createElement('style');"
                  "guard.dataset.exactViewportPending='';"
                  "guard.textContent='@media screen{body,body *{visibility:hidden!important}}';"));
    if (autofocus)
        put(out, TEXT("const show=()=>{if(!guard.isConnected)return;guard.remove();"
                      "if(matchMedia('screen').matches)queueMicrotask(()=>{for(const el of root.querySelectorAll('[autofocus]')){"
                      "if(document.activeElement!==root)return;"
                      "if(!el.closest('[aria-hidden=true]')&&el.checkVisibility({visibilityProperty:true,opacityProperty:true}))"
                      "el.focus({preventScroll:true})}})};"));
    struct slice remove = autofocus ? TEXT("show()") : TEXT("guard.remove()");
    put_format(out, "const check=()=>{{if(pointer.matches)document.head.append(guard);else {};}},"
                    "reveal=()=>{{{};clearTimeout(timer);pointer.removeEventListener('change',check);"
                    "removeEventListener('error',reveal);delete root._viewportReveal;}},timer=setTimeout(reveal,1000);"
                    "root._viewportReveal=reveal;addEventListener('error',reveal);const pointer=matchMedia(\"{}\");"
                    "pointer.addEventListener('change',check);check();document.currentScript.remove();}})();</script>",
               remove, remove, slice_join(queries, TEXT(",")));
}

void web_pointer_reveal(const struct web_projection *context, struct builder *script) {
    if (context->pointer && context->pointer->pending)
        put(script, TEXT("document.body._viewportReveal?.();"));
}

void web_pointer_prepare(struct web_projection *context) {
    const struct plan *plan = context->plan;
    context->pointer = nullptr;
    if (!plan->resources.count || web_development(context))
        return;
    struct web_pointer_sheet *sheet = allocate(sizeof *sheet);
    inputs(plan, sheet);
    if (!sheet->hosts.count)
        return;
    context->pointer = sheet;
    if (sheet->fields.count) {
        pointer_styles(context);
        pointer_arms(context);
    }
    if (sheet->viewport.count)
        size_rules(context);
    viewport_live(context);
    sheet->only = sheet->omitted.count == plan->resources.count && !plan->mutations.count
                  && !plan->timers.count && !plan->modules.count && !plan->surfaces.count
                  && !plan->router.some && !plan->resource_pages.count;
    if (!sheet->only && sheet->fields.count)
        guard_pointer(context);
}

// These literals are appended after the release plan's code pool has been compacted.
static struct plan_code append_literal(struct plan_builder *builder, const struct plan_value *value) {
    struct asm_ body = asm__new();
    plan_builder_push_literal(builder, &body, value);
    asm__simple(&body, OPCODE_RETURN);
    struct u8_list bytes = asm__finish(body);
    struct u8_list *code = plan_code_mut(&builder->plan);
    struct plan_code result = {code->count, bytes.count};
    EXTEND(code, bytes);
    return result;
}

static void move_arm(struct u32_option *arm, struct u32_u32_map moved) {
    const uint32_t *next = arm->some ? u32_u32_map_get(moved, arm->value) : nullptr;
    if (next)
        arm->value = *next;
}

// The page keeps both branches mounted and lets CSS hide the inactive one.
static void mount_branches(struct plan_builder *builder, const struct web_pointer_sheet *sheet) {
    struct plan *plan = &builder->plan;
    struct plan_value yes = {PLAN_VALUE_BOOL, .bool_ = true};
    struct plan_code always = append_literal(builder, &yes);
    struct u32_u32_map moved = {};
    EACH (row, plan->regions)
        row->order *= 2;
    EACH (id, sheet->regions) {
        plan->regions.at[*id].subject = always;
        struct regions_row next = plan->regions.at[*id];
        uint32_t other = next.arms.start + 1;
        if (!u32_set_has(sheet->otherwise, other))
            continue;
        next.order++;
        next.arms.start = plan->arms.count;
        u32_u32_map_put(&moved, other, next.arms.start);
        uint32_t owner = plan->regions.count;
        PUSH(&plan->regions, next);
        PUSH(&plan->arms, {owner});
        PUSH(&plan->arms, {owner});
    }
    EACH (row, plan->regions)
        move_arm(&row->arm, moved);
    EACH (node, plan->nodes) {
        node->order *= 2;
        move_arm(&node->arm, moved);
    }
    EACH (use, plan->component_uses) {
        use->order *= 2;
        move_arm(&use->arm, moved);
    }
    EACH (slot, plan->component_slots) {
        slot->order *= 2;
        move_arm(&slot->arm, moved);
    }
}

static void bake_derived(struct plan_builder *builder, const struct web_projection *context) {
    struct plan *plan = &builder->plan;
    struct viewport_reads reads = {.plan = plan, .uses = allocate(plan->derives.count * sizeof(uint32_t))};
    plan_each_code(plan, examine_reads, &reads);
    EACH_BACK (id, context->pointer->derives) {
        struct plan_value values[3];
        if (reads.uses[*id] || !choices(context, plan_derive(context->plan, *id)->body, values))
            continue;
        struct derives_row *row = &plan->derives.at[*id];
        EACH (step, bytecode_instructions(plan_code(plan, row->body)))
            if (step->ok && step->value.op == OPCODE_LOAD_DERIVE)
                reads.uses[step->value.args.at[0]]--;
        row->body = append_literal(builder, &values[0]);
    }
}

// Only executable code is renumbered. Displaced expressions remain in the pool.
static void omit_unused(struct plan_builder *builder, const struct web_pointer_sheet *sheet) {
    struct plan *plan = &builder->plan;
    struct viewport_reads reads = {.plan = plan, .unused = u32_set_clone(sheet->omitted)};
    plan_each_code(plan, examine_reads, &reads);
    if (!reads.unused.count)
        return;
    uint32_t *ids = allocate(sizeof(*ids) * plan->resources.count);
    uint32_t count = 0;
    for (uint32_t id = 0; id < plan->resources.count; id++) {
        if (u32_set_has(reads.unused, id))
            continue;
        ids[id] = count;
        plan->resources.at[count++] = plan->resources.at[id];
    }
    plan->resources.count = count;
    if (plan->page_targets.count) {
        uint32_t targets = plan->page_targets.count;
        plan->page_targets.count = 0;
        if (plan_needs_page_target(plan))
            plan->page_targets.count = targets;
    }
    EACH (ref, reads.resources) {
        uint32_t id = ids[ref->value];
        for (size_t i = 0; i < 4; i++)
            plan_code_mut(plan)->at[ref->key + i] = (uint8_t)(id >> (8 * i));
    }
    EACH (row, plan->resources)
        if (row->placeholder.some)
            row->placeholder.value = ids[row->placeholder.value];
    EACH (row, plan->mutation_refreshes)
        row->resource = ids[row->resource];
    EACH (row, plan->resource_pages)
        row->resource = ids[row->resource];
    EACH (guard, plan->route_guards) {
        struct slice_list names = {};
        EACH (id, plan_route_guard_resources(plan, guard))
            PUSH(&names, format("{}", ids[*id]));
        guard->resources = plan_builder_str(builder, slice_join(names, TEXT(",")));
    }
}

// Serialize the same initial values that supplied the CSS declarations.
void web_pointer_record(const struct web_projection *context, struct plan *copy) {
    const struct web_pointer_sheet *sheet = context->pointer;
    if (!sheet)
        return;
    struct plan_builder builder = plan_builder_from_plan(*copy);
    EACH (entry, sheet->pointer_values)
        builder.plan.bindings.at[entry->key].expr = append_literal(&builder, &entry->value);
    if (sheet->regions.count)
        mount_branches(&builder, sheet);
    if (sheet->derives.count && (sheet->pointer_values.count || sheet->regions.count))
        bake_derived(&builder, context);
    EACH (entry, sheet->size_values)
        builder.plan.bindings.at[entry->key].expr = append_literal(&builder, &entry->value);
    if (sheet->omitted.count)
        omit_unused(&builder, sheet);
    *copy = builder.plan;
}
