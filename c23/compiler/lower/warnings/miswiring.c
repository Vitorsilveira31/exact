// contract/lower/src/warnings/miswiring.rs
#include "../lower.h"

#define SWIPE_FIX TEXT("(docs/recipes/list-rows.md)")

static bool miswiring_name_may_match(const struct miswiring_name *self, const struct miswiring_name *other);
static void miswiring_route_keys(struct ast_node_list nodes, struct ast_attr_ref_list *out);
static bool miswiring_bare_word(struct slice source);
static bool miswiring_ids_node(const struct ast_node *node,
                               struct miswiring_name_ast_node_ref_pair_list *out);

static void miswiring_push(struct lower_error_list *out, struct slice id, struct slice message,
                           struct syntax_span span) {
    struct lower_error error = {id, message, span};
    PUSH(out, error);
}

static void miswiring_add_word(struct miswiring_piece_list *name, struct slice word) {
    if (!word.length)
        return;
    struct miswiring_piece piece = {.kind = MISWIRING_PIECE_TEXT, .text = word};
    PUSH(name, piece);
}

// Splits the written text of a piece at its whitespace. A separator ends the name being built, as
// `split(char::is_whitespace)` does for every word after the first.
static void miswiring_split_words(struct slice text, struct miswiring_piece_list *name,
                                  struct miswiring_name_list *names) {
    uint32_t start = 0;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i;
        if (!is_whitespace(next_code_point(text, &i)))
            continue;
        miswiring_add_word(name, slice_range(text, start, at));
        if (name->count) {
            struct miswiring_name word = {*name};
            PUSH(names, word);
            *name = (struct miswiring_piece_list){};
        }
        start = i;
    }
    miswiring_add_word(name, slice_from(text, start));
}

// miswiring.rs:25-30
bool miswiring_names_may_match(const struct expr *a, const struct expr *b) {
    struct miswiring_name_option x = miswiring_name_of(a);
    struct miswiring_name_option y = miswiring_name_of(b);
    if (!x.some || !y.some)
        return true;
    return miswiring_name_may_match(&x.value, &y.value);
}

// miswiring.rs:34-49
struct miswiring_name_option miswiring_name_of(const struct expr *e) {
    if (e->kind == EXPR_STR) {
        struct miswiring_piece text = {.kind = MISWIRING_PIECE_TEXT, .text = e->str.text};
        struct miswiring_name name = {};
        PUSH(&name.value, text);
        return (struct miswiring_name_option){true, name};
    }
    if (e->kind != EXPR_TEMPLATE)
        return (struct miswiring_name_option){};
    struct miswiring_name name = {};
    EACH (part, e->template.parts) {
        if (part->kind == TEMPLATE_PART_TEXT) {
            struct miswiring_piece text = {.kind = MISWIRING_PIECE_TEXT, .text = part->text};
            PUSH(&name.value, text);
            continue;
        }
        struct slice_option spelled = miswiring_spell(&part->expr);
        if (!spelled.some)
            return (struct miswiring_name_option){};
        struct miswiring_piece hole = {.kind = MISWIRING_PIECE_HOLE, .hole = spelled.value};
        PUSH(&name.value, hole);
    }
    return (struct miswiring_name_option){true, name};
}

// miswiring.rs:54-83
struct miswiring_name_list_bool_pair miswiring_name_list(const struct expr *e) {
    if (e->kind == EXPR_TERNARY) {
        struct miswiring_name_list_bool_pair a = miswiring_name_list(e->ternary.yes);
        struct miswiring_name_list_bool_pair b = miswiring_name_list(e->ternary.no);
        EXTEND(&a.first, b.first);
        return (struct miswiring_name_list_bool_pair){a.first, a.second && b.second};
    }
    struct miswiring_name_option whole = miswiring_name_of(e);
    if (!whole.some)
        return (struct miswiring_name_list_bool_pair){};
    struct miswiring_name_list names = {};
    struct miswiring_piece_list name = {};
    EACH (piece, whole.value.value) {
        if (piece->kind != MISWIRING_PIECE_TEXT) {
            PUSH(&name, *piece);
            continue;
        }
        miswiring_split_words(piece->text, &name, &names);
    }
    if (name.count) {
        struct miswiring_name word = {name};
        PUSH(&names, word);
    }
    return (struct miswiring_name_list_bool_pair){names, true};
}

// miswiring.rs:85-90
struct slice_option miswiring_name_literal(const struct miswiring_name *self) {
    struct builder b = {};
    EACH (piece, self->value) {
        if (piece->kind != MISWIRING_PIECE_TEXT)
            return (struct slice_option){};
        put(&b, piece->text);
    }
    return (struct slice_option){true, built(&b)};
}

// miswiring.rs:93-101
struct slice miswiring_name_head(const struct miswiring_name *self) {
    struct builder b = {};
    EACH (piece, self->value) {
        if (piece->kind != MISWIRING_PIECE_TEXT)
            break;
        put(&b, piece->text);
    }
    return built(&b);
}

// miswiring.rs:104-116
struct slice miswiring_name_tail(const struct miswiring_name *self) {
    uint32_t start = self->value.count;
    while (start > 0 && self->value.at[start - 1].kind == MISWIRING_PIECE_TEXT)
        start--;
    struct builder b = {};
    for (uint32_t i = start; i < self->value.count; i++)
        put(&b, self->value.at[i].text);
    return built(&b);
}

// miswiring.rs:119-128
// Whether some value of the holes could make the two names one.
static bool miswiring_name_may_match(const struct miswiring_name *self, const struct miswiring_name *other) {
    struct slice_option literal = miswiring_name_literal(self);
    if (literal.some)
        return miswiring_name_can_be(other, literal.value);
    struct slice_option other_literal = miswiring_name_literal(other);
    if (other_literal.some)
        return miswiring_name_can_be(self, other_literal.value);
    struct slice head_a = miswiring_name_head(self), head_b = miswiring_name_head(other);
    struct slice tail_a = miswiring_name_tail(self), tail_b = miswiring_name_tail(other);
    return (slice_starts(head_a, head_b) || slice_starts(head_b, head_a))
           && (slice_ends(tail_a, tail_b) || slice_ends(tail_b, tail_a));
}

// miswiring.rs:131-156
bool miswiring_name_can_be(const struct miswiring_name *self, struct slice literal) {
    // The written text between the holes: one chunk for each hole, plus the two ends.
    struct slice_list chunks = {};
    struct builder chunk = {};
    for (uint32_t i = 0; i < self->value.count; i++) {
        const struct miswiring_piece *piece = &self->value.at[i];
        if (piece->kind == MISWIRING_PIECE_TEXT) {
            put(&chunk, piece->text);
            continue;
        }
        PUSH(&chunks, built(&chunk));
        chunk = (struct builder){};
    }
    PUSH(&chunks, built(&chunk));

    struct slice rest = {};
    if (!slice_strip_prefix(literal, chunks.at[0], &rest))
        return false;
    if (chunks.count == 1)
        return rest.length == 0;
    struct slice middle = {};
    if (!slice_strip_suffix(rest, chunks.at[chunks.count - 1], &middle))
        return false;
    rest = middle;
    for (uint32_t i = 1; i + 1 < chunks.count; i++) {
        uint32_t position = slice_find(rest, chunks.at[i], 0);
        if (position == NONE)
            return false;
        rest = slice_from(rest, position + chunks.at[i].length);
    }
    return true;
}

// miswiring.rs:159-167
struct slice miswiring_name_shown(const struct miswiring_name *self) {
    struct builder b = {};
    EACH (piece, self->value) {
        if (piece->kind == MISWIRING_PIECE_TEXT) {
            put(&b, piece->text);
        } else {
            put(&b, TEXT("${"));
            put(&b, piece->hole);
            put(&b, TEXT("}"));
        }
    }
    return built(&b);
}

// miswiring.rs:171-183
struct slice_option miswiring_spell(const struct expr *e) {
    switch (e->kind) {
    case EXPR_IDENT:
        return (struct slice_option){true, calls_shown(e->ident.name)};
    case EXPR_MEMBER: {
        struct slice_option base = miswiring_spell(e->member.base);
        if (!base.some)
            return (struct slice_option){};
        return (struct slice_option){true, format("{}.{}", base.value, e->member.field)};
    }
    case EXPR_NUMBER:
        return (struct slice_option){true, format("{}", e->number.value)};
    case EXPR_STR: {
        struct builder b = {};
        put_text_debug(&b, e->str.text);
        return (struct slice_option){true, built(&b)};
    }
    case EXPR_CALL: {
        struct slice_list args = {};
        EACH (arg, e->call.args) {
            struct slice_option spelled = miswiring_spell(arg);
            if (!spelled.some)
                return (struct slice_option){};
            PUSH(&args, spelled.value);
        }
        return (struct slice_option){true, format("{}({})", e->call.name, slice_join(args, TEXT(", ")))};
    }
    default:
        return (struct slice_option){};
    }
}

// miswiring.rs:185-187
const struct ast_attr *miswiring_attr(struct ast_attr_list attrs, struct slice name) {
    for (uint32_t i = attrs.count; i-- > 0;)
        if (slice_equal(attrs.at[i].name, name))
            return &attrs.at[i];
    return nullptr;
}

// miswiring.rs:192-207
bool miswiring_ids(struct ast_node_list nodes, struct miswiring_name_ast_node_ref_pair_list *out) {
    EACH (node, nodes)
        if (!miswiring_ids_node(node, out))
            return false;
    return true;
}

// The body of `ids` for one node.
static bool miswiring_ids_node(const struct ast_node *node,
                               struct miswiring_name_ast_node_ref_pair_list *out) {
    if (node->kind == AST_NODE_USE || node->kind == AST_NODE_CHILDREN)
        return false;
    if (node->kind == AST_NODE_ELEMENT) {
        const struct ast_attr *id = miswiring_attr(node->element.attrs, TEXT("id"));
        if (id) {
            struct miswiring_name_option name = miswiring_name_of(&id->value);
            if (!name.some)
                return false;
            struct miswiring_name_ast_node_ref_pair pair = {name.value, node};
            PUSH(out, pair);
        }
    }
    EACH (list, ast_node_child_lists(node))
        if (!miswiring_ids(*list, out))
            return false;
    return true;
}

// miswiring.rs:210-214
struct bool_option miswiring_holds(const struct ast_node *node, const struct miswiring_name *name) {
    struct miswiring_name_ast_node_ref_pair_list found = {};
    if (!miswiring_ids_node(node, &found))
        return (struct bool_option){};
    EACH (pair, found)
        if (miswiring_name_may_match(&pair->first, name))
            return (struct bool_option){true, true};
    return (struct bool_option){true, false};
}

// miswiring.rs:217-223
struct slice miswiring_written(const struct miswiring_name *name) {
    struct slice text = miswiring_name_shown(name);
    if (miswiring_name_literal(name).some)
        return format("\"{}\"", text);
    return format("`{}`", text);
}

// The first element of `list` whose id may be `name`.
static const struct miswiring_name_ast_node_ref_pair *miswiring_find(
    struct miswiring_name_ast_node_ref_pair_list list, const struct miswiring_name *name) {
    EACH (pair, list)
        if (miswiring_name_may_match(&pair->first, name))
            return pair;
    return nullptr;
}

// miswiring.rs:235-293
void miswiring_swipe(struct ast_attr_list attrs, struct ast_node_list children, bool fresh,
                     struct lower_error_list *out) {
    const struct ast_attr *content = miswiring_attr(attrs, TEXT("swipeContent"));
    const struct ast_attr *actions[2] = {};
    uint32_t action_count = 0;
    const struct ast_attr *leading = miswiring_attr(attrs, TEXT("swipeLeading"));
    if (leading)
        actions[action_count++] = leading;
    const struct ast_attr *trailing = miswiring_attr(attrs, TEXT("swipeTrailing"));
    if (trailing)
        actions[action_count++] = trailing;
    if (!fresh || (!content && action_count == 0))
        return;

    if (!content) {
        const struct ast_attr *a = actions[0];
        miswiring_push(
            out, TEXT("lower-swipe-wiring"),
            format("`{}` is written without a `swipeContent`, so iOS ignores the row's actions: a swipe row "
                   "names its content element too, `swipeContent=\"row\"` beside an `id=\"row\"` on the box "
                   "that holds what the row shows, and the action buttons as its siblings inside this "
                   "`scroll` {}",
                   a->name, SWIPE_FIX),
            a->span);
        return;
    }
    struct miswiring_name_ast_node_ref_pair_list inside = {};
    if (!miswiring_ids(children, &inside))
        return;
    struct miswiring_name_option content_name = miswiring_name_of(&content->value);
    if (!content_name.some)
        return;

    if (!miswiring_find(inside, &content_name.value))
        miswiring_push(
            out, TEXT("lower-swipe-wiring"),
            format("`swipeContent` names {}, but no element inside this `scroll` has that `id`: iOS refuses "
                   "the row (`logs`: `swipeContent … names no one descendant of it`) and the web shows it as "
                   "a plain row. Give the box that holds what the row shows `id=…` to match, inside this "
                   "`scroll` {}",
                   miswiring_written(&content_name.value), SWIPE_FIX),
            content->span);

    struct miswiring_name_list_bool_pair read[2] = {};
    bool all_read = true;
    bool none_named = true;
    for (uint32_t i = 0; i < action_count; i++) {
        read[i] = miswiring_name_list(&actions[i]->value);
        all_read = all_read && read[i].second;
        if (read[i].first.count)
            none_named = false;
    }
    // No action only when every action is read and names none: one computed some other way may
    // name one.
    if (all_read && none_named)
        miswiring_push(
            out, TEXT("lower-swipe-wiring"),
            format("`swipeContent` is written without `swipeLeading` or `swipeTrailing`, so the row has no "
                   "action to reveal and iOS refuses it (`it names no swipeLeading or swipeTrailing "
                   "control`): name the action button's `id` in `swipeTrailing`, a button inside this "
                   "`scroll` after the content {}",
                   SWIPE_FIX),
            content->span);

    for (uint32_t i = 0; i < action_count; i++) {
        const struct ast_attr *a = actions[i];
        EACH (name, read[i].first) {
            const struct miswiring_name_ast_node_ref_pair *control = miswiring_find(inside, name);
            if (!control) {
                miswiring_push(
                    out, TEXT("lower-swipe-wiring"),
                    format(
                        "`{}` names {}, but no element inside this `scroll` has that `id`: iOS refuses the "
                        "row (`logs`: `swipeContent on #N is refused: … names no one descendant of it`) "
                        "and the web leaves the button where it sits, outside the row (a full-width second "
                        "line under each item). Put the button inside this `scroll`, after the content, "
                        "with `id=…` to match {}",
                        a->name, miswiring_written(name), SWIPE_FIX),
                    a->span);
                continue;
            }
            // The action sits beside the content: one inside it is no action.
            const struct miswiring_name_ast_node_ref_pair *content_node =
                miswiring_find(inside, &content_name.value);
            bool inner = false;
            if (content_node && content_node->second != control->second) {
                struct bool_option holds = miswiring_holds(content_node->second, name);
                inner = holds.some && holds.value;
            }
            if (inner)
                miswiring_push(
                    out, TEXT("lower-swipe-wiring"),
                    format("`{}` names {}, which sits inside the `swipeContent` element: iOS refuses the row "
                           "(`… is inside swipeContent`). Move the button out of the content box, to be its "
                           "sibling inside this `scroll` {}",
                           a->name, miswiring_written(name), SWIPE_FIX),
                    a->span);
        }
    }
}

// miswiring.rs:307-324
static bool miswiring_all_digits(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] < '0' || text.at[i] > '9')
            return false;
    return true;
}

// The key of an `id` read on a visit: `top(nav).id` or an entry's `e.id`.
static bool miswiring_id_key(const struct expr *x, struct miswiring_key *out) {
    if (x->kind != EXPR_MEMBER || !slice_is(x->member.field, "id"))
        return false;
    const struct expr *base = x->member.base;
    if (base->kind == EXPR_CALL && slice_is(base->call.name, "top")) {
        *out = (struct miswiring_key){.kind = MISWIRING_KEY_TOP_ID};
        return true;
    }
    if (base->kind != EXPR_IDENT)
        return false;
    struct slice_option spelled = miswiring_spell(x);
    if (!spelled.some)
        return false;
    *out = (struct miswiring_key){.kind = MISWIRING_KEY_ENTRY_ID, .entry_id = spelled.value};
    return true;
}

struct miswiring_key miswiring_key_of(const struct expr *e) {
    struct miswiring_key key = {.kind = MISWIRING_KEY_OTHER};
    if (e->kind == EXPR_STR) {
        key = (struct miswiring_key){.kind = MISWIRING_KEY_LITERAL, .literal = e->str.text};
    } else if (e->kind == EXPR_TEMPLATE) {
        const struct template_part_list parts = e->template.parts;
        if (parts.count == 1 && parts.at[0].kind == TEMPLATE_PART_EXPR)
            miswiring_id_key(&parts.at[0].expr, &key);
    } else {
        miswiring_id_key(e, &key);
    }
    return key;
}

// miswiring.rs:328-340
// The `navigationKey` attributes of the routes under a navigation root: elements that carry one,
// found through choices and boxes (a tab panel), never inside another route.
static void miswiring_route_keys(struct ast_node_list nodes, struct ast_attr_ref_list *out) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_ELEMENT) {
            const struct ast_attr *key = miswiring_attr(node->element.attrs, TEXT("navigationKey"));
            if (key) {
                PUSH(out, key);
                continue;
            }
        }
        EACH (list, ast_node_child_lists(node))
            miswiring_route_keys(*list, out);
    }
}

// miswiring.rs:351-395
void miswiring_navigation_keys(struct ast_attr_list root, struct ast_node_list children,
                               struct syntax_span_option declared, bool fresh, struct lower_error_list *out) {
    const struct ast_attr *root_key = miswiring_attr(root, TEXT("navigationKey"));
    if (!fresh || !root_key)
        return;
    struct ast_attr_ref_list routes = {};
    miswiring_route_keys(children, &routes);
    // The not-found screen the compiler writes for an app that declares none sits at the `routes`
    // line, keyed by its entry's id: no author wrote it.
    RETAIN(r, &routes, !(declared.some && syntax_span_equal((*r)->span, declared.value)));

    struct miswiring_key key = miswiring_key_of(&root_key->value);
    if (key.kind == MISWIRING_KEY_LITERAL && key.literal.length) {
        struct slice entry = {};
        bool found = false;
        EACH (route, routes) {
            struct miswiring_key route_key = miswiring_key_of(&(*route)->value);
            if (route_key.kind == MISWIRING_KEY_ENTRY_ID) {
                entry = route_key.entry_id;
                found = true;
                break;
            }
        }
        if (found)
            miswiring_push(
                out, TEXT("lower-navigation-key"),
                format(
                    "the navigation root's `navigationKey` is the literal \"{}\", but a route uses its visit "
                    "ID (`${{{}}}`). A push leaves the root pointing to the same screen. Set "
                    "navigationKey=`${{top(nav).id}}` on the root and navigationKey=`${{{}}}` on each route. "
                    "See https://exact.expo.dev/docs/recipes/navigation-stack",
                    key.literal, entry, entry),
                root_key->span);
    } else if (key.kind == MISWIRING_KEY_TOP_ID) {
        EACH (route, routes) {
            struct miswiring_key route_key = miswiring_key_of(&(*route)->value);
            if (route_key.kind != MISWIRING_KEY_LITERAL || miswiring_all_digits(route_key.literal))
                continue;
            miswiring_push(
                out, TEXT("lower-navigation-key"),
                format(
                    "this route's `navigationKey` is the literal \"{}\", but the root selects a numeric "
                    "visit "
                    "ID with `${{top(nav).id}}`. The route never matches. On iOS the first screen can lose "
                    "its bar and log `navigationKey \"0\" matches no route`. Key every route with its visit "
                    "ID, as in navigationKey=`${{e.id}}`, or make the root select \"{}\" while this route is "
                    "on top. See https://exact.expo.dev/docs/reference/pitfalls/"
                    "native-presentation-and-navigation-ios",
                    route_key.literal, route_key.literal),
                (*route)->span);
        }
    }
}

// miswiring.rs:402-426
void miswiring_navigation_split(struct slice tag, struct ast_attr_list attrs, bool keyed, bool is_root,
                                bool fresh, struct lower_error_list *out) {
    const struct ast_attr *a = miswiring_attr(attrs, TEXT("navigationSplit"));
    if (!a || !a->written || !fresh)
        return;
    if ((a->value.kind == EXPR_STR && slice_is(a->value.str.text, "placeholder")) || (keyed && !is_root))
        return;
    struct slice on = is_root ? TEXT("the navigation root") : TEXT("a box that is not a route");
    miswiring_push(
        out, TEXT("lower-navigation-split"),
        format(
            "`navigationSplit` is on {} (this `{}`), where no host reads it, so the split keeps its default "
            "list width: it belongs to the stack's root route, the first element with a `navigationKey` "
            "under the navigation root, which says how wide a wide window's list column is, or \"none\" "
            "(docs/recipes/navigation-stack.md)",
            on, tag),
        a->span);
}

// miswiring.rs:429-436
// A source with nothing in it that a path or a symbol has: no `/`, `.`, `:` or `?`.
static bool miswiring_bare_word(struct slice source) {
    if (!source.length || source.at[0] < 'a' || source.at[0] > 'z')
        return false;
    char last = source.at[source.length - 1];
    if (last == '-' || last == '_')
        return false;
    for (uint32_t i = 0; i < source.length; i++) {
        char c = source.at[i];
        bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
        if (!ok)
            return false;
    }
    return true;
}

// miswiring.rs:442-458
void miswiring_image_source(const struct expr *positional, bool fresh, struct lower_error_list *out) {
    if (!fresh || !positional || positional->kind != EXPR_STR)
        return;
    struct slice source = positional->str.text;
    if (!miswiring_bare_word(source))
        return;
    struct slice_option role = generated_symbol_role(source);
    struct slice repair = role.some ? format("this word is a symbol: write `symbol:{}`", role.value)
                                    : TEXT("a symbol is written `symbol:<role>` (docs/recipes/symbols.md "
                                           "lists the roles), a file with its extension "
                                           "and path");
    miswiring_push(
        out, TEXT("lower-image-source"),
        format(
            "the image source \"{}\" is neither a symbol nor a file, so nothing is drawn where it goes; {} "
            "(docs/recipes/symbols.md)",
            source, repair),
        positional->str.span);
}
