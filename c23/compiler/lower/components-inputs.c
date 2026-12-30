// contract/lower/src/components_inputs.rs
#include "lower.h"

static void components_inputs_normalize_lifted_idents(
    struct expr *value, struct slice_option (*lifted)(void *context, struct slice), void *context);
static uint64_t components_inputs_style_bucket(const struct expr *value);

// The key of the leaf cache: a candidate's check and the literal or name it was checked with.
struct style_check_leaf {
    struct style_check check;
    struct style_leaf leaf;
};
// The key of the expression cache: a candidate's check and the bucket of an expression.
struct style_check_bucket {
    struct style_check check;
    uint64_t bucket;
};
// An expression seen in a bucket, and whether its check failed.
struct expr_fails {
    struct expr value;
    bool fails;
};
LIST(expr_fails_list, struct expr_fails);

static int components_inputs_leaf_order(const void *a, const void *b) {
    const struct style_check_leaf *x = a, *y = b;
    int order = style_check_compare(&x->check, &y->check);
    return order ? order : style_leaf_compare(&x->leaf, &y->leaf);
}

static int components_inputs_bucket_order(const void *a, const void *b) {
    const struct style_check_bucket *x = a, *y = b;
    int order = style_check_compare(&x->check, &y->check);
    if (order)
        return order;
    return (x->bucket > y->bucket) - (x->bucket < y->bucket);
}

MAP(style_check_leaf_map, struct style_check_leaf, bool, components_inputs_leaf_order);
MAP(style_check_bucket_map, struct style_check_bucket, struct expr_fails_list,
    components_inputs_bucket_order);

// The name and type of the first declaration that a span holds.
struct first_name {
    struct slice name;
    const struct types_ty *ty;
};
MAP(first_name_map, struct syntax_span, struct first_name, syntax_span_order);

// What `expanded_style_refusals` needs to name a lifted identifier.
struct lifted_names {
    bool has_lifted;
    const struct ast_component *root;
    const struct types_scope *scope;
    struct first_name_map first_names;
};

// components_inputs.rs:33-56
static struct ast_attr_list_option components_inputs_style_of(void *context, struct slice name) {
    struct slice_ast_attr_list_map *styles = context;
    struct ast_attr_list *rows = slice_ast_attr_list_map_get(*styles, name);
    return rows ? (struct ast_attr_list_option){true, *rows} : (struct ast_attr_list_option){};
}

// components_inputs.rs:33-56
static bool components_inputs_user_select(const struct ast_attr *row) {
    return slice_is(row->name, "user-select")
           && !(row->value.kind == EXPR_STR && slice_is(row->value.str.text, "none"));
}

// components_inputs.rs:33-56
static bool components_inputs_text_selects(const struct ast_node *node,
                                           struct slice_ast_attr_list_map *styles) {
    if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "text"))
        return false;
    struct ast_attr_list attrs = node->element.attrs;
    bool menu = false;
    EACH (a, attrs)
        menu |= slice_is(a->name, "contextmenu");
    if (!menu)
        return false;
    struct slice_ast_attr_list_pair_option class = {};
    struct lower_error error = {};
    if (!class_rows(attrs, components_inputs_style_of, styles, (struct generated_style_id_expr_pair_list){},
                    &class, &error))
        return true;
    struct ast_attr_list rows = class.some ? class.value.second : (struct ast_attr_list){};
    EACH (a, attrs)
        if (components_inputs_user_select(a))
            return true;
    EACH (row, rows)
        if (components_inputs_user_select(row))
            return true;
    return false;
}

// Whether AppKit decides from the caller's action to show the menu of a text in `c`.
// components_inputs.rs:33-56
bool components_inputs_text_menu_needs_caller(const struct ast_component *c,
                                              const struct component_types *types,
                                              struct slice_ast_attr_list_map styles) {
    bool action = false;
    EACH (ty, types->props)
        action |= ty->kind == TYPES_TY_ACTION;
    if (!action)
        return false;
    EACH (node, ast_node_walk(c->view))
        if (components_inputs_text_selects(*node, &styles))
            return true;
    return false;
}

// Whether the expression reads a bare name (`Expr::Ident`) anywhere in it.
static bool components_inputs_reads_input(const struct expr *value) {
    EACH (e, expr_walk(value))
        if ((*e)->kind == EXPR_IDENT)
            return true;
    return false;
}

// Whether a style result of the expression reads a bare name: `style_results(value).flat_map(walk)`.
static bool components_inputs_operand_reads_input(const struct expr *value) {
    EACH (r, components_frames_style_results(value))
        if (components_inputs_reads_input(*r))
            return true;
    return false;
}

// Whether a positional argument that reads a name lands on a prop that does not take a plain value,
// and for a symbol prop, is not a literal symbol.
static bool components_inputs_positional_input(struct slice tag, const struct expr *value,
                                               struct slice_types_ty_ref_map props,
                                               struct slice_expr_ref_map derives) {
    struct tag_option found = tags_tag(tag);
    if (!found.some || !found.value.positional.some)
        return false;
    struct prop_syntax syntax = prop_syntax(tag, found.value.positional.value);
    bool fires = true;
    switch (syntax.kind) {
    case PROP_SYNTAX_VALUE:
        fires = false;
        break;
    case PROP_SYNTAX_SYMBOL:
        fires = !components_frames_is_non_literal_symbol_expr(value, props, derives);
        break;
    default:
        break;
    }
    return fires && components_inputs_reads_input(value);
}

// components_inputs.rs:58-253
struct shared_inputs_option components_inputs_shared_inputs(
    const struct ast_component *c, const struct component_types *types, const struct types *all,
    const struct ast_file *file, struct slice_slice_list_map (*family_tokens)(void *context), void *context,
    struct bool_bool_pair arg5, struct slice_ast_attr_list_map styles) {
    bool keep_ids = arg5.first, strict = arg5.second;
    if (components_inputs_text_menu_needs_caller(c, types, styles))
        return (struct shared_inputs_option){};
    struct shared_inputs inputs = {};
    struct slice_types_ty_ref_map props = {};
    struct syntax_ast_param_ref_list params = components_component_inputs(c);
    for (uint32_t i = 0; i < params.count && i < types->props.count; i++)
        slice_types_ty_ref_map_put(&props, params.at[i]->name, &types->props.at[i]);
    struct slice_expr_ref_map derives = {};
    EACH (d, c->derives)
        slice_expr_ref_map_put(&derives, d->name, &d->expr);
    // A colour shows a state's start value, so it reads what that value reads.
    struct slice_expr_ref_map sources = slice_expr_ref_map_clone(derives);
    EACH (s, c->states)
        slice_expr_ref_map_put(&sources, s->name, &s->expr);
    struct types_scope scope = {};
    bool scope_ready = false;

    EACH (node, ast_node_walk(c->view)) {
        // The rows of `with style` land on elements, so they pass the same check.
        struct slice tag = {};
        struct expr_list positional = {};
        struct ast_attr_list attrs = {};
        if ((*node)->kind == AST_NODE_ELEMENT) {
            tag = (*node)->element.tag;
            positional = (*node)->element.positional;
            attrs = (*node)->element.attrs;
        } else if ((*node)->kind == AST_NODE_WITH_STYLE && strict) {
            attrs = (*node)->with_style.attrs;
        } else {
            continue;
        }
        if (FIRST(positional) && components_inputs_positional_input(tag, FIRST(positional), props, derives))
            return (struct shared_inputs_option){};
        EACH (a, attrs) {
            // The web publisher counts literal targets after substituting the caller's props.
            // A shared declaration would hide repeated IDs from that check.
            if (keep_ids && slice_is(a->name, "id"))
                return (struct shared_inputs_option){};
            if (a->value.kind == EXPR_STR || a->value.kind == EXPR_NUMBER || a->value.kind == EXPR_BOOL
                || a->value.kind == EXPR_NONE)
                continue;
            struct slice name = a->name;
            struct slice_slice_pair_option state = state_of(a->name);
            if (state.some) {
                if (states_literal_rows(state.value.first) && components_inputs_reads_input(&a->value))
                    return (struct shared_inputs_option){};
                name = state.value.second;
            }
            bool literal = valued_requires_authored_value(name)
                           || slice_in(name, "a11y-merge", "-exact-safe-area-extend", "accept")
                           || (slice_is(name, "type") && !controls_text_input_type(&a->value));
            if (literal && components_inputs_reads_input(&a->value))
                return (struct shared_inputs_option){};
            struct attr_target_option found = tags_attr(name);
            if (!found.some)
                continue;
            struct attr_target target = found.value;
            switch (target.kind) {
            case ATTR_TARGET_PROP:
            case ATTR_TARGET_INVERTED_BOOL_PROP: {
                enum generated_prop_id prop =
                    target.kind == ATTR_TARGET_PROP ? target.prop : target.inverted_bool_prop;
                struct prop_syntax syntax = prop_syntax(name, prop);
                if (syntax.kind == PROP_SYNTAX_VALUE || !components_inputs_operand_reads_input(&a->value))
                    continue;
                bool aria_ok = syntax.kind == PROP_SYNTAX_ARIA_BOOL
                               || (syntax.kind == PROP_SYNTAX_ARIA_WORDS
                                   && prop_value_aria_takes_bool(syntax.aria_words.second));
                if (!aria_ok)
                    return (struct shared_inputs_option){};
                // A constant derive can inline to a string that needs checking or rewriting.
                struct slice_set_option reads = components_frames_style_prop_reads(&a->value, derives);
                if (!reads.some || reads.value.count == 0)
                    return (struct shared_inputs_option){};
                EACH (id, reads.value) {
                    const struct types_ty **ty = slice_types_ty_ref_map_get(props, *id);
                    if (!ty || (*ty)->kind != TYPES_TY_BOOL)
                        return (struct shared_inputs_option){};
                }
                // Label extraction skips a literal aria-hidden=true after substitution.
                if (slice_is(name, "aria-hidden") && a->value.kind == EXPR_IDENT)
                    inputs.hidden_prop = true;
                continue;
            }
            case ATTR_TARGET_STYLES:
            case ATTR_TARGET_FLEX:
            case ATTR_TARGET_SHORTHAND:
                break;
            default:
                continue;
            }
            enum style_syntax syntax = style_syntax(&target);
            if ((syntax != STYLE_SYNTAX_VALUE || props.count)
                && components_inputs_operand_reads_input(&a->value)) {
                bool colour = target.kind == ATTR_TARGET_STYLES && values_scheme_colours(target.styles);
                struct slice_set_option read =
                    components_frames_style_prop_reads(&a->value, colour ? sources : derives);
                if (syntax != STYLE_SYNTAX_VALUE
                    && !(syntax == STYLE_SYNTAX_SIDES && read.some
                         && components_frames_is_numeric_only_sides_expr(&a->value, props, read.value)))
                    return (struct shared_inputs_option){};
                bool number_props = false;
                if (read.some) {
                    number_props = true;
                    EACH (id, read.value) {
                        const struct types_ty **ty = slice_types_ty_ref_map_get(props, *id);
                        if (ty && (*ty)->kind != TYPES_TY_NUMBER)
                            number_props = false;
                    }
                }
                if (!number_props) {
                    if (!scope_ready) {
                        scope = types_scope_for_probe(types_component_scope(all, c, types));
                        scope_ready = true;
                    }
                    struct types_ty ty = {};
                    struct type_error error = {};
                    if (inference_infer(&a->value, &scope, &all->shapes, &ty, &error)
                        && ty.kind == TYPES_TY_NUMBER) {
                        inputs.number_within = true;
                    } else if (target.kind == ATTR_TARGET_STYLES && read.some) {
                        struct slice_option prop =
                            components_svg_tint_direct_svg_tint_prop(tag, a, target.styles, props, derives);
                        if (!prop.some)
                            return (struct shared_inputs_option){};
                        slice_set_add(&inputs.tint_props, prop.value);
                    } else {
                        return (struct shared_inputs_option){};
                    }
                }
            }
            if (target.kind == ATTR_TARGET_STYLES) {
                // Inline lowering resolves the element's family, including a class's
                // family, before validating literal weights and styles.
                bool font_row = false;
                EACH (row, target.styles)
                    font_row |=
                        *row == GENERATED_STYLE_ID_FONT_WEIGHT || *row == GENERATED_STYLE_ID_FONT_STYLE;
                if (file->fonts.count && font_row
                    && components_frames_bundled_family(file, family_tokens(context), attrs))
                    return (struct shared_inputs_option){};
                syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map_put(
                    &inputs.styles, (struct syntax_span_slice_pair){a->span, a->name},
                    (struct slice_generated_style_id_list_bool_triple){c->name, target.styles, false});
            }
            // Inline lowering checks each part of a shorthand chosen by a branch; a branch on
            // the system's scheme is refused there as it is for a longhand colour.
            if (target.kind == ATTR_TARGET_SHORTHAND && a->value.kind == EXPR_TERNARY) {
                struct generated_style_id_list rows = shorthands_rows(name);
                if (values_scheme_colours(rows))
                    syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map_put(
                        &inputs.styles, (struct syntax_span_slice_pair){a->span, a->name},
                        (struct slice_generated_style_id_list_bool_triple){c->name, rows, true});
            }
        }
    }
    if (inputs.hidden_prop && a11y_merge_needs_pass(c->view))
        return (struct shared_inputs_option){};
    if (inputs.tint_props.count && !components_svg_tint_is_self_contained_svg_component(c))
        return (struct shared_inputs_option){};
    return (struct shared_inputs_option){true, inputs};
}

// Mixes the bytes of a value into a hash (FNV-1a).
static uint64_t components_inputs_mix(uint64_t hash, const void *at, size_t size) {
    const unsigned char *bytes = at;
    for (size_t i = 0; i < size; i++)
        hash = (hash ^ bytes[i]) * 1099511628211ull;
    return hash;
}

// The bits of a double, as `f64::to_bits`.
static uint64_t components_inputs_bits(double n) {
    uint64_t bits;
    memcpy(&bits, &n, sizeof bits);
    return bits;
}

// components_inputs.rs:264-274
static void components_inputs_normalize_lifted_idents(
    struct expr *value, struct slice_option (*lifted)(void *context, struct slice), void *context) {
    if (value->kind == EXPR_IDENT) {
        struct slice_option first = lifted(context, value->ident.name);
        if (first.some)
            value->ident.name = first.value;
        return;
    }
    EACH (child, expr_operands_mut(value))
        components_inputs_normalize_lifted_idents(*child, lifted, context);
}

// Group expansions by their literals and names. Only equal expressions share a check, even when
// different patterns fall in the same bucket.
// components_inputs.rs:278-294
static uint64_t components_inputs_style_bucket(const struct expr *value) {
    uint64_t hash = 14695981039346656037ull;
    EACH (e, expr_walk(value)) {
        hash = components_inputs_mix(hash, &(*e)->kind, sizeof(*e)->kind);
        switch ((*e)->kind) {
        case EXPR_NUMBER: {
            uint64_t bits = components_inputs_bits((*e)->number.value);
            hash = components_inputs_mix(hash, &bits, sizeof bits);
            break;
        }
        case EXPR_BOOL:
            hash = components_inputs_mix(hash, &(*e)->bool_.value, sizeof(*e)->bool_.value);
            break;
        case EXPR_STR:
            hash = components_inputs_mix(hash, (*e)->str.text.at, (*e)->str.text.length);
            break;
        case EXPR_IDENT:
            hash = components_inputs_mix(hash, (*e)->ident.name.at, (*e)->ident.name.length);
            break;
        case EXPR_CALL:
            hash = components_inputs_mix(hash, (*e)->call.name.at, (*e)->call.name.length);
            break;
        case EXPR_MEMBER:
            hash = components_inputs_mix(hash, (*e)->member.field.at, (*e)->member.field.length);
            break;
        case EXPR_BINARY:
            hash = components_inputs_mix(hash, &(*e)->binary.op, sizeof(*e)->binary.op);
            break;
        case EXPR_UNARY:
            hash = components_inputs_mix(hash, &(*e)->unary.op, sizeof(*e)->unary.op);
            break;
        default:
            break;
        }
    }
    return hash;
}

// Clears the spans of an expression, so that equal expressions compare equal wherever they stand.
static void components_inputs_clear_span(void *context, struct syntax_span *span) {
    (void)context;
    *span = (struct syntax_span){};
}

// The descriptor `name` of a colour profile: the first non-empty text of that name.
static struct slice_option components_inputs_descriptor(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name) && a->value.kind == EXPR_STR && a->value.str.text.length)
            return (struct slice_option){true, a->value.str.text};
    return (struct slice_option){};
}

// The declarations of the file's colour profiles, as (name, source, rendering intent).
static struct slice_slice_slice_triple_list components_inputs_profile_rows(const struct ast_file *file) {
    struct slice_slice_slice_triple_list rows = {};
    EACH (p, file->color_profiles) {
        struct slice_option src = components_inputs_descriptor(p->attrs, TEXT("src"));
        if (!src.some)
            continue;
        struct slice_option intent = components_inputs_descriptor(p->attrs, TEXT("rendering-intent"));
        PUSH(&rows, {p->name, src.value, intent.some ? intent.value : TEXT("relative-colorimetric")});
    }
    return rows;
}

// The name and type of the declaration that a lifted identifier refers to. Its first use of a span
// keeps its name, and a use with another type does not take it.
static struct slice_option components_inputs_lifted(void *context, struct slice name) {
    struct lifted_names *s = context;
    if (!s->has_lifted || slice_find(name, TEXT("#"), 0) == NONE)
        return (struct slice_option){};
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(s->scope, name);
    if (!found.some)
        return (struct slice_option){};
    struct ref binding = found.value.first;
    const struct types_ty *ty = found.value.second;
    struct slice decl_name = {};
    struct syntax_span span = {};
    switch (binding.kind) {
    case REF_SLOT:
        decl_name = s->root->states.at[binding.slot].name;
        span = s->root->states.at[binding.slot].span;
        break;
    case REF_RESOURCE:
        decl_name = s->root->resources.at[binding.resource].name;
        span = s->root->resources.at[binding.resource].span;
        break;
    case REF_MUTATION:
        decl_name = s->root->mutations.at[binding.mutation].name;
        span = s->root->mutations.at[binding.mutation].span;
        break;
    default:
        return (struct slice_option){};
    }
    bool fresh = false;
    struct first_name *first = first_name_map_entry(&s->first_names, span, &fresh);
    if (fresh)
        *first = (struct first_name){decl_name, ty};
    if (!types_ty_equal(first->ty, ty))
        return (struct slice_option){};
    return (struct slice_option){true, first->name};
}

// Whether the check of a style value fails: a shorthand's colour by branching on the scheme, or the
// value's type checked against the row.
static bool components_inputs_style_fails(struct lower_cx *cx, const struct types_scope *scope,
                                          const struct types *types, const struct ast_attr *a,
                                          struct generated_style_id_list rows, bool shorthand) {
    struct lower_error error = {};
    if (shorthand)
        return !values_scheme_colour(a, rows, &error);
    struct types_ty ty = {};
    struct type_error type_error = {};
    if (!inference_infer(&a->value, scope, &types->shapes, &ty, &type_error))
        ty = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
    return !values_check_style_value(cx, a, rows, &ty, (struct font_use_list){}, scope, &types->shapes,
                                     &error);
}

// components_inputs.rs:305-447
struct slice_set components_inputs_expanded_style_refusals(
    const struct ast_file *file, const struct types *types, const struct expanded *expanded,
    struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map candidates,
    const struct folding *(*folding)(void *context), void *context) {
    struct slice_set refused = {};
    if (candidates.count == 0)
        return refused;
    // Lowering declares these with the design, after admission: bind this file's own
    // profiles, axes and tokens, never what an earlier compile on this thread left.
    struct declaration_scope profiles = profiled_declarations(components_inputs_profile_rows(file));
    struct lower_cx cx = {};
    theme_bind_axes(&cx, file);
    // The theme scope binds a thread-local until it is dropped, so it lives to the end of the function.
    struct theme_scope_slice_measure_kind_pair_list_pair theme =
        theme_lint_scope_folded(&cx, file, folding(context));
    const struct ast_component *root = &expanded->root;
    // Use one representative name per typed declaration. A view binder or
    // another component's declaration can have the same written name.
    struct types_scope scope =
        types_scope_for_probe(types_component_scope(types, root, &types->components.at[0]));
    struct lifted_names lifted = {components_frames_has_lifted(expanded), root, &scope, {}};
    struct style_check_leaf_map leaves = {};
    struct style_check_bucket_map expressions = {};

    EACH (node, ast_node_walk(root->view)) {
        struct ast_attr_list attrs = {};
        if ((*node)->kind == AST_NODE_ELEMENT)
            attrs = (*node)->element.attrs;
        else if ((*node)->kind == AST_NODE_WITH_STYLE)
            attrs = (*node)->with_style.attrs;
        else
            continue;
        EACH (a, attrs) {
            struct syntax_span_slice_pair candidate_key = {a->span, a->name};
            struct slice_generated_style_id_list_bool_triple *candidate =
                syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map_get(candidates,
                                                                                         candidate_key);
            if (!candidate)
                continue;
            struct slice name = candidate->first;
            struct generated_style_id_list rows = candidate->second;
            bool shorthand = candidate->third;
            if (slice_set_has(refused, name))
                continue;
            struct style_check key = {a->name, a->written, rows, shorthand, {}};
            bool site = !types_shapes_site_independent(&types->shapes, &a->value);
            key.site = site ? (struct syntax_span_option){true, a->span} : (struct syntax_span_option){};

            bool has_leaf = true;
            struct style_leaf leaf = {};
            switch (a->value.kind) {
            case EXPR_NUMBER:
                leaf = (struct style_leaf){STYLE_LEAF_NUMBER,
                                           .number = components_inputs_bits(a->value.number.value)};
                break;
            case EXPR_STR:
                leaf = (struct style_leaf){STYLE_LEAF_STRING, .string = a->value.str.text};
                break;
            case EXPR_BOOL:
                leaf = (struct style_leaf){STYLE_LEAF_BOOL, .bool_ = a->value.bool_.value};
                break;
            case EXPR_IDENT: {
                struct slice_option lifted_name = components_inputs_lifted(&lifted, a->value.ident.name);
                leaf = (struct style_leaf){STYLE_LEAF_IDENT, .ident = lifted_name.some ? lifted_name.value
                                                                                       : a->value.ident.name};
                break;
            }
            default:
                has_leaf = false;
                break;
            }

            bool fails = false;
            if (has_leaf) {
                struct style_check_leaf probe = {key, leaf};
                bool *known = style_check_leaf_map_get(leaves, probe);
                if (known) {
                    fails = *known;
                } else {
                    fails = components_inputs_style_fails(&cx, &scope, types, a, rows, shorthand);
                    style_check_leaf_map_put(&leaves, probe, fails);
                }
            } else {
                struct expr value = expr_clone(&a->value);
                expr_visit_spans(&value, components_inputs_clear_span, nullptr);
                if (lifted.has_lifted)
                    components_inputs_normalize_lifted_idents(&value, components_inputs_lifted, &lifted);
                struct style_check_bucket bucket = {key, components_inputs_style_bucket(&value)};
                struct expr_fails_list *seen = style_check_bucket_map_entry(&expressions, bucket, nullptr);
                bool cached = false;
                EACH (other, *seen) {
                    if (expr_equal(&other->value, &value)) {
                        fails = other->fails;
                        cached = true;
                        break;
                    }
                }
                if (!cached) {
                    fails = components_inputs_style_fails(&cx, &scope, types, a, rows, shorthand);
                    PUSH(seen, {value, fails});
                }
            }
            if (fails)
                slice_set_add(&refused, name);
        }
    }
    theme_scope_drop(&theme.first);
    declaration_scope_drop(&profiles);
    return refused;
}
