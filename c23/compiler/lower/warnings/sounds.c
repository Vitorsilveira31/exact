// contract/lower/src/warnings/sounds.rs
#include "../lower.h"

struct sounds_span {
    uint32_t source_id, line, col, end_col;
};

static int by_sounds_span(const void *a, const void *b) {
    const struct sounds_span *x = a, *y = b;
    if (x->source_id != y->source_id)
        return x->source_id < y->source_id ? -1 : 1;
    if (x->line != y->line)
        return x->line < y->line ? -1 : 1;
    if (x->col != y->col)
        return x->col < y->col ? -1 : 1;
    if (x->end_col != y->end_col)
        return x->end_col < y->end_col ? -1 : 1;
    return 0;
}
SET(sounds_seen_set, struct sounds_span, by_sounds_span);

struct sounds_check {
    struct slice_list declared;
    struct expr_ref_set joined;
    struct sounds_seen_set seen;
    struct lower_error_list *out;
};

struct sounds_scan {
    struct sounds_check *check;
    struct expr_ref_set media_values;
};

// Only the name the source is: `audio song(kit)` names `song`, not `kit`.
static void sounds_media_name(const struct expr *e, struct slice_set *media) {
    if (e->kind == EXPR_IDENT)
        slice_set_add(media, e->ident.name);
    else if (e->kind == EXPR_CALL)
        slice_set_add(media, e->call.name);
}

// The warnings of `e` and of every expression under it, `check` as the Rust closure does.
static void sounds_check_expr(struct sounds_check *c, const struct expr *e) {
    struct expr_ref_list nodes = expr_walk(e);
    EACH (node, nodes) {
        struct lower_error_option warning = sounds_path(*node, c->declared, &c->joined);
        if (!warning.some)
            continue;
        struct sounds_span at = {warning.value.span.source_id, warning.value.span.line,
                                 warning.value.span.col, warning.value.span.end_col};
        if (sounds_seen_set_add(&c->seen, at))
            PUSH(c->out, warning.value);
    }
}

static void sounds_scan_expr(void *context, const struct expr *e) {
    struct sounds_scan *s = context;
    if (!expr_ref_set_has(s->media_values, e))
        sounds_check_expr(s->check, e);
}

// The text a built path shows: its fixed pieces, and `hole` for each hole.
static struct slice sounds_shown(struct sounds_piece_list pieces, struct slice hole) {
    struct builder b = {};
    EACH (piece, pieces) {
        if (piece->kind == SOUNDS_PIECE_TEXT)
            put(&b, piece->text);
        else
            put(&b, hole);
    }
    return built(&b);
}

// sounds.rs:29-185
void warnings_sounds_undeclared(const struct types_checked *checked, struct lower_error_list *out) {
    struct slice_list declared = {};
    EACH (s, checked->file->sounds)
        PUSH(&declared, s->source);
    const struct ast_component *root = &checked->expanded.root;
    // The view's expressions, and the name each `audio` or `video` source
    // is.
    struct slice_set media = {};
    struct expr_ref_list view = {};
    struct ast_node_ref_list stack = {};
    EACH (n, root->view)
        PUSH(&stack, n);
    while (stack.count) {
        const struct ast_node *node = *POP(&stack);
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            bool is_media = slice_in(node->element.tag, "audio", "video");
            if (is_media) {
                EACH (e, node->element.positional)
                    sounds_media_name(e, &media);
                EACH (a, node->element.attrs)
                    if (slice_is(a->name, "src"))
                        sounds_media_name(&a->value, &media);
            } else {
                EACH (e, node->element.positional)
                    PUSH(&view, e);
            }
            EACH (a, node->element.attrs)
                if (!(is_media && slice_is(a->name, "src")))
                    PUSH(&view, &a->value);
            EACH (child, node->element.children)
                PUSH(&stack, child);
            break;
        }
        case AST_NODE_USE:
            EACH (a, node->use.args)
                PUSH(&view, &a->value);
            EACH (child, node->use.children)
                PUSH(&stack, child);
            break;
        case AST_NODE_WHEN:
            PUSH(&view, &node->when.cond);
            EACH (child, node->when.then)
                PUSH(&stack, child);
            EACH (child, node->when.otherwise)
                PUSH(&stack, child);
            break;
        case AST_NODE_EACH:
            PUSH(&view, &node->each.list);
            PUSH(&view, &node->each.key);
            EACH (child, node->each.body)
                PUSH(&stack, child);
            break;
        case AST_NODE_MATCH:
            PUSH(&view, &node->match.subject);
            EACH (child, node->match.some.second)
                PUSH(&stack, child);
            EACH (child, node->match.none)
                PUSH(&stack, child);
            break;
        case AST_NODE_MATCH_ARMS:
            PUSH(&view, &node->match_arms.subject);
            if (node->match_arms.outcome && node->match_arms.outcome->gate)
                PUSH(&view, node->match_arms.outcome->gate);
            EACH (arm, node->match_arms.arms)
                EACH (child, arm->body)
                    PUSH(&stack, child);
            break;
        case AST_NODE_LET:
            PUSH(&view, &node->let.value);
            EACH (child, node->let.body)
                PUSH(&stack, child);
            break;
        case AST_NODE_WITH_STYLE:
            EACH (a, node->with_style.attrs)
                PUSH(&view, &a->value);
            EACH (child, node->with_style.body)
                PUSH(&stack, child);
            break;
        case AST_NODE_SECTION:
            EACH (a, node->section.attrs)
                PUSH(&view, &a->value);
            if (node->section.when.some)
                PUSH(&view, &node->section.when.value);
            EACH (child, node->section.body)
                PUSH(&stack, child);
            break;
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }
    // The operands of a concatenation already read whole, which are not read
    // again as a shorter path.
    struct sounds_check c = {.declared = declared, .out = out};
    EACH (f, checked->file->fns)
        if (!slice_set_has(media, f->name))
            sounds_check_expr(&c, &f->body);
    EACH (b, root->states)
        if (!slice_set_has(media, b->name))
            sounds_check_expr(&c, &b->expr);
    EACH (b, root->derives)
        if (!slice_set_has(media, b->name))
            sounds_check_expr(&c, &b->expr);
    EACH (b, root->provides)
        if (!slice_set_has(media, b->name))
            sounds_check_expr(&c, &b->expr);
    EACH (r, root->resources) {
        EACH (a, r->args)
            sounds_check_expr(&c, a);
        if (r->placeholder.some)
            EACH (a, r->placeholder.value.args)
                sounds_check_expr(&c, a);
    }
    EACH (s, root->sequences) {
        sounds_check_expr(&c, &s->tracks);
        EACH (o, s->options)
            sounds_check_expr(&c, &o->second);
    }
    // A value assigned to a binding a media source names is a media file too.
    struct expr_ref_set media_values = {};
    EACH (a, root->actions)
        sounds_assigned(a->body, media, &media_values);
    struct sounds_scan scan = {&c, media_values};
    EACH (a, root->actions)
        scan_stmts(a->body, sounds_scan_expr, &scan);
    EACH (v, view)
        sounds_check_expr(&c, *v);
}

// sounds.rs:189-220
void sounds_assigned(struct stmt_list body, struct slice_set names, struct expr_ref_set *out) {
    EACH (st, body) {
        switch (st->kind) {
        case STMT_ASSIGN:
            if (slice_set_has(names, st->assign.target))
                expr_ref_set_add(out, &st->assign.expr);
            break;
        case STMT_IF:
            sounds_assigned(st->if_.then, names, out);
            sounds_assigned(st->if_.otherwise, names, out);
            break;
        case STMT_MATCH:
            sounds_assigned(st->match.some.second, names, out);
            sounds_assigned(st->match.none, names, out);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, st->match_arms.arms)
                sounds_assigned(arm->body, names, out);
            break;
        case STMT_CALL:
            sounds_assigned(st->call.body, names, out);
            break;
        case STMT_LET:
        case STMT_COMMAND:
        case STMT_SEND:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// sounds.rs:223-279
struct lower_error_option sounds_path(const struct expr *e, struct slice_list declared,
                                      struct expr_ref_set *joined) {
    if (expr_ref_set_has(*joined, e))
        return (struct lower_error_option){};
    struct syntax_span span;
    switch (e->kind) {
    case EXPR_STR: {
        struct slice text = e->str.text;
        if (!slice_starts(text, TEXT("assets/")) || !sounds_wav(text) || slice_list_has(declared, text))
            return (struct lower_error_option){};
        struct slice message =
            format("\"{}\" is not a declared sound, so each step or `playSound` that plays it is "
                   "dropped at run time and nothing sounds (the journal says `\"{}\" is not a "
                   "declared sound`); declare it at the top level: `sound \"{}\"`",
                   text, text, text);
        return (struct lower_error_option){true, {TEXT("lower-sound-undeclared"), message, e->str.span}};
    }
    case EXPR_TEMPLATE:
        span = e->template.span;
        break;
    case EXPR_BINARY:
        if (e->binary.op != BIN_OP_ADD)
            return (struct lower_error_option){};
        span = e->binary.span;
        break;
    default:
        return (struct lower_error_option){};
    }
    struct sounds_piece_list pieces = {};
    sounds_built(e, &pieces, joined);
    // A sound is under `assets/` (LLP 1096 D1): a built path whose fixed
    // text says nothing of it may name a file of another kind.
    bool under_assets = false;
    EACH (piece, pieces)
        under_assets |= piece->kind == SOUNDS_PIECE_TEXT && slice_contains(piece->text, TEXT("assets/"));
    struct sounds_piece *last = LAST(pieces);
    if (!last || last->kind != SOUNDS_PIECE_TEXT || !sounds_wav(last->text) || !under_assets)
        return (struct lower_error_option){};
    EACH (d, declared)
        if (sounds_fits(pieces, *d))
            return (struct lower_error_option){};
    struct slice fit = TEXT("the app declares no `sound`");
    if (declared.count)
        fit = format("no `sound` line fits `{}`", sounds_shown(pieces, TEXT("*")));
    struct slice shown = sounds_shown(pieces, TEXT("${…}"));
    struct slice message =
        format("`{}` builds a sound's path, and {}: each step or `playSound` that plays one is "
               "dropped at run time and nothing sounds (the journal says `… is not a declared "
               "sound`); declare every file it can name at the top level, a `sound \"…\"` line "
               "each",
               shown, fit);
    return (struct lower_error_option){true, {TEXT("lower-sound-undeclared"), message, span}};
}

// sounds.rs:285-307
void sounds_built(const struct expr *e, struct sounds_piece_list *out, struct expr_ref_set *joined) {
    if (e->kind == EXPR_BINARY && e->binary.op == BIN_OP_ADD) {
        for (int i = 0; i < 2; i++) {
            struct expr *operand = i ? e->binary.right : e->binary.left;
            expr_ref_set_add(joined, operand);
            sounds_built(operand, out, joined);
        }
    } else if (e->kind == EXPR_TEMPLATE) {
        EACH (part, e->template.parts) {
            if (part->kind == TEMPLATE_PART_TEXT)
                sounds_push(out, (struct sounds_piece){.kind = SOUNDS_PIECE_TEXT, .text = part->text});
            else
                sounds_push(out, (struct sounds_piece){.kind = SOUNDS_PIECE_HOLE});
        }
    } else if (e->kind == EXPR_STR) {
        sounds_push(out, (struct sounds_piece){.kind = SOUNDS_PIECE_TEXT, .text = e->str.text});
    } else {
        sounds_push(out, (struct sounds_piece){.kind = SOUNDS_PIECE_HOLE});
    }
}

// sounds.rs:311-317
void sounds_push(struct sounds_piece_list *out, struct sounds_piece piece) {
    struct sounds_piece *last = LAST(*out);
    if (last && last->kind == SOUNDS_PIECE_TEXT && piece.kind == SOUNDS_PIECE_TEXT)
        last->text = format("{}{}", last->text, piece.text);
    else if (!last || last->kind != SOUNDS_PIECE_HOLE || piece.kind != SOUNDS_PIECE_HOLE)
        PUSH(out, piece);
}

// sounds.rs:319-323
bool sounds_wav(struct slice text) {
    return text.length >= 4 && slice_equal_ignore_case(slice_from(text, text.length - 4), TEXT(".wav"));
}

// sounds.rs:328-353
bool sounds_fits(struct sounds_piece_list pieces, struct slice path) {
    struct slice rest = path;
    bool open = false;
    uint32_t last = pieces.count - 1;
    for (uint32_t i = 0; i < pieces.count; i++) {
        const struct sounds_piece *piece = &pieces.at[i];
        if (piece->kind == SOUNDS_PIECE_HOLE) {
            open = true;
            continue;
        }
        struct slice text = piece->text;
        if (i == last)
            return open ? slice_ends(rest, text) : slice_equal(rest, text);
        uint32_t at = slice_find(rest, text, 0);
        if (!open && slice_starts(rest, text))
            rest = slice_from(rest, text.length);
        else if (open && at != NONE)
            rest = slice_from(rest, at + text.length);
        else
            return false;
        open = false;
    }
    return true;
}
