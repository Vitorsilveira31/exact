// contract/lower/src/theme/scan.rs
#include "../lower.h"

// The state the walk's closures share: the literals, the computed flags and what the rows leave.
struct read_of_state {
    struct slice_syntax_span_bool_triple_list literals;
    bool computed;
    bool computed_measure;
    struct left uses_left;
};

// A node to visit, with what the node sits in.
struct read_of_entry {
    const struct ast_node *node;
    struct scan_around around;
};
LIST(read_of_stack, struct read_of_entry);

// An element's fonts, found on first use (`get_or_insert_with`).
struct read_of_fonts {
    bool known;
    struct fonts_option fonts;
};

// The nodes a grouped list's row yields to, and the addresses of the row's own tree.
struct read_of_yield {
    struct size_list styled;
    struct size_set tree;
    const struct ast_node *node;
};

struct read_of_each {
    struct slice var;
    struct slice_option index;
    struct types_ty list;
};

struct read_of_some {
    struct slice name;
    struct types_ty subject;
};

struct read_of_let {
    struct slice name;
    struct types_ty value;
};

static size_t read_of_addr(const struct ast_node *node) {
    return (size_t)(uintptr_t)node;
}

static bool read_of_size_in(const struct size_list *list, size_t value) {
    EACH (x, *list)
        if (*x == value)
            return true;
    return false;
}

static bool read_of_span_in(const struct syntax_span_list *list, struct syntax_span span) {
    EACH (x, *list)
        if (syntax_span_equal(*x, span))
            return true;
    return false;
}

static bool read_of_row_look(struct ast_attr_list attrs) {
    EACH (a, attrs)
        if (slice_equal(a->name, ROW_LOOK))
            return true;
    return false;
}

static size_t read_of_order(struct size_size_map lowered, const struct ast_node *node) {
    size_t *order = size_size_map_get(lowered, read_of_addr(node));
    return order ? *order : 0;
}

// The rows of the style `name` names: the last declaration of that name.
static struct ast_attr_list_option read_of_style_of(const struct ast_file *file, struct slice name) {
    EACH_BACK (s, file->styles)
        if (slice_equal(s->name, name))
            return (struct ast_attr_list_option){true, s->attrs};
    return (struct ast_attr_list_option){};
}

static struct ast_attr_list_option read_of_style(void *context, struct slice name) {
    return read_of_style_of(context, name);
}

static struct ast_node read_of_yield_row(void *context, const struct ast_node *n) {
    struct read_of_yield *yield = context;
    size_t at = read_of_addr(n);
    if (!size_set_has(yield->tree, at))
        at = read_of_addr(yield->node);
    PUSH(&yield->styled, at);
    return ast_node_clone(n);
}

// Each attribute of a node: its colour and measure flags, its colour values, and every string it writes.
static void read_of_attrs(struct read_of_state *state, struct ast_attr_list attrs) {
    EACH (a, attrs) {
        bool colour = scan_colour_attr(a->name);
        state->computed |= colour && !scan_literal(&a->value);
        // A face's colours are read as a computed colour row's (LLP 1045.000 D2): any token may be named.
        state->computed |= slice_is(a->name, "atomFaces");
        state->computed_measure |=
            scan_measure_attr(a->name) && !scan_literal(&a->value) && !scan_number(&a->value);
        // A colour row's own value must fold; a literal elsewhere in it (a condition's, a call's
        // argument) may not be one.
        if (colour)
            scan_values(&a->value, &state->literals);
        EACH (e, expr_walk(&a->value))
            scan_strings(*e, false, &state->literals);
    }
}

// A computed expression of a statement or a binding: its names are left to the build, and its literals kept.
static void read_of_loose(void *context, const struct expr *e) {
    struct read_of_state *state = context;
    scan_leave_expr(&state->uses_left, e);
    EACH (x, expr_walk(e))
        scan_strings(*x, false, &state->literals);
}

// Whether a row is judged here; `out` is its computed type. False where lowering would skip the row.
static bool read_of_computed(const struct ast_attr *r, struct typing_option here,
                             struct types_ty_typing_pair_option *out) {
    *out = (struct types_ty_typing_pair_option){};
    struct bool_option kept = rows_kept(r);
    if (!kept.some)
        return false;
    if (!kept.value)
        return true;
    if (!here.some)
        return false;
    struct types_ty_option ty = rows_typed(&r->value, &here.value);
    if (!ty.some)
        return false;
    *out = (struct types_ty_typing_pair_option){true, {ty.value, here.value}};
    return true;
}

// A row's fonts, or none when it has no font row; false where the fonts are not known.
static bool read_of_row_fonts(const struct ast_file *file, struct ast_attr_list a, bool children,
                              struct rows_declared *declared, struct read_of_fonts *cache, struct slice name,
                              struct fonts_option *out) {
    *out = (struct fonts_option){};
    if (!rows_font_row(name))
        return true;
    if (!cache->known) {
        cache->known = true;
        cache->fonts = fonts_of(file, a, children, declared);
    }
    if (!cache->fonts.some)
        return false;
    *out = cache->fonts;
    return true;
}

static void read_of_push_none(void *context, struct types_scope *scope) {
    (void)context;
    types_scope_push_none(scope);
}

static void read_of_push_each(void *context, struct types_scope *scope) {
    struct read_of_each *frame = context;
    types_scope_push_each_of(scope, frame->var, frame->index, frame->list);
}

static void read_of_push_some(void *context, struct types_scope *scope) {
    struct read_of_some *frame = context;
    types_scope_push_some_of(scope, frame->name, frame->subject);
}

static void read_of_push_let(void *context, struct types_scope *scope) {
    struct read_of_let *frame = context;
    types_scope_push(scope, LIST_OF(struct slice_ref_types_ty_triple_list,
                                    (struct slice_ref_types_ty_triple){
                                        frame->name, (struct ref){REF_LOCAL, .local = 0}, frame->value}));
}

// The typing of a region that binds nothing, as lowering pushes it.
static struct typing_option read_of_pushed_none(struct typing_option here) {
    if (!here.some)
        return here;
    return (struct typing_option){true, typing_pushed(&here.value, read_of_push_none, NULL)};
}

// scan.rs:441-1016
struct scan_read scan_read_of(struct lower_cx *cx, const struct ast_file *file,
                              const struct ast_component *root, struct rows_declared *declared,
                              const struct typing *typing, struct u32_u8_pair_set declaration_arms) {
    struct read_of_state read = {};
    struct rows_said_list rows = {};
    struct syntax_span_set style_judged = {};
    struct syntax_span_set style_left = {};
    struct syntax_span_set unjudged = {};

    EACH (s, scan_declarations(file, root))
        read_of_attrs(&read, (*s)->attrs);

    // Each node, with whether an `svg` encloses it and its parent's tag, as lowering's
    // `svg::in_svg` reads them; and the typing of the `for` or `match` arm around it.
    struct size_size_map lowered = {};
    scan_order(root->view, &lowered);
    struct read_of_stack stack = {};
    struct scan_around root_around = {.typing = {true, *typing}};
    EACH (n, root->view)
        PUSH(&stack, ((struct read_of_entry){n, root_around}));

    struct read_of_entry *top;
    while ((top = POP(&stack))) {
        const struct ast_node *node = top->node;
        struct scan_around around = top->around;
        bool svg = around.svg;
        struct slice_option parent = around.parent;
        struct typing_option here = around.typing;
        bool left = around.left;
        struct fonts_list *within = around.within;
        enum grouped grouped = around.grouped;
        struct size_list *yielding = around.yielding;

        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            struct slice tag = node->element.tag;
            struct ast_attr_list a = node->element.attrs;
            struct ast_node_list children = node->element.children;
            struct syntax_span span = node->element.span;
            read_of_attrs(&read, a);
            bool in_svg = svg_in_svg(svg, parent);
            struct ast_attr_list_option coerced = lengths_coerce_lengths(tag, in_svg, a);
            // A box's `transform` as the rows lowering checks instead (`box_transform::lower`);
            // refused, the build's.
            struct ast_attr_list_option boxed = {};
            struct lower_error boxed_error = {};
            bool boxed_ok = box_transform_lower(tag, in_svg, coerced.some ? coerced.value : a, false, &boxed,
                                                &boxed_error);
            // An element lowering refuses before its rows is the build's, with everything inside it.
            struct ast_attr_list own = coerced.some ? coerced.value : a;
            if (boxed_ok && boxed.some)
                own = boxed.value;
            // A look a marked section row yields to a grouped list's is dropped there: never kept.
            // The nodes lowering styles as the grouped row are recorded by address.
            if (grouped == GROUPED_ROW && !slice_in(tag, "header", "footer")) {
                struct read_of_yield ctx = {};
                ctx.styled = yielding ? COPY(*yielding) : (struct size_list){};
                ctx.node = node;
                scan_addresses(node, &ctx.tree);
                swipe_rows_grouped(node, read_of_yield_row, &ctx);
                yielding = NEW(struct size_list);
                *yielding = ctx.styled;
            }
            bool yields = yielding && read_of_size_in(yielding, read_of_addr(node)) && read_of_row_look(a);
            // An `audio`'s `display` is lowering's to write; one it refuses is the build's.
            struct ast_attr_list_option audio = {};
            struct lower_error audio_error = {};
            bool audio_ok = media_audio_rows(tag, own, span, &audio, &audio_error);
            left = left || !boxed_ok || !audio_ok || !scan_prepared(file, tag, in_svg, parent, a, own, span);
            // Its `font-family` and those around it.
            bool font_family = false;
            EACH (x, a)
                font_family |= slice_is(x->name, "font-family");
            if (font_family || scan_has_class_family(file, a)) {
                struct fonts_option found = fonts_of(file, a, children.count != 0, declared);
                if (found.some) {
                    struct fonts_list *all = NEW(struct fonts_list);
                    *all = within ? COPY(*within) : (struct fonts_list){};
                    PUSH(all, found.value);
                    within = all;
                }
            }
            // An element's own rows, which the build checks where it lowers the element.
            struct read_of_fonts fonts = {};
            struct size_list judged_own = {};
            for (uint32_t index = 0; index < own.count; index++) {
                const struct ast_attr *r = &own.at[index];
                if (left || (slice_is(tag, "audio") && slice_is(r->name, "display"))
                    || (yields && row_look_look(r)) || native_refused(cx, tag, r).some)
                    continue;
                struct types_ty_typing_pair_option computed = {};
                if (!read_of_computed(r, here, &computed))
                    continue;
                struct fonts_option row_fonts = {};
                if (!read_of_row_fonts(file, a, children.count != 0, declared, &fonts, r->name, &row_fonts))
                    continue;
                PUSH(&judged_own, index);
                PUSH(&rows, ((struct rows_said){.attr = *r,
                                                .fonts = row_fonts,
                                                .computed = computed,
                                                .within = within,
                                                .element = 0,
                                                .index = index,
                                                .order = read_of_order(lowered, node)}));
            }
            // The element's rows as written, where lowering rewrites none of them, are each judged or
            // left; all are left where it does.
            bool rewritten = coerced.some || (boxed_ok && boxed.some);
            for (uint32_t index = 0; index < a.count; index++) {
                if (rewritten || !read_of_size_in(&judged_own, index))
                    scan_leave(&read.uses_left, &a.at[index]);
            }
            // A style's rows where an element applies it, as lowering applies them.
            bool plain_class = false;
            EACH (c, a)
                if (slice_is(c->name, "class")) {
                    plain_class = c->value.kind == EXPR_IDENT;
                    break;
                }
            bool delete_row = false;
            EACH (x, a)
                delete_row |= slice_is(x->name, "delete");
            bool class_left = left || !here.some || !plain_class || in_svg || slice_is(tag, "svg")
                              || grouped != GROUPED_NO || yielding || slice_is(tag, "button")
                              || slice_is(tag, "audio") || delete_row;
            struct slice_ast_attr_list_pair_option chosen = {};
            if (!class_left) {
                struct slice_ast_attr_list_pair_option chosen_rows = {};
                struct lower_error class_error = {};
                if (class_rows(a, read_of_style, (void *)file, (struct generated_style_id_expr_pair_list){},
                               &chosen_rows, &class_error))
                    chosen = chosen_rows;
            }
            bool judged = false;
            if (chosen.some) {
                struct ast_attr_list joined = {};
                struct ast_attr_list plain = {};
                EACH (r, chosen.value.second) {
                    PUSH(&joined, *r);
                    PUSH(&plain, *r);
                }
                EACH (r, own)
                    PUSH(&joined, *r);
                EACH (r, a)
                    if (!slice_is(r->name, "class"))
                        PUSH(&plain, *r);
                struct ast_attr_list_option boxed_rows = {};
                struct lower_error joined_error = {};
                struct slice_option styled = {};
                struct lower_error styled_error = {};
                judged = box_transform_lower(tag, in_svg, joined, false, &boxed_rows, &joined_error)
                         && !boxed_rows.some && grouped_style(tag, plain, &styled, &styled_error)
                         && !styled.some;
            }
            if (!judged) {
                struct slice_list names = scan_class_names(a);
                EACH (name, names) {
                    struct ast_attr_list_option style = read_of_style_of(file, *name);
                    if (style.some)
                        EACH (r, style.value)
                            syntax_span_set_add(&unjudged, r->span);
                }
            }
            struct syntax_span_list tried = {};
            struct syntax_span_list pushed = {};
            if (judged) {
                for (uint32_t index = 0; index < chosen.value.second.count; index++) {
                    const struct ast_attr *r = &chosen.value.second.at[index];
                    if (native_refused(cx, tag, r).some) {
                        syntax_span_set_add(&unjudged, r->span);
                        continue;
                    }
                    PUSH(&tried, r->span);
                    struct types_ty_typing_pair_option computed = {};
                    if (!read_of_computed(r, here, &computed))
                        continue;
                    struct fonts_option row_fonts = {};
                    if (!read_of_row_fonts(file, a, children.count != 0, declared, &fonts, r->name,
                                           &row_fonts))
                        continue;
                    PUSH(&pushed, r->span);
                    PUSH(&rows, ((struct rows_said){.attr = *r,
                                                    .fonts = row_fonts,
                                                    .computed = computed,
                                                    .within = within,
                                                    .element = read_of_order(lowered, node),
                                                    .index = index,
                                                    .order = read_of_order(lowered, node)}));
                }
            }
            EACH (s, pushed)
                syntax_span_set_add(&style_judged, *s);
            EACH (s, tried)
                if (!read_of_span_in(&pushed, *s))
                    syntax_span_set_add(&style_left, *s);
            bool inside = svg || slice_is(tag, "svg");
            left = left || (grouped == GROUPED_ROW && messages_folds(node, declaration_arms));
            // A grouped list's sections, and a section's body there.
            if (grouped == GROUPED_SECTIONS && slice_is(tag, "section"))
                grouped = GROUPED_ROW;
            else if (slice_is(tag, "list") && scan_grouped_list(file, tag, a))
                grouped = GROUPED_SECTIONS;
            else
                grouped = GROUPED_NO;
            // A list `grouped::style` refuses is lowered no further: its children are the build's.
            left = left || (slice_is(tag, "list") && scan_grouped_refused(file, tag, a));
            struct scan_around inner = {.svg = inside,
                                        .parent = {true, tag},
                                        .typing = here,
                                        .left = left,
                                        .within = within,
                                        .grouped = grouped,
                                        .yielding = yielding};
            EACH (c, children)
                PUSH(&stack, ((struct read_of_entry){c, inner}));
            break;
        }
        // An `if`'s arms push a frame binding nothing, as lowering's do.
        case AST_NODE_WHEN: {
            scan_leave_expr(&read.uses_left, &node->when.cond);
            struct scan_around arm = around;
            arm.typing = read_of_pushed_none(here);
            EACH (c, node->when.then)
                PUSH(&stack, ((struct read_of_entry){c, arm}));
            EACH (c, node->when.otherwise)
                PUSH(&stack, ((struct read_of_entry){c, arm}));
            break;
        }
        // A `for`'s item, and its position when named, typed as lowering types them from the list's
        // type; a `match`'s binding in its `some` arm, and the frame its `none` arm pushes.
        case AST_NODE_EACH: {
            scan_leave_expr(&read.uses_left, &node->each.list);
            scan_leave_expr(&read.uses_left, &node->each.key);
            struct typing_option typing_of_each = {};
            if (here.some) {
                struct types_ty_option list = rows_typed(&node->each.list, &here.value);
                if (list.some) {
                    struct read_of_each frame = {node->each.var, node->each.index, list.value};
                    typing_of_each =
                        (struct typing_option){true, typing_pushed(&here.value, read_of_push_each, &frame)};
                }
            }
            struct scan_around bound = around;
            bound.typing = typing_of_each;
            EACH (c, node->each.body)
                PUSH(&stack, ((struct read_of_entry){c, bound}));
            break;
        }
        // A subject whose type isn't known by its form leaves the whole region untyped, the `none` arm too.
        case AST_NODE_MATCH: {
            scan_leave_expr(&read.uses_left, &node->match.subject);
            struct types_ty_option subject = {};
            if (here.some)
                subject = rows_typed(&node->match.subject, &here.value);
            struct scan_around some_arm = around;
            struct scan_around none_arm = around;
            some_arm.typing = (struct typing_option){};
            none_arm.typing = (struct typing_option){};
            if (here.some && subject.some) {
                struct read_of_some frame = {node->match.some.first, subject.value};
                some_arm.typing =
                    (struct typing_option){true, typing_pushed(&here.value, read_of_push_some, &frame)};
                none_arm.typing =
                    (struct typing_option){true, typing_pushed(&here.value, read_of_push_none, NULL)};
            }
            EACH (c, node->match.some.second)
                PUSH(&stack, ((struct read_of_entry){c, some_arm}));
            EACH (c, node->match.none)
                PUSH(&stack, ((struct read_of_entry){c, none_arm}));
            break;
        }
        case AST_NODE_MATCH_ARMS: {
            scan_leave_expr(&read.uses_left, &node->match_arms.subject);
            const struct outcome_subject *outcome = node->match_arms.outcome;
            if (outcome && outcome->gate)
                scan_leave_expr(&read.uses_left, outcome->gate);
            struct scan_around arm_ctx = around;
            arm_ctx.typing = read_of_pushed_none(here);
            EACH (arm, node->match_arms.arms)
                EACH (c, arm->body)
                    PUSH(&stack, ((struct read_of_entry){c, arm_ctx}));
            break;
        }
        // A view-local `let` types its name as lowering types the value.
        case AST_NODE_LET: {
            scan_leave_expr(&read.uses_left, &node->let.value);
            struct scan_around let_ctx = around;
            let_ctx.typing = (struct typing_option){};
            if (here.some) {
                struct types_ty_option ty = rows_typed(&node->let.value, &here.value);
                struct types_ty value_ty = ty.some ? ty.value : (struct types_ty){TYPES_TY_UNKNOWN};
                struct read_of_let frame = {node->let.name, value_ty};
                let_ctx.typing =
                    (struct typing_option){true, typing_pushed(&here.value, read_of_push_let, &frame)};
            }
            EACH (c, node->let.body)
                PUSH(&stack, ((struct read_of_entry){c, let_ctx}));
            break;
        }
        case AST_NODE_WITH_STYLE: {
            read_of_attrs(&read, node->with_style.attrs);
            EACH (c, node->with_style.body)
                PUSH(&stack, ((struct read_of_entry){c, around}));
            break;
        }
        case AST_NODE_SECTION: {
            read_of_attrs(&read, node->section.attrs);
            if (node->section.when.some)
                scan_leave_expr(&read.uses_left, &node->section.when.value);
            EACH (c, node->section.body)
                PUSH(&stack, ((struct read_of_entry){c, around}));
            break;
        }
        // An uninlined `use` is lowering's refusal, its children never lowered.
        case AST_NODE_USE:
        case AST_NODE_CHILDREN:
        case AST_NODE_EMPTY:
        case AST_NODE_HOLE:
        case AST_NODE_SLOT:
            break;
        }
    }

    // A style row applied where the check leaves class rows to the build is the build's everywhere.
    RETAIN(r, &rows, r->element == 0 || !syntax_span_set_has(unjudged, r->attr.span));
    // A style row is the build's unless judged at every element that applies it.
    EACH (s, scan_declarations(file, root))
        EACH (r, (*s)->attrs)
            if (!syntax_span_set_has(style_judged, r->span) || syntax_span_set_has(style_left, r->span)
                || syntax_span_set_has(unjudged, r->span))
                scan_leave(&read.uses_left, r);

    // A judged row naming a role by another of its names reads the token overriding it.
    struct slice_set seen = {};
    EACH (r, rows) {
        struct slice_syntax_span_bool_triple_list found = {};
        EACH (e, expr_walk(&r->attr.value))
            scan_strings(*e, false, &found);
        EACH (f, found) {
            if (!slice_set_add(&seen, f->first))
                continue;
            EACH (w, scan_words(f->first)) {
                struct u8_slice_pair_option role = theme_role_named(*w);
                if (role.some && !slice_equal(role.value.second, *w))
                    slice_set_add(&read.uses_left.words, *w);
            }
        }
    }

    // A colour keyframe folds its tokens as a row does, through a palette function's template.
    struct slice_set folded = {};
    EACH (k, file->keyframes)
        EACH (f, k->frames)
            EACH (a, f->attrs) {
                scan_leave(&read.uses_left, a);
                if (scan_colour_attr(a->name)) {
                    struct slice_option text = keyframes_constant(&a->value, file->fns);
                    if (text.some) {
                        EACH (w, scan_words(text.value))
                            slice_set_add(&folded, *w);
                        PUSH(&read.literals,
                             ((struct slice_syntax_span_bool_triple){text.value, a->span, true}));
                    }
                }
            }

    // A computed row may read a `fn`, a state, a derive or what an action assigns: their literals too.
    EACH (f, file->fns)
        read_of_loose(&read, &f->body);
    EACH (b, root->derives)
        read_of_loose(&read, &b->expr);
    EACH (b, root->states)
        read_of_loose(&read, &b->expr);
    EACH (a, root->actions)
        scan_stmts(a->body, read_of_loose, &read);

    // A literal is kept once per strictness: the first one stays.
    struct slice_set seen_strict = {};
    struct slice_set seen_lax = {};
    uint32_t kept = 0;
    for (uint32_t i = 0; i < read.literals.count; i++) {
        struct slice_syntax_span_bool_triple *literal = &read.literals.at[i];
        struct slice_set *seen_kind = literal->third ? &seen_strict : &seen_lax;
        if (!slice_set_add(seen_kind, literal->first))
            continue;
        read.literals.at[kept++] = *literal;
    }
    read.literals.count = kept;

    struct slice_set roles = {};
    EACH (w, read.uses_left.words) {
        struct u8_slice_pair_option role = theme_role_named(*w);
        if (role.some)
            slice_set_add(&roles, role.value.second);
    }
    struct scan_read out = {};
    out.literals = read.literals;
    out.computed = read.computed;
    out.computed_measure = read.computed_measure;
    out.folded = folded;
    out.rows = rows;
    out.left = read.uses_left;
    out.left.roles = roles;
    return out;
}
