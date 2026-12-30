// contract/lower/src/warnings/width.rs
#include "../lower.h"

static bool width_inset_written(struct attr_slice rows);

// width.rs:30-40
struct width_style_index width_style_index_new(struct style_decl_list styles) {
    struct width_style_index index = {.kind = WIDTH_STYLE_INDEX_SLICE, .slice = styles};
    if (styles.count < 8)
        return index;
    struct width_style_index map = {.kind = WIDTH_STYLE_INDEX_MAP};
    EACH (style, styles) {
        // The first declaration of a name wins.
        bool fresh = false;
        struct ast_attr_list *attrs = slice_ast_attr_list_map_entry(&map.map, style->name, &fresh);
        if (fresh)
            *attrs = style->attrs;
    }
    return map;
}

// width.rs:43-51
struct ast_attr_list_option width_style_index_get(const struct width_style_index *self, struct slice name) {
    if (self->kind == WIDTH_STYLE_INDEX_SLICE) {
        EACH (style, self->slice)
            if (slice_equal(style->name, name))
                return (struct ast_attr_list_option){true, style->attrs};
        return (struct ast_attr_list_option){};
    }
    const struct ast_attr_list *attrs = slice_ast_attr_list_map_get(self->map, name);
    if (!attrs)
        return (struct ast_attr_list_option){};
    return (struct ast_attr_list_option){true, *attrs};
}

// width.rs:64-69
const struct ast_attr *attr_slice_find_last(struct attr_slice self,
                                            bool (*matches)(void *context, const struct ast_attr *),
                                            void *context) {
    if (self.kind == ATTR_SLICE_DIRECT) {
        EACH_BACK (a, self.direct)
            if (matches(context, a))
                return a;
        return nullptr;
    }
    EACH_BACK (r, self.refs)
        if (matches(context, *r))
            return *r;
    return nullptr;
}

// width.rs:71-73
static bool attr_named(void *context, const struct ast_attr *a) {
    return slice_equal(a->name, *(const struct slice *)context);
}

const struct ast_attr *attr_slice_last(struct attr_slice self, struct slice name) {
    return attr_slice_find_last(self, attr_named, &name);
}

// width.rs:76-81
void attr_slice_for_each(struct attr_slice self, void (*f)(void *context, const struct ast_attr *),
                         void *context) {
    if (self.kind == ATTR_SLICE_DIRECT) {
        EACH (a, self.direct)
            f(context, a);
        return;
    }
    EACH (r, self.refs)
        f(context, *r);
}

// width.rs:92-97
struct attr_slice resolved_attrs_as_slice(const struct resolved_attrs *self) {
    if (self->kind == RESOLVED_ATTRS_PLAIN)
        return (struct attr_slice){ATTR_SLICE_DIRECT, .direct = self->plain};
    return (struct attr_slice){ATTR_SLICE_REFS, .refs = self->merged};
}

// width.rs:100-113
struct resolved_attrs_option width_resolve_attrs(struct ast_attr_list attrs,
                                                 const struct width_style_index *styles) {
    bool has_class = false;
    EACH (a, attrs)
        if (slice_is(a->name, "class")) {
            has_class = true;
            break;
        }
    if (!has_class)
        return (struct resolved_attrs_option){true, {RESOLVED_ATTRS_PLAIN, .plain = attrs}};
    struct ast_attr_ref_list all = {};
    EACH (class, attrs) {
        if (!slice_is(class->name, "class"))
            continue;
        if (class->value.kind != EXPR_IDENT)
            return (struct resolved_attrs_option){};
        struct ast_attr_list_option rows = width_style_index_get(styles, class->value.ident.name);
        if (!rows.some)
            return (struct resolved_attrs_option){};
        EACH (row, rows.value)
            PUSH(&all, row);
    }
    EACH (a, attrs)
        if (!slice_is(a->name, "class"))
            PUSH(&all, a);
    return (struct resolved_attrs_option){true, {RESOLVED_ATTRS_MERGED, .merged = all}};
}

// width.rs:128-130
bool width_container(struct slice tag) {
    return slice_list_has(WARNINGS_BOXES, tag) || slice_in(tag, "scroll", "form");
}

// width.rs:135-140
struct ast_attr_ref_list_option width_rows(struct ast_attr_list attrs, struct style_decl_list styles) {
    struct width_style_index index = {.kind = WIDTH_STYLE_INDEX_SLICE, .slice = styles};
    struct resolved_attrs_option resolved = width_resolve_attrs(attrs, &index);
    if (!resolved.some)
        return (struct ast_attr_ref_list_option){};
    if (resolved.value.kind == RESOLVED_ATTRS_MERGED)
        return (struct ast_attr_ref_list_option){true, resolved.value.merged};
    struct ast_attr_ref_list plain = {};
    EACH (a, attrs)
        PUSH(&plain, a);
    return (struct ast_attr_ref_list_option){true, plain};
}

// width.rs:143-145
const struct ast_attr *width_last(struct ast_attr_ref_list rows, struct slice name) {
    EACH_BACK (row, rows)
        if (slice_equal((*row)->name, name))
            return *row;
    return nullptr;
}

// The text of the row `name`: false when a row writes it as something this does not read.
static bool width_text_row(struct attr_slice rows, struct slice name, struct slice_option *value) {
    const struct ast_attr *row = attr_slice_last(rows, name);
    *value = (struct slice_option){};
    if (!row)
        return true;
    if (row->value.kind != EXPR_STR)
        return false;
    *value = (struct slice_option){true, row->value.str.text};
    return true;
}

// width.rs:150-181
enum width_parent width_parent_of(struct slice tag, struct attr_slice rows, bool in_list) {
    if (!width_container(tag) || (slice_is(tag, "section") && in_list))
        return WIDTH_PARENT_OTHER;
    struct slice_option display = {}, direction = {};
    if (!width_text_row(rows, TEXT("display"), &display)
        || !width_text_row(rows, TEXT("flex-direction"), &direction))
        return WIDTH_PARENT_OTHER;
    bool column = direction.some ? slice_starts(direction.value, TEXT("column")) : slice_is(tag, "column");
    if (!display.some) {
        if (slice_in(tag, "row", "column"))
            return column ? WIDTH_PARENT_COLUMN : WIDTH_PARENT_OTHER;
        return WIDTH_PARENT_BLOCK;
    }
    if (slice_in(display.value, "block", "flow-root"))
        return WIDTH_PARENT_BLOCK;
    if (column && slice_in(display.value, "flex", "inline-flex"))
        return WIDTH_PARENT_COLUMN;
    return WIDTH_PARENT_OTHER;
}

// width.rs:196-208
enum is width_length(struct slice token) {
    struct slice digits = token;
    struct slice rest = {};
    if (slice_strip_suffix(token, TEXT("px"), &rest) || slice_strip_suffix(token, TEXT("rem"), &rest)
        || slice_strip_suffix(token, TEXT("em"), &rest) || slice_strip_suffix(token, TEXT("%"), &rest))
        digits = rest;
    double n = 0;
    if (!slice_f64(digits, &n))
        return IS_UNKNOWN;
    return n > 0.0 ? IS_SOME : IS_NOTHING;
}

// width.rs:212-236
enum is width_border(struct slice value) {
    struct slice_list words = slice_split_whitespace(slice_ascii_lower(value));
    if (!words.count)
        return IS_NOTHING;
    bool styled = false;
    for (uint32_t i = 0; i < words.count; i++) {
        if (slice_in(words.at[i], "none", "hidden"))
            return IS_NOTHING;
        if (slice_in(words.at[i], "solid", "dashed", "dotted", "double", "groove", "ridge"))
            styled = true;
    }
    enum is first = width_length(words.at[0]);
    if (first == IS_SOME && styled)
        return IS_SOME;
    if (first == IS_NOTHING)
        return IS_NOTHING;
    return styled ? IS_UNKNOWN : IS_NOTHING;
}

// One written row's effect on the four sides (left padding, right padding, left border, right border).
static void width_inset_row(void *context, const struct ast_attr *a) {
    enum is *sides = context;
    if (!a->written)
        return;
    struct slice name = a->name;
    if (!slice_in(name, "padding", "padding-inline", "padding-left", "padding-inline-start", "padding-right",
                  "padding-inline-end", "border", "border-inline", "border-left", "border-right"))
        return;
    if (a->value.kind == EXPR_NUMBER) {
        enum is side = a->value.number.value > 0.0 ? IS_SOME : IS_NOTHING;
        if (slice_in(name, "padding", "padding-inline"))
            sides[0] = sides[1] = side;
        else if (slice_in(name, "padding-left", "padding-inline-start"))
            sides[0] = side;
        else if (slice_in(name, "padding-right", "padding-inline-end"))
            sides[1] = side;
        return;
    }
    if (a->value.kind == EXPR_STR) {
        struct slice v = a->value.str.text;
        if (slice_in(name, "border", "border-inline")) {
            sides[2] = sides[3] = width_border(v);
            return;
        }
        if (slice_is(name, "border-left")) {
            sides[2] = width_border(v);
            return;
        }
        if (slice_is(name, "border-right")) {
            sides[3] = width_border(v);
            return;
        }
        struct slice_list parts = slice_split_whitespace(v);
        struct slice toks[4] = {};
        for (uint32_t i = 0; i < parts.count && i < 4; i++)
            toks[i] = parts.at[i];
        uint32_t count = parts.count;
        if (slice_is(name, "padding")) {
            if (count == 1)
                sides[0] = sides[1] = width_length(toks[0]);
            else if (count == 2 || count == 3)
                sides[0] = sides[1] = width_length(toks[1]);
            else if (count == 4) {
                sides[1] = width_length(toks[1]);
                sides[0] = width_length(toks[3]);
            } else
                sides[0] = sides[1] = IS_UNKNOWN;
        } else if (slice_is(name, "padding-inline")) {
            if (count == 1)
                sides[0] = sides[1] = width_length(toks[0]);
            else if (count == 2) {
                sides[0] = width_length(toks[0]);
                sides[1] = width_length(toks[1]);
            }
        } else if (count == 1 && slice_in(name, "padding-left", "padding-inline-start"))
            sides[0] = width_length(toks[0]);
        else if (count == 1 && slice_in(name, "padding-right", "padding-inline-end"))
            sides[1] = width_length(toks[0]);
        return;
    }
    // A computed value: unknown for every side the row names.
    if (slice_in(name, "padding", "padding-inline"))
        sides[0] = sides[1] = IS_UNKNOWN;
    else if (slice_in(name, "padding-left", "padding-inline-start"))
        sides[0] = IS_UNKNOWN;
    else if (slice_in(name, "padding-right", "padding-inline-end"))
        sides[1] = IS_UNKNOWN;
    else if (slice_in(name, "border", "border-inline"))
        sides[2] = sides[3] = IS_UNKNOWN;
    else if (slice_is(name, "border-left"))
        sides[2] = IS_UNKNOWN;
    else if (slice_is(name, "border-right"))
        sides[3] = IS_UNKNOWN;
}

// width.rs:242-329
// Whether the written rows have a horizontal padding or border that is certainly more than
// nothing, in the order they are written: a later `padding-left=0` takes back an earlier
// `padding=24`. A side written with a value this does not read stays unknown, which is not
// certain.
static bool width_inset_written(struct attr_slice rows) {
    // Left padding, right padding, left border, right border.
    enum is sides[4] = {};
    attr_slice_for_each(rows, width_inset_row, sides);
    for (uint32_t i = 0; i < 4; i++)
        if (sides[i] == IS_SOME)
            return true;
    return false;
}

// width.rs:332-335
void width_padding(struct ast_node_list view, const struct width_style_index *styles,
                   struct lower_error_list *out) {
    struct u32_u32_u32_u32_tuple_set seen = {};
    width_walk(view, WIDTH_PARENT_BLOCK, false, styles, &seen, out);
}

// width.rs:337-384
void width_walk(struct ast_node_list nodes, enum width_parent parent, bool in_list,
                const struct width_style_index *styles, struct u32_u32_u32_u32_tuple_set *seen,
                struct lower_error_list *out) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            struct resolved_attrs_option resolved = width_resolve_attrs(node->element.attrs, styles);
            if (!resolved.some) {
                width_walk(node->element.children, WIDTH_PARENT_OTHER, in_list, styles, seen, out);
                continue;
            }
            struct attr_slice all = resolved_attrs_as_slice(&resolved.value);
            struct slice tag = node->element.tag;
            bool sized;
            if (slice_is(tag, "button"))
                sized = width_drawn(all);
            else if (slice_is(tag, "link"))
                sized = parent == WIDTH_PARENT_COLUMN;
            else
                sized = width_container(tag);
            if (parent != WIDTH_PARENT_OTHER && sized && width_wide(all))
                width_flag(node->element.span, seen, out);
            width_walk(node->element.children, width_parent_of(tag, all, in_list),
                       in_list || slice_is(tag, "list"), styles, seen, out);
            continue;
        }
        if (node->kind == AST_NODE_USE) {
            width_walk(node->use.children, WIDTH_PARENT_OTHER, in_list, styles, seen, out);
            continue;
        }
        EACH (list, ast_node_child_lists(node))
            width_walk(*list, parent, in_list, styles, seen, out);
    }
}

// Whether the row names a style row that disables the native appearance.
static bool disables_row(void *context, const struct ast_attr *a) {
    (void)context;
    EACH (id, valued_rows(a))
        if (fields_disables(*id))
            return true;
    return false;
}

// width.rs:388-400
bool width_drawn(struct attr_slice rows) {
    const struct ast_attr *appearance = attr_slice_last(rows, TEXT("appearance"));
    if (appearance) {
        if (appearance->value.kind == EXPR_STR)
            return slice_is(appearance->value.str.text, "none");
        return false;
    }
    return attr_slice_find_last(rows, disables_row, nullptr) != nullptr;
}

// The last written `width` row.
static bool written_width(void *context, const struct ast_attr *a) {
    (void)context;
    return a->written && slice_is(a->name, "width");
}

// width.rs:406-425
bool width_wide(struct attr_slice rows) {
    const struct ast_attr *width = attr_slice_find_last(rows, written_width, nullptr);
    bool full = false;
    if (width && width->value.kind == EXPR_STR) {
        struct slice number = {};
        double n = 0;
        full = slice_strip_suffix(slice_trim(width->value.str.text), TEXT("%"), &number)
               && slice_f64(slice_trim(number), &n) && n == 100.0;
    }
    if (!full || attr_slice_last(rows, TEXT("box-sizing")) != nullptr)
        return false;
    const struct ast_attr *position = attr_slice_last(rows, TEXT("position"));
    bool flowing = true;
    if (position)
        flowing =
            position->value.kind == EXPR_STR && slice_in(position->value.str.text, "static", "relative");
    // A `box-sizing` written either way is the author's own word; a box
    // placed out of the flow is not of its parent's content.
    return flowing && width_shown(rows) && width_inset_written(rows);
}

// width.rs:428-433
// `display="none"` shows nothing to overflow.
bool width_shown(struct attr_slice rows) {
    const struct ast_attr *display = attr_slice_last(rows, TEXT("display"));
    return !(display && display->value.kind == EXPR_STR && slice_is(display->value.str.text, "none"));
}

// width.rs:435-445
void width_flag(struct syntax_span span, struct u32_u32_u32_u32_tuple_set *seen,
                struct lower_error_list *out) {
    // A component used twice is inlined twice: one line for its source.
    struct u32_u32_u32_u32_tuple key = {span.source_id, span.line, span.col, span.end_col};
    if (!u32_u32_u32_u32_tuple_set_add(seen, key))
        return;
    struct lower_error error = {
        TEXT("lower-width-padding"),
        TEXT("`width=\"100%\"` with padding is wider than its parent by the padding (the width is of the "
             "content, "
             "as in CSS's `content-box`), so it runs past its parent and, on a phone, past the screen's "
             "right side: "
             "drop the width (a block or a stretched flex item fills its parent; give a `flex=1` field "
             "`min-width=0`) or say `box-sizing=\"border-box\"`"),
        span,
    };
    PUSH(out, error);
}

// width.rs:448-463
void width_text_px_width(struct ast_node_list view, const struct width_style_index *styles,
                         struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map lowered,
                         struct lower_error_list *out) {
    struct u32_u32_u32_u32_tuple_set seen = {};
    (void)width_text_widths(view, (struct bool_option){true, true}, (struct text_context){}, styles, lowered,
                            &seen, out);
}
