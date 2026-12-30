// contract/lower/src/controls/face.rs
#include "../lower.h"

static bool face_symbol_source(const struct expr *source);
static bool face_fixed_symbol(const struct ast_node *node);

// face.rs:5-13
static bool face_symbol_source(const struct expr *source) {
    if (source->kind == EXPR_TEMPLATE) {
        struct template_part_list parts = source->template.parts;
        return parts.count && parts.at[0].kind == TEMPLATE_PART_TEXT
               && slice_starts(parts.at[0].text, TEXT("symbol:"));
    }
    struct slice_list_option sources = native_rows_literals(source);
    if (!sources.some)
        return false;
    EACH (text, sources.value)
        if (!slice_starts(*text, TEXT("symbol:")))
            return false;
    return true;
}

// face.rs:19-28
bool face_is_badge(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    if (slice_in(node->element.tag, "text", "image", "button", "link", "input", "select", "textarea"))
        return false;
    struct ast_node_list children = node->element.children;
    if (children.count != 1 || children.at[0].kind != AST_NODE_ELEMENT)
        return false;
    return slice_is(children.at[0].element.tag, "text") && !children.at[0].element.children.count;
}

// face.rs:31-43
size_t face_badges(struct ast_node_list nodes) {
    size_t total = 0;
    EACH (node, nodes) {
        if (node->kind == AST_NODE_WHEN) {
            size_t then = face_badges(node->when.then), otherwise = face_badges(node->when.otherwise);
            total += then > otherwise ? then : otherwise;
        } else if (node->kind == AST_NODE_MATCH) {
            size_t some = face_badges(node->match.some.second), none = face_badges(node->match.none);
            total += some > none ? some : none;
        } else {
            total += face_is_badge(node);
        }
    }
    return total;
}

// face.rs:46-49
// Whether a child of a button is a symbol that stands beside every title.
static bool face_fixed_symbol(const struct ast_node *node) {
    return node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "image")
           && node->element.positional.count == 1 && node->element.positional.at[0].kind == EXPR_STR;
}

static bool face_is_image(const struct ast_node *node) {
    return node->kind == AST_NODE_ELEMENT && slice_is(node->element.tag, "image");
}

static bool face_is_match(const struct ast_node *node) {
    return node->kind == AST_NODE_MATCH || node->kind == AST_NODE_MATCH_ARMS;
}

// Whether a caption of `children`, or a node under one, is picked by `wanted`.
static bool face_holds(struct ast_node_list children, bool (*wanted)(const struct ast_node *)) {
    EACH (child, children) {
        if (face_fixed_symbol(child))
            continue;
        struct ast_node_ref_list walked = ast_node_walk((struct ast_node_list){child, 1, 0});
        EACH (node, walked)
            if (wanted(*node))
                return true;
    }
    return false;
}

// face.rs:53-74
struct slice_option face_sizing_titles_edit(struct ast_node_list children, struct u8_u8_pair_list faces) {
    bool one_text = true;
    EACH (face, faces)
        if (face->first != 1)
            one_text = false;
    bool plain = true;
    EACH (child, children)
        if (!face_fixed_symbol(child) && !buttons_plain_caption(child))
            plain = false;
    if (one_text && plain)
        return (struct slice_option){};
    if (face_holds(children, face_is_image))
        return (struct slice_option){true,
                                     TEXT("`-exact-sizing-titles` needs one symbol that stays the same for "
                                          "every title: write one `image`, outside every `if` and `match`, "
                                          "with one literal source")};
    if (face_holds(children, face_is_match))
        return (struct slice_option){true,
                                     TEXT("`-exact-sizing-titles` needs the `match` inside the title: write "
                                          "one `text` that takes its value, such as `text (match name { case "
                                          "some(n) => n, case none => \"Show\" })`")};
    return (struct slice_option){
        true, TEXT("`-exact-sizing-titles` needs one title: write one `text` that is never "
                   "empty, itself or in an `if`, and beside it nothing but a symbol")};
}

// Adds `pair` to `list` unless the list has it.
static void face_push_new(struct u8_u8_pair_list *list, struct u8_u8_pair pair) {
    EACH (p, *list)
        if (p->first == pair.first && p->second == pair.second)
            return;
    PUSH(list, pair);
}

// The faces that show `faces` and `more` together: at most three texts and two images.
static struct u8_u8_pair_list face_add(struct u8_u8_pair_list faces, struct u8_u8_pair_list more) {
    struct u8_u8_pair_list out = {};
    EACH (f, faces)
        EACH (m, more) {
            unsigned texts = f->first + m->first, images = f->second + m->second;
            struct u8_u8_pair sum = {(uint8_t)(texts < 3 ? texts : 3), (uint8_t)(images < 2 ? images : 2)};
            face_push_new(&out, sum);
        }
    return out;
}

// Whether a native button's `text` or `image` takes the style row `id`.
static bool face_style_allowed(struct slice tag, enum generated_style_id id) {
    if (slice_is(tag, "text"))
        return id == GENERATED_STYLE_ID_FONT_SIZE || id == GENERATED_STYLE_ID_FONT_WEIGHT
               || id == GENERATED_STYLE_ID_TEXT_COLOR || id == GENERATED_STYLE_ID_WHITE_SPACE
               || id == GENERATED_STYLE_ID_LINE_CLAMP || id == GENERATED_STYLE_ID_TEXT_ALIGN;
    return id == GENERATED_STYLE_ID_TINT_COLOR || id == GENERATED_STYLE_ID_FONT_SIZE
           || id == GENERATED_STYLE_ID_FONT_WEIGHT || id == GENERATED_STYLE_ID_SYMBOL_RENDERING
           || id == GENERATED_STYLE_ID_SYMBOL_PALETTE;
}

// The message for an attribute that a native button's `text` or `image` cannot take.
// LLP 1116.018: each edit keeps what the attribute was for.
static struct slice face_refusal(struct slice tag, struct expr_list positional, const struct ast_attr *a) {
    bool symbol = positional.count && face_symbol_source(positional.at);
    bool size = slice_in(a->name, "width", "height");
    if (slice_is(tag, "text") && slice_in(a->name, "line-clamp", "numberOfLines"))
        return TEXT(
            "a native button supports `line-clamp` of 1 (single-line truncation), not multi-line clamping; "
            "write a custom `button` for multi-line clamping");
    if (slice_is(tag, "image") && size && !symbol)
        return format(
            "a raster face needs `button appearance=\"none\"`; put `{}` on its image there to size the "
            "picture's box",
            a->name);
    if (slice_is(tag, "image") && size)
        return format(
            "write `font-size=…` for the symbol's size in a native button, not `{}`: there a symbol's "
            "`font-size` is its point size and `width` would size a box; a box of that size is a custom "
            "`button`",
            a->name);
    if (slice_is(a->name, "role") || slice_starts(a->name, TEXT("aria-")))
        return format(
            "put the `{}` on a node beside the button: a button's content is presentational (WAI-ARIA "
            "1.2, a button's children are presentational), so it is not announced inside it; name the "
            "button with `aria-label` if its words differ",
            a->name);
    if (slice_is(tag, "image") && slice_is(a->name, "color") && symbol)
        return TEXT(
            "a native button's symbol is coloured with `-exact-tint-color`, not `color`; a floating round "
            "control is `buttonStyle=\"glass\"` (or `\"prominent-glass\"`), still the platform's button");
    return format("a native button's `{}` takes no `{}`; write a custom `button` for other face rows", tag,
                  a->name);
}

// Whether a symbol source text names a symbol: a role, an icon token, an icon name or an SF Symbol name.
static bool face_symbol_token(struct lower_lowerer *lower, struct slice s) {
    struct slice r = {};
    if (!slice_strip_prefix(s, TEXT("symbol:"), &r))
        return false;
    struct slice name = {};
    if (slice_strip_prefix(r, TEXT("sf/"), &name))
        return name.length > 0;
    return generated_symbol_role(r).some || slice_starts(r, TEXT("icon|")) || icons_named(&lower->cx, r).some;
}

// The faces of one `text` or `image` of a native button, added to `here`.
static bool face_element(struct lower_lowerer *lower, const struct ast_node *node,
                         struct u8_u8_pair_list *here, struct lower_error *error) {
    const struct slice tag = node->element.tag;
    const struct expr_list positional = node->element.positional;
    const struct syntax_span span = node->element.span;
    if (!slice_in(tag, "text", "image"))
        return error_err(
            TEXT("lower-button-style-attr"),
            format("a native button shows `text`s and one `image`, not a `{}`; write a custom `button` "
                   "for other children",
                   tag),
            span, error);
    struct ast_attr_list_option omitted = lower_lowerer_without_inherited(lower, node->element.attrs);
    struct ast_attr_list attrs = omitted.some ? omitted.value : node->element.attrs;
    struct slice_ast_attr_list_pair_option rows = {};
    if (!lower_lowerer_class_rows(lower, attrs, &rows, error))
        return false;
    struct ast_attr_list all = {};
    if (rows.some)
        EXTEND(&all, rows.value.second);
    EXTEND(&all, attrs);
    EACH (a, all) {
        if (slice_in(a->name, "class", "testId"))
            continue;
        bool allowed = false;
        struct attr_target_option target = tags_attr(a->name);
        if (target.some && target.value.kind == ATTR_TARGET_STYLES) {
            allowed = true;
            EACH (id, target.value.styles)
                if (!face_style_allowed(tag, *id))
                    allowed = false;
        }
        bool bad_clamp = slice_is(tag, "text") && slice_in(a->name, "line-clamp", "numberOfLines")
                         && !native_rows_button_line_clamp_ok(&a->value);
        if (!allowed || bad_clamp)
            return error_err(TEXT("lower-button-style-attr"), face_refusal(tag, positional, a), a->span,
                             error);
    }
    if (node->element.children.count)
        return error_err(
            TEXT("lower-button-style-attr"),
            format("a native button's `{}` has no children; write a custom `button` for inner layout", tag),
            span, error);
    if (slice_is(tag, "text")) {
        // A blank title shows nothing: it is no title.
        if (!positional.count)
            return error_err(TEXT("lower-button-content"),
                             TEXT("a native button's `text` is its title: give it one"), span, error);
        const struct expr *e = &positional.at[0];
        if (native_rows_always_empty(e))
            return error_err(TEXT("lower-button-content"),
                             TEXT("a native button's `text` is its title: this one is always empty"), span,
                             error);
        PUSH(here, ((struct u8_u8_pair){1, 0}));
        if (native_rows_may_be_empty(e))
            PUSH(here, ((struct u8_u8_pair){0, 0}));
        return true;
    }
    if (slice_is(tag, "image")) {
        // A role from the table or an SF Symbol's name (LLP 1035.004.000), a choice between them, or a
        // source computed at runtime that starts `symbol:`. An icon token too, by name or its form (LLP 1121 D10).
        if (!(positional.count && face_symbol_source(&positional.at[0])))
            return error_err(
                TEXT("lower-button-content"),
                TEXT("a native button needs an image with a provable `symbol:` prefix: raster faces are "
                     "not painted by every graphical host; write `button appearance=\"none\"` for a "
                     "raster face"),
                span, error);
        bool ok = false;
        if (positional.count && positional.at[0].kind == EXPR_TEMPLATE) {
            ok = true;
        } else if (positional.count) {
            struct slice_list_option sources = native_rows_literals(&positional.at[0]);
            ok = sources.some;
            EACH (s, sources.value)
                if (!face_symbol_token(lower, *s))
                    ok = false;
        }
        if (!ok)
            return error_err(
                TEXT("lower-button-content"),
                TEXT("a native button's `symbol:` image needs a symbol role, an icon token or a nonempty "
                     "SF Symbol name"),
                span, error);
        PUSH(here, ((struct u8_u8_pair){0, 1}));
        return true;
    }
    UNREACHABLE("checked above");
}

// face.rs:80-274
bool face_counts(struct lower_lowerer *lower, struct ast_node_list nodes, bool badge,
                 struct u8_u8_pair_list *out, struct lower_error *error) {
    struct u8_u8_pair_list faces = {};
    PUSH(&faces, ((struct u8_u8_pair){0, 0}));
    EACH (node, nodes) {
        struct u8_u8_pair_list here = {};
        if (badge && face_is_badge(node)) {
            PUSH(&here, ((struct u8_u8_pair){0, 0}));
        } else if (node->kind == AST_NODE_ELEMENT) {
            TRY(face_element(lower, node, &here, error));
        } else if (node->kind == AST_NODE_WHEN) {
            struct u8_u8_pair_list then = {}, otherwise = {};
            TRY(face_counts(lower, node->when.then, badge, &then, error));
            TRY(face_counts(lower, node->when.otherwise, badge, &otherwise, error));
            EACH (f, otherwise)
                face_push_new(&then, *f);
            here = then;
        } else if (node->kind == AST_NODE_MATCH) {
            struct u8_u8_pair_list some = {}, none = {};
            TRY(face_counts(lower, node->match.some.second, badge, &some, error));
            TRY(face_counts(lower, node->match.none, badge, &none, error));
            EACH (f, none)
                face_push_new(&some, *f);
            here = some;
        } else if (node->kind == AST_NODE_EACH) {
            return error_err(TEXT("lower-button-style-attr"),
                             ast_node_is_keyed_use(node)
                                 ? TEXT("A native button cannot contain a call with `key=`. Use `button "
                                        "appearance=\"none\"` for a custom face.")
                                 : TEXT("A native button cannot contain a `for` loop. Use `button "
                                        "appearance=\"none\"` for repeated children."),
                             node->each.span, error);
        } else {
            PUSH(&here, ((struct u8_u8_pair){0, 0}));
        }
        faces = face_add(faces, here);
    }
    *out = faces;
    return true;
}
