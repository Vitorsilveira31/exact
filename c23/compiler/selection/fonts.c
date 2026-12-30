// engine/core-link/src/fonts.rs, predicates.rs and tier2.rs
#include "queries.h"

enum { GENERIC_STACKS = 8 };

bool select_fonts(const struct plan *plan) {
    return plan->faces.count || plan->families.count || plan->stacks.count > GENERIC_STACKS;
}

bool select_paragraphs(const struct plan *plan) {
    EACH (node, plan->nodes)
        if (node->parent.some && plan_node(plan, node->parent.value).node_type == GENERATED_NODE_TYPE_TEXT)
            return true;
    EACH (parent, sites_mount_parents(plan))
        if (plan_node(plan, *parent).node_type == GENERATED_NODE_TYPE_TEXT)
            return true;
    return false;
}

bool select_font_typography(const struct plan *plan) {
    if (select_fonts(plan) || select_paragraphs(plan))
        return true;
    EACH (binding, plan->bindings) {
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_FONT_FAMILY)
            || bindings_row_is_style(*binding, GENERATED_STYLE_ID_FONT_STYLE)
            || bindings_row_is_style(*binding, GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC)
            || bindings_row_is_style(*binding, GENERATED_STYLE_ID_LETTER_SPACING)
            || bindings_row_is_style(*binding, GENERATED_STYLE_ID_LINE_HEIGHT)
            || bindings_row_is_style(*binding, GENERATED_STYLE_ID_LINE_CLAMP)
            || bindings_row_is_style(*binding, GENERATED_STYLE_ID_WHITE_SPACE))
            return true;
    }
    return select_text_decoration(plan) || select_text_language(plan);
}

// An SVG subtree is laid out by the vector renderer. Cache ancestry even when
// the parent follows its child in the plan.
static bool vector_node(const struct plan *plan, uint32_t id, uint8_t *marks) {
    enum { OUTSIDE_SVG = 1, INSIDE_SVG = 2 };
    uint32_t root = id;
    while (!marks[root]) {
        struct nodes_row row = plan_node(plan, root);
        if (row.node_type == GENERATED_NODE_TYPE_SVG || !row.parent.some) {
            marks[root] = row.node_type == GENERATED_NODE_TYPE_SVG ? INSIDE_SVG : OUTSIDE_SVG;
            break;
        }
        root = row.parent.value;
    }
    while (!marks[id]) {
        marks[id] = marks[root];
        id = plan_node(plan, id).parent.value;
    }
    return marks[root] == INSIDE_SVG;
}

static bool tier2(const struct plan *plan, bool explain) {
    uint8_t *marks = nullptr;
    EACH (node, plan->nodes) {
        if (node->node_type == GENERATED_NODE_TYPE_SVG) {
            marks = allocate(plan->nodes.count);
            break;
        }
    }
    if (!marks && !explain)
        return tier2_needs_tier2_text(plan);
    struct slice_list sites = {};
    for (uint32_t i = 0; i < plan->nodes.count; ++i) {
        if (marks && vector_node(plan, i, marks))
            continue;
        EACH (promotion, tier2_promotions(plan, &plan->nodes.at[i])) {
            if (!explain)
                return true;
            PUSH(&sites, format("{} on plan node {} ({})", generated_style_id_name(promotion->first), i,
                                promotion->second));
        }
    }
    if (sites.count)
        print_error(format("exact-core-link: Tier-2 inline text promoted by {}\n", slice_join(sites, TEXT(", "))));
    return sites.count != 0;
}

bool select_tier2(const struct plan *plan) {
    return tier2(plan, false);
}

bool select_tier2_text(const struct plan *plan) {
    return tier2(plan, true);
}

static struct computed_declaration_option parse_size(void *context, const struct plan *plan,
                                                     struct bindings_row binding,
                                                     const struct plan_value *value) {
    const struct style_unit *styles = context;
    return styles->parse(plan, binding, value);
}

static bool named_size(const struct computed_declaration *value) {
    return value->kind == COMPUTED_DECLARATION_SET && value_style_value_named_font(value->set).some;
}

// engine/core-plan/src/translate.rs, names_text_style. Selection needs the
// complete named-style table before it decides whether to link those names.
static bool names_text_style(const struct plan *plan, struct bindings_row binding) {
    struct core_plan_links links = links_dynamic(METRICS_COLUMN_WEB);
    struct style_unit styles = *links.styles;
    styles.named = NAMED_STYLES;
    links.styles = &styles;
    struct code_scan scan = {};
    struct code_value value;
    struct expression_error error;
    if (code_scan_literal(&scan, plan_code_at(plan, binding.expr), &value, &error)) {
        struct support_lower rule = {.kind = SUPPORT_LOWER_STYLE, .style = STYLE_PROP_ID_FONT_SIZE};
        struct translate_binding_option bound = translate_binding(STYLED, plan, binding, rule, value, links);
        if (!bound.some)
            return false;
        if (bound.value.kind == TRANSLATE_BINDING_STYLE)
            return value_style_value_named_font(bound.value.style.value).some;
        return bound.value.kind == TRANSLATE_BINDING_LINKED
               && value_style_value_named_font(bound.value.linked.second).some;
    }
    struct alternatives_option forms =
        computed_alternatives(LINKS_GUARD_CALLS, plan, binding, parse_size, &styles);
    if (!forms.some)
        return false;
    EACH (number, forms.value.numbers)
        if (named_size(&number->value))
            return true;
    EACH (string, forms.value.strings)
        if (named_size(&string->value))
            return true;
    return false;
}

struct slice select_material_sp(const struct plan *plan) {
    EACH (binding, plan->bindings) {
        if (!bindings_row_is_style(*binding, GENERATED_STYLE_ID_FONT_SIZE) || !names_text_style(plan, *binding))
            continue;
        struct slice_list sizes = {};
        EACH (size, MATERIAL_SP)
            PUSH(&sizes, format("{}", *size));
        return slice_join(sizes, TEXT(","));
    }
    return TEXT("0");
}

// Preserve numeric plan order when stack ids reach two digits.
struct slice_option select_font_stacks(const struct plan *plan) {
    if (plan->stacks.count <= GENERIC_STACKS && !plan->families.count)
        return (struct slice_option){};
    struct builder out = {};
    put_text(&out, "{\"stacks\":{");
    bool stacks = false, faces = false;
    for (uint32_t i = GENERIC_STACKS; i < plan->stacks.count; ++i) {
        struct stack_members_range members = plan->stacks.at[i].members;
        bool first = true;
        for (uint32_t j = 0; j < members.len; ++j) {
            const struct stack_members_row *member = plan_stack_member(plan, members.start + j);
            struct slice name;
            if (member->kind == STACK_MEMBER_KIND_FAMILY)
                name = member->family.some ? plan_str(plan, plan_familie(plan, member->family.value)->name)
                                           : TEXT("");
            else
                name = stack_member_kind_name(member->kind);
            if (!name.length)
                continue;
            if (first) {
                put_format(&out, "{}\"{}\":[", stacks ? "," : "", i);
                stacks = true;
                first = false;
            } else
                put_byte(&out, ',');
            value_quote_json(name, &out);
        }
        if (!first)
            put_byte(&out, ']');
    }
    put_text(&out, "},\"faces\":{");
    EACH (family, plan->families) {
        struct slice name = plan_str(plan, family->name);
        if (!name.length)
            continue;
        bool first = true;
        for (uint32_t j = 0; j < family->faces.len; ++j) {
            const struct faces_row *face = plan_face(plan, family->faces.start + j);
            struct slice src = plan_str(plan, face->source);
            if (!src.length)
                continue;
            if (first) {
                if (faces)
                    put_byte(&out, ',');
                value_quote_json(name, &out);
                put_text(&out, ":[");
                faces = true;
                first = false;
            } else
                put_byte(&out, ',');
            put_text(&out, "{\"source\":");
            value_quote_json(src, &out);
            put_format(&out, ",\"weight\":{},\"weightMax\":{},\"italic\":{}}}", face->weight,
                       face->weight_max, face->italic);
        }
        if (!first)
            put_byte(&out, ']');
    }
    put_text(&out, "}}");
    return stacks || faces ? (struct slice_option){true, built(&out)} : (struct slice_option){};
}
