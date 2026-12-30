// contract/lower/src/anatomy.rs
#include "lower.h"

static const struct slice GROUPS_1[] = {TEXT("paint"), TEXT("text"), TEXT("shape"), TEXT("space"),
                                        TEXT("control")};
const struct slice_list GROUPS = {(void *)GROUPS_1, 5, 0};

static bool paint_row(enum generated_style_id id) {
    switch (id) {
    case GENERATED_STYLE_ID_BACKGROUND_COLOR:
    case GENERATED_STYLE_ID_BORDER_COLOR_TOP:
    case GENERATED_STYLE_ID_BORDER_COLOR_RIGHT:
    case GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_COLOR_LEFT:
    case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
    case GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT:
    case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_WIDTH_LEFT:
    case GENERATED_STYLE_ID_BOX_SHADOW:
    case GENERATED_STYLE_ID_OPACITY:
    case GENERATED_STYLE_ID_TINT_COLOR:
    case GENERATED_STYLE_ID_PRESS_SCALE:
        return true;
    default:
        return false;
    }
}

static bool text_row(enum generated_style_id id) {
    switch (id) {
    case GENERATED_STYLE_ID_TEXT_COLOR:
    case GENERATED_STYLE_ID_FONT_FAMILY:
    case GENERATED_STYLE_ID_FONT_SIZE:
    case GENERATED_STYLE_ID_FONT_WEIGHT:
    case GENERATED_STYLE_ID_FONT_STYLE:
    case GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC:
    case GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES:
    case GENERATED_STYLE_ID_FONT_FEATURE_SETTINGS:
    case GENERATED_STYLE_ID_LINE_HEIGHT:
    case GENERATED_STYLE_ID_LETTER_SPACING:
    case GENERATED_STYLE_ID_TEXT_ALIGN:
    case GENERATED_STYLE_ID_TEXT_TRANSFORM:
    case GENERATED_STYLE_ID_TEXT_DECORATION_LINE:
    case GENERATED_STYLE_ID_WHITE_SPACE:
        return true;
    default:
        return false;
    }
}

static bool shape_row(enum generated_style_id id) {
    switch (id) {
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT:
        return true;
    default:
        return false;
    }
}

static bool space_row(enum generated_style_id id) {
    switch (id) {
    case GENERATED_STYLE_ID_PADDING_TOP:
    case GENERATED_STYLE_ID_PADDING_RIGHT:
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_PADDING_LEFT:
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
    case GENERATED_STYLE_ID_PADDING_INLINE_END:
    case GENERATED_STYLE_ID_ROW_GAP:
    case GENERATED_STYLE_ID_COLUMN_GAP:
    case GENERATED_STYLE_ID_ALIGN_ITEMS:
    case GENERATED_STYLE_ID_JUSTIFY_CONTENT:
        return true;
    default:
        return false;
    }
}

static bool style_ids_has(struct generated_style_id_list list, enum generated_style_id id) {
    EACH (x, list)
        if (*x == id)
            return true;
    return false;
}

// anatomy.rs:27-85
bool anatomy_holds(struct slice group, enum generated_style_id id) {
    if (slice_is(group, "paint"))
        return paint_row(id);
    if (slice_is(group, "text"))
        return text_row(id);
    if (slice_is(group, "shape"))
        return shape_row(id);
    if (slice_is(group, "space"))
        return space_row(id);
    return false;
}

// anatomy.rs:90-92
bool anatomy_control_rows(bool button, enum generated_style_id id) {
    return id == GENERATED_STYLE_ID_ACCENT_COLOR || (button && native_rows_native_row(id));
}

// anatomy.rs:99-105
bool anatomy_native(struct slice tag, struct ast_attr_ref_list rows, bool control) {
    if (slice_in(tag, "input", "textarea", "select", "progress"))
        return true;
    if (!slice_is(tag, "button"))
        return false;
    if (control)
        return true;
    struct slice_option appearance = anatomy_appearance(rows);
    return appearance.some && slice_is(appearance.value, "auto");
}

// anatomy.rs:111-126
struct ast_attr_ref_list anatomy_surviving(struct ast_attr_list class, struct ast_attr_list own) {
    struct ast_attr_ref_list out = {};
    EACH (a, class) {
        struct generated_style_id_list ids = anatomy_rows_of(a);
        struct slice_option layer = state_layer(a->name);
        struct generated_style_id_list set = {};
        EACH (o, own)
            if (slice_option_equal(state_layer(o->name), layer))
                EXTEND(&set, anatomy_rows_of(o));
        bool by_name = false;
        EACH (o, own)
            by_name |= slice_equal(o->name, a->name);
        bool covered = ids.count > 0;
        EACH (id, ids)
            covered &= style_ids_has(set, *id);
        if (!(by_name || covered))
            PUSH(&out, a);
    }
    return out;
}

// anatomy.rs:129-137
struct slice_option anatomy_appearance(struct ast_attr_ref_list rows) {
    EACH_BACK (a, rows)
        if (slice_is((*a)->name, "appearance")) {
            if ((*a)->value.kind == EXPR_STR)
                return (struct slice_option){true, (*a)->value.str.text};
            return (struct slice_option){};
        }
    return (struct slice_option){};
}

// anatomy.rs:140-145
bool anatomy_word(struct slice name) {
    if (!name.length || !(name.at[0] >= 'a' && name.at[0] <= 'z'))
        return false;
    for (uint32_t i = 0; i < name.length; i++) {
        char c = name.at[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'))
            return false;
    }
    return true;
}

// anatomy.rs:149-160
struct slice_ast_attr_list_ast_node_list_triple_option anatomy_element(struct ast_node_list nodes,
                                                                       struct syntax_span span) {
    EACH (node, ast_node_walk(nodes)) {
        const struct ast_node *n = *node;
        if (n->kind == AST_NODE_ELEMENT && syntax_span_equal(n->element.span, span))
            return (struct slice_ast_attr_list_ast_node_list_triple_option){
                true, {n->element.tag, n->element.attrs, n->element.children}};
    }
    return (struct slice_ast_attr_list_ast_node_list_triple_option){};
}

// anatomy.rs:164-169
void anatomy_element_spans(struct ast_node_list nodes, struct syntax_span_list *out) {
    EACH (node, ast_node_walk(nodes))
        if ((*node)->kind == AST_NODE_ELEMENT)
            PUSH(out, (*node)->element.span);
}

// anatomy.rs:172-186
struct slice_syntax_span_pair_list anatomy_classes(struct ast_attr_list attrs) {
    struct slice_syntax_span_pair_list out = {};
    EACH (a, attrs)
        if (slice_is(a->name, "class")) {
            out = class_style_names(&a->value);
            break;
        }
    // A style several arms name is one.
    struct slice_list seen = {};
    uint32_t kept = 0;
    for (uint32_t i = 0; i < out.count; i++) {
        struct slice name = out.at[i].first;
        if (slice_list_has(seen, name))
            continue;
        PUSH(&seen, name);
        out.at[kept++] = out.at[i];
    }
    out.count = kept;
    return out;
}

// anatomy.rs:190-196
struct generated_style_id_list anatomy_rows_of(const struct ast_attr *a) {
    struct slice row = a->name;
    struct slice_slice_pair_option state = state_of(a->name);
    if (state.some)
        row = state.value.second;
    struct ast_attr copy = ast_attr_clone(a);
    copy.name = row;
    return valued_rows(&copy);
}

// anatomy.rs:199-300
struct lower_error_list anatomy_check(const struct ast_component *c, const struct ast_file *file) {
    struct lower_error_list out = {};
    const struct anatomy *anatomy = &c->anatomy;
    EACH (p, anatomy->parts) {
        if (!anatomy_word(p->name))
            PUSH(&out, {TEXT("lower-anatomy-part"),
                        format("part `{}` of `{}`: a part's name is a lower-case word (`surface`, `header`)",
                               p->name, c->name),
                        p->span});
        EACH (g, p->groups) {
            if (!slice_list_has(GROUPS, g->first))
                PUSH(&out, {TEXT("lower-anatomy-group"),
                            format("part `{}` of `{}`: `{}` is no row group ({})", p->name, c->name, g->first,
                                   slice_join(GROUPS, TEXT(", "))),
                            g->second});
        }
        bool named = false;
        EACH (m, anatomy->marks)
            named |= slice_equal(m->part, p->name);
        if (!named)
            PUSH(&out, {TEXT("lower-anatomy-part"),
                        format("part `{}` of `{}` names no node: write `{}` on a node of its view", p->name,
                               c->name, anatomy_written(p->name)),
                        p->span});
    }
    for (uint32_t i = 0; i < anatomy->marks.count; i++) {
        const struct mark *m = &anatomy->marks.at[i];
        if (!m->part.length) {
            PUSH(&out, {TEXT("lower-anatomy-part"),
                        format("a part of `{}` is named by a non-empty string literal (`{}`)", c->name,
                               anatomy_written(TEXT("surface"))),
                        m->span});
            continue;
        }
        if (!m->own) {
            PUSH(&out,
                 {TEXT("lower-anatomy-part"),
                  format(
                      "`{}` is on a node of a used component's slot fill, not of `{}`'s own view: a part is "
                      "the component's own node",
                      anatomy_written(m->part), c->name),
                  m->span});
            continue;
        }
        // One node, one part: D5's selection names the part a node is.
        const struct mark *first = nullptr;
        for (uint32_t j = 0; j < i && !first; j++) {
            const struct mark *f = &anatomy->marks.at[j];
            if (syntax_span_equal(f->node, m->node) && !slice_equal(f->part, m->part) && f->part.length)
                first = f;
        }
        if (first) {
            PUSH(&out, {TEXT("lower-anatomy-part"),
                        format("one node of `{}` is named both part `{}` and part `{}`: a node is one part",
                               c->name, first->part, m->part),
                        m->span});
            continue;
        }
        for (uint32_t j = 0; j < i && !first; j++) {
            const struct mark *f = &anatomy->marks.at[j];
            if (slice_equal(f->part, m->part) && f->own)
                first = f;
        }
        if (first) {
            PUSH(&out, {TEXT("lower-anatomy-part"),
                        format("two nodes of `{}` are part `{}` (the first at line {}): a part is one node",
                               c->name, m->part, first->span.line),
                        m->span});
            continue;
        }
        const struct part_decl *decl = nullptr;
        EACH (p, anatomy->parts)
            if (slice_equal(p->name, m->part)) {
                decl = p;
                break;
            }
        if (!decl) {
            PUSH(&out, {TEXT("lower-anatomy-part"),
                        format("`{}`: `{}` declares no part `{}` (its `{}`: {})", anatomy_written(m->part),
                               c->name, m->part, ANATOMY_SECTION, anatomy_names(anatomy->parts)),
                        m->span});
            continue;
        }
        EXTEND(&out, anatomy_rows(c, file, decl, m));
    }
    return out;
}

// anatomy.rs:302-311
struct slice anatomy_names(struct part_decl_list parts) {
    if (!parts.count)
        return TEXT("none");
    struct builder b = {};
    EACH (p, parts) {
        if (p != parts.at)
            put(&b, TEXT(", "));
        put_format(&b, "`{}`", p->name);
    }
    return built(&b);
}
