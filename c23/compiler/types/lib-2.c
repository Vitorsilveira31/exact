// contract/types/src/lib.rs
#include "types.h"

// lib.rs:768-790
bool types_ascribe(const struct types_ty *t, const struct expr *expr, const struct type_expr *declared,
                   const struct types_shapes *shapes, struct syntax_span span,
                   const struct types_scope *scope, struct types_ty *out, struct type_error *error) {
    // Defaults, providers and arguments are checked at their own sites.
    // Rechecking a read here would report a bad provider as a bad prop too.
    struct types_ty *input = syntax_span_types_ty_map_get(shapes->defaulted_inputs, type_expr_span(declared));
    if (input) {
        *out = types_ty_clone(input);
        return true;
    }
    struct types_ty resolved;
    if (!types_shapes_resolve(shapes, declared, &resolved, error))
        return false;
    struct types_ty_option fit = types_fits(&resolved, t, expr, scope, shapes);
    if (fit.some) {
        *out = fit.value;
        return true;
    }
    return sink_err(TEXT("type-prop"),
                    format("this argument is `{}`, where the prop is declared `{}`", types_ty_text(t),
                           types_ty_text(&resolved)),
                    span, error);
}

// lib.rs:793-801
struct types_ty_option types_fits(const struct types_ty *declared, const struct types_ty *t,
                                  const struct expr *expr, const struct types_scope *scope,
                                  const struct types_shapes *shapes) {
    if (!enums_accepts_expr(declared, expr, t, scope, shapes))
        return (struct types_ty_option){};
    if (types_ty_contains_enum(declared) || types_ty_contains_list_maximum(declared))
        return (struct types_ty_option){true, types_ty_clone(declared)};
    struct types_ty_option unified = types_ty_unify(declared, t);
    if (!unified.some)
        UNREACHABLE("accepted types unify");
    return unified;
}

// The shape field whose type does not resolve, named in the refusal.
struct field_site {
    const struct ast_shape_decl *shape;
    const struct ast_field *field;
};

static struct slice field_site_text(void *context) {
    const struct field_site *site = context;
    return format("field `{}` of shape `{}`", site->field->name, site->shape->name);
}

// The parameter of a `fn` whose type does not resolve, named in the refusal.
struct param_site {
    const struct syntax_ast_param *param;
    const struct fn_decl *fn;
};

static struct slice param_site_text(void *context) {
    const struct param_site *site = context;
    return format("parameter `{}` of `fn {}`", site->param->name, site->fn->name);
}

struct fn_site {
    const struct fn_decl *fn;
};

static struct slice result_site_text(void *context) {
    const struct fn_site *site = context;
    return format("the result of `fn {}`", site->fn->name);
}

// lib.rs:806-965
bool types_check_declarations(const struct ast_file *file, struct strings_strings *strings,
                              struct types_shapes *out, struct type_error *error) {
    struct types_shapes shapes = types_shapes_default();
    shapes.strings = strings;
    shapes.view_events = slice_slice_slice_list_map_shared_map_clone(file->view_events);
    shapes.track_list_maxima = list_maximum_declared_in(file);
    shapes.media_viewport = vnext_media_viewport(file);
    shapes.taken = bounds_taken(file);
    shapes.call_scopes = u32_slice_slice_pair_list_map_clone(file->call_scopes);
    EACH (c, file->components) {
        EACH (a, c->actions) {
            bool fresh;
            struct slice *owner = slice_slice_map_entry(&shapes.actions, a->name, &fresh);
            if (fresh)
                *owner = c->name;
        }
    }
    shadows_declare(file, &shapes);
    EACH (s, file->sounds)
        slice_set_add(&shapes.sounds, s->source);
    EACH (m, file->modules) {
        if (m->kind == MODULE_DECL_MODULE_KIND_SEND && !m->answers.some)
            slice_set_add(&shapes.effects, m->name);
    }
    if (!routes_declare(file, &shapes, error))
        return false;
    selection_declare(file, &shapes);
    geometry_declare(file, &shapes);
    geometry_declare_grapheme(file, &shapes);
    decorations_declare(&shapes);
    text_ranges_declare(file, &shapes);
    failure_declare(&shapes);
    EACH (s, file->shapes) {
        if (slice_slice_types_ty_pair_list_map_has(shapes.map, s->name)) {
            // A compiler-declared shape (`Geometry`, `Failure`, `Router`, …) is not a second declaration
            // of the app's own.
            struct slice message =
                slice_set_has(shapes.declared, s->name)
                    ? format("shape `{}` declared twice", s->name)
                    : format("`{}` is a shape the compiler declares; name the app's shape another way",
                             s->name);
            return sink_err(TEXT("type-duplicate-shape"), message, s->span, error);
        }
        slice_slice_types_ty_pair_list_map_put(&shapes.map, s->name, (struct slice_types_ty_pair_list){});
        slice_set_add(&shapes.declared, s->name);
    }
    if (!tagged_enums_register_names(file, &shapes, error))
        return false;
    if (!checks_check_shape_cycles(file, &shapes, error))
        return false;
    if (!tagged_enums_declare(file, &shapes, error))
        return false;
    EACH (s, file->shapes) {
        struct slice_types_ty_pair_list fields = {};
        EACH (f, s->fields) {
            struct field_site site = {s, f};
            struct types_ty ty;
            if (!types_shapes_resolve_value_with(&shapes, &f->ty, field_site_text, &site, &ty, error))
                return false;
            PUSH(&fields, ((struct slice_types_ty_pair){f->name, ty}));
        }
        slice_slice_types_ty_pair_list_map_put(&shapes.map, s->name, fields);
    }
    // Built-in host resource shapes (`LLP 1259.004`): registered after `file.shapes` so user
    // declarations shadow cleanly, and excluded from `shapes.declared` so apps cannot construct
    // fake host records.
    selection_declare_host_shapes(file, &shapes);
    if (file->routes.some && !results_declare(file, &file->routes.value, &shapes, error))
        return false;
    types_shapes_measure_shapes(&shapes);
    EACH (s, file->shapes) {
        struct types_ty record = {.kind = TYPES_TY_RECORD, .record = s->name};
        if (!types_shapes_bounded(&shapes, &record, s->span, error))
            return false;
    }
    EACH (decl, file->enums) {
        struct types_ty tagged = {.kind = TYPES_TY_TAGGED_ENUM, .tagged_enum = decl->name};
        if (!types_shapes_bounded(&shapes, &tagged, decl->span, error))
            return false;
    }
    struct collections *collections = nullptr;
    if (!collections_declare(file, &shapes, &collections, error))
        return false;
    shapes.collections = collections;
    shapes.refused = collections_unheld_fields(file, &shapes);
    if (!prop_defaults_check_fields(file, &shapes, error))
        return false;
    if (!static_data_declare(file, &shapes, error))
        return false;
    declared_record(file, &shapes);
    // Declare all signatures first so a file `fn` shadows even a later
    // addition to the roster. Each body sees only its parameters. Expansion
    // at the call site requires an acyclic call graph (LLP 1017 P5).
    EACH (f, file->fns) {
        // @ref LLP 1035.005.000 D3 — `Name(…)` builds a declared shape.
        if (slice_set_has(shapes.declared, f->name) || slice_list_has(COMPILER_RECORDS, f->name))
            return sink_err(
                TEXT("type-fn-shape-name"),
                format("`fn {}` has a shape's name, and `{}(field=…)` builds that shape: pick another",
                       f->name, f->name),
                f->span, error);
        if (slice_types_ty_u8_list_pair_map_has(shapes.static_data, f->name))
            return sink_err(TEXT("type-duplicate-data"),
                            format("`fn {}` collides with `data {}`", f->name, f->name), f->span, error);
        if (slice_types_ty_list_types_ty_pair_map_has(shapes.fns, f->name))
            return sink_err(TEXT("type-duplicate-fn"), format("`fn {}` declared twice", f->name), f->span,
                            error);
        struct types_ty_list params = {};
        EACH (p, f->params) {
            if (!p->ty.some)
                return sink_err(TEXT("type-fn-param"),
                                format("parameter `{}` of `fn {}` needs a type", p->name, f->name), p->span,
                                error);
            struct param_site site = {p, f};
            struct types_ty param;
            if (!types_shapes_resolve_value_with(&shapes, &p->ty.value, param_site_text, &site, &param,
                                                 error))
                return false;
            PUSH(&params, param);
        }
        struct types_ty ret;
        struct fn_site site = {f};
        if (!types_shapes_resolve_value_with(&shapes, &f->ret, result_site_text, &site, &ret, error))
            return false;
        slice_types_ty_list_types_ty_pair_map_put(&shapes.fns, f->name,
                                                  (struct types_ty_list_types_ty_pair){params, ret});
    }
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    shapes.shadows_array =
        types_shapes_data(&shapes, TEXT("Array")) != nullptr
        || slice_types_ty_list_types_ty_pair_map_has(shapes.fns, TEXT("Array"))
        || slice_slice_slice_types_ty_pair_list_pair_list_map_has(shapes.tagged_enums, TEXT("Array"))
        || slice_set_has(shapes.declared, TEXT("Array"))
        || (vnext && slice_enum_vocab_map_has(vnext->enum_vocabs, TEXT("Array")));
    EACH (f, file->fns) {
        const struct types_ty_list_types_ty_pair *sig =
            slice_types_ty_list_types_ty_pair_map_get(shapes.fns, f->name);
        struct slice_ref_types_ty_triple_list names = {};
        uint32_t i = 0;
        EACH (p, f->params) {
            struct ref local = {.kind = REF_LOCAL, .local = i};
            PUSH(&names,
                 ((struct slice_ref_types_ty_triple){p->name, local, types_ty_clone(&sig->first.at[i])}));
            i++;
        }
        struct types_scope scope = types_scope_default();
        types_scope_push(&scope, names);
        struct types_ty body;
        if (!inference_infer(&f->body, &scope, &shapes, &body, error))
            return false;
        if (!enums_accepts_expr(&sig->second, &f->body, &body, &scope, &shapes))
            return sink_err(TEXT("type-fn-return"),
                            format("`fn {}` declares `{}` but its body is `{}`", f->name,
                                   types_ty_text(&sig->second), types_ty_text(&body)),
                            expr_span(&f->body), error);
    }
    if (!checks_check_function_cycles(file, error))
        return false;
    *out = shapes;
    return true;
}

// Takes what a check gives: the checked file, or its errors.
static bool checked_or_errors(
    struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair result,
    struct types_checked *out, struct type_error_list *error) {
    if (!result.first.ok) {
        *error = result.first.error;
        return false;
    }
    *out = result.first.value;
    return true;
}

// lib.rs:978-985
bool types_check_all(const struct ast_file *file, bool mapped, bool (*style_attr)(struct slice),
                     struct strings_strings *strings, struct types_checked *out,
                     struct type_error_list *error) {
    return checked_or_errors(
        types_check_with_sites(file, (struct bool_bool_bool_triple){mapped, true, true}, style_attr, strings),
        out, error);
}

// lib.rs:989-996
bool types_check_all_expanded(const struct ast_file *file, bool mapped, bool (*style_attr)(struct slice),
                              struct strings_strings *strings, struct types_checked *out,
                              struct type_error_list *error) {
    return checked_or_errors(types_check_with_sites(file, (struct bool_bool_bool_triple){mapped, true, false},
                                                    style_attr, strings),
                             out, error);
}

// lib.rs:1000-1010
struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair types_check_all_with_holes(
    const struct ast_file *file, bool mapped, bool (*style_attr)(struct slice),
    struct strings_strings *strings) {
    return types_check_with_sites(file, (struct bool_bool_bool_triple){mapped, true, true}, style_attr,
                                  strings);
}

// lib.rs:1013-1019
bool types_check_all_for_verification(const struct ast_file *file, bool (*style_attr)(struct slice),
                                      struct strings_strings *strings, struct types_checked *out,
                                      struct type_error_list *error) {
    return checked_or_errors(
        types_check_with_sites(file, (struct bool_bool_bool_triple){true, false, false}, style_attr, strings),
        out, error);
}

static struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair failed(
    struct type_error_list errors, struct syntax_span_hole_info_map holes) {
    return (struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair){
        .first = {.ok = false, .error = errors}, .second = holes};
}

// The declared type of a prop or inject, `?` when it is absent or does not resolve.
static struct types_ty prop_type(const struct types_shapes *shapes, const struct syntax_ast_param *p) {
    struct types_ty ty;
    struct type_error ignored = {};
    if (p->ty.some && types_shapes_resolve(shapes, &p->ty.value, &ty, &ignored))
        return ty;
    return (struct types_ty){.kind = TYPES_TY_UNKNOWN};
}

// The state that the checks of the expanded root write their errors into.
struct as_written_site {
    const struct ast_file *file;
    const struct expanded *expanded;
    struct sink_sink *sink;
};

static void check_file_as_written(void *context, const struct types *types) {
    const struct as_written_site *site = context;
    vnext_check_file(site->file, types, site->expanded, site->sink);
}

// lib.rs:1021-1164
struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair types_check_with_sites(
    const struct ast_file *file, struct bool_bool_bool_triple arg1, bool (*style_attr)(struct slice),
    struct strings_strings *strings) {
    bool capture_sites = arg1.first;
    bool capture_callers = arg1.second;
    bool allow_unexpanded = arg1.third;
    if (file->components.count == 0)
        return failed(LIST_OF(struct type_error_list,
                              type_error_new(TEXT("analyze-no-component"), TEXT("a file needs a component"),
                                             syntax_span_point(1, 1))),
                      (struct syntax_span_hole_info_map){});
    struct types_shapes shapes;
    struct type_error error = {};
    if (!types_check_declarations(file, strings, &shapes, &error))
        return failed(LIST_OF(struct type_error_list, error), (struct syntax_span_hole_info_map){});
    if (!account_partition(file, &error))
        return failed(LIST_OF(struct type_error_list, error), (struct syntax_span_hole_info_map){});
    shapes.style_attr = style_attr;
    // A call naming both a host command and an action in its component's
    // scope, refused before anything expands (LLP 1089 D1).
    struct ambiguous_list ambiguous = calls_ambiguous(file);
    EACH (a, ambiguous)
        syntax_span_set_add(&shapes.ambiguous, a->span);
    struct types types = {.shapes = shapes};
    const struct ast_component *root = &file->components.at[0];
    struct component_types component = component_types_default();
    component.name = root->name;
    struct types_ty_list props = {};
    EACH (p, root->props)
        PUSH(&props, prop_type(&types.shapes, p));
    EACH (p, root->injects)
        PUSH(&props, prop_type(&types.shapes, p));
    component.props = props;
    PUSH(&types.components, component);
    struct sink_sink sink = {};
    struct type_error_list refused = TAKE(&types.shapes.refused);
    EACH (r, refused)
        sink_sink_push(&sink, *r);
    EACH (a, ambiguous)
        sink_sink_push(&sink, type_error_new(AMBIGUOUS_ID, ambiguous_message(a), a->span));
    posts_check_targets(file, types.shapes.ambiguous, &sink);
    // Each component's calls of its own actions, expanded in its own scope
    // before any body is checked (LLP 1089 D7): a child's body holds them.
    struct ast_file_syntax_error_list_pair expansion = calls_expand_file(file);
    struct ast_file called = expansion.first;
    if (expansion.second.count) {
        EACH (e, expansion.second)
            sink_sink_push(&sink, type_error_new(e->id, e->message, e->span));
        // Unexpanded action calls still look like unknown host commands.
        return failed(sink.errors, sink.holes);
    }
    vnext_check_children(&called, &types, &sink);
    prop_defaults_check(&called, &types, &sink);
    // The root is checked against its inlined view, so a handler's real call
    // site (behind a child's prop) types the action's parameters.
    // The expanded root (LLP 1017 P4c): the inlined view plus every stateful
    // child's own declarations, lifted in — what lowering will lower.
    // A use that cannot be expanded is refused and left out; the rest of the
    // root is still checked, what it lacked reading as `?`.
    // Classify strictly closed-interface components that can stay unexpanded during frontend
    // checking (`LLP 1243.002` D4 / Wave 4), preventing O(2^D) slot blowup and O(U * |C|)
    // expansion cost before lowering.
    struct slice_set unexpanded = {};
    if (allow_unexpanded && sink.errors.count == 0)
        unexpanded = closed_select_unexpanded(&called, &types);
    struct expanded_syntax_error_list_pair expand;
    if (unexpanded.count)
        expand = inline_expand_checked_selective(&called, capture_callers, unexpanded);
    else if (capture_callers)
        expand = inline_expand_checked(&called, capture_sites);
    else
        expand = inline_expand_checked_for_verification(&called);
    struct expanded expanded = expand.first;
    EACH (e, expand.second)
        sink_sink_push(&sink, type_error_new(e->id, e->message, e->span));
    owned_host_rows_by_placement(&called, &types, &expanded, &sink);
    if (types.shapes.collections) {
        struct type_error e = {};
        if (!collections_check_placements(types.shapes.collections, &expanded, file, &e)) {
            sink_sink_push(&sink, e);
            return failed(sink.errors, sink.holes);
        }
    }
    sink.surfaces = (struct u32_syntax_span_pair_types_ty_list_option_map_option){.some = capture_sites};
    struct type_error_list starts = tasks_starts_from_request(&expanded);
    EACH (e, starts)
        sink_sink_push(&sink, *e);
    // A comparison in the expanded root is judged where it was written.
    if (called.components.count > 1 || called.components.at[0].injects.count)
        types.shapes.expanded_comparison = BOX(false);
    size_t independent = vnext_check_root(file, &types, &expanded, &sink);
    types.components.at[0].surfaces = TAKE(&sink.surfaces).value;
    enums_check_authored_root(&called, &expanded, &types, &sink);
    persist_check(file, &types, &expanded, &sink);
    struct as_written_site site = {file, &expanded, &sink};
    enums_as_written(&types, check_file_as_written, &site);
    // What lowering lowers: each caller's names renamed apart from what its
    // callees read, after the checks spoke in the author's (LLP 1089 D7).
    inline_hygiene(&expanded, file);
    struct syntax_span_hole_info_map holes = sink.holes;
    if (sink.errors.count == 0) {
        selection_drop_unread_pointer(&types.shapes);
        selection_drop_unread_clock(&types.shapes);
        return (struct types_checked_type_error_list_result_syntax_span_hole_info_map_pair){
            .first = {.ok = true, .value = {file, types, expanded}},
            .second = holes,
        };
    }
    struct type_error_list errors = uses_prefer_call_sites(sink.errors, independent, file, &types, &expanded);
    EACH (e, errors)
        records_nominal(e, &types.shapes, file);
    return failed(errors, holes);
}
