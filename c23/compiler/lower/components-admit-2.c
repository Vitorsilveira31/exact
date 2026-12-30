// contract/lower/src/components_admit.rs
#include "lower.h"

enum : size_t { DERIVE_DEPTH = 15 };

// The folded design and its family tokens, each computed on first use.
struct admit_folding {
    const struct ast_file *file;
    bool folded_done;
    struct folding_option folded;
    bool families_done;
    struct slice_slice_list_map families;
};

// The inputs and derived sets that the admission's stages read.
struct admit_cx {
    const struct ast_file *file;
    const struct types *types;
    const struct expanded *expanded;
    const struct lower_options *options;
    bool allow_frames;
    bool strict;
    bool keep_ids;
    struct slice_set keyed;
    struct slice_set apart;
    struct slice_set placed_vars;
    struct slice_set page_roots;
    struct slice_set inline_edits;
    struct slice_set_option classes;
    struct slice_ast_attr_list_map style_map;
    struct admit_folding *folding;
};

// The use sites of one component in one context, for the groups of `by_ctx`.
struct admit_group {
    struct context_key ctx;
    struct syntax_span_list spans;
};
LIST(admit_group_list, struct admit_group);

// The first stage's result: whether the body is framed, and the signatures of its untyped props.
struct admit_pick {
    bool framed;
    struct slice_types_ty_list_map untyped;
};

// The components whose copies a shared body may hold (`copied`, `readers`, `hiders`).
struct admit_copy {
    struct slice_set copied;
    struct slice_set readers;
    struct slice_set hiders;
};

static void admit_reject(struct framing_census *census, struct slice name, struct slice reason) {
    if (census)
        framing_census_reject(census, name, reason);
}

static void admit_drop(struct framing_census *census, struct slice name, struct slice reason) {
    if (census)
        framing_census_drop_candidate(census, name, reason);
}

static bool admit_refuse(struct slice *reason, struct slice why) {
    *reason = why;
    return false;
}

// components_admit.rs:509-514
static bool admit_single_use(const struct admit_cx *cx, struct slice name) {
    return cx->allow_frames
           && (slice_set_has(cx->keyed, name) || slice_syntax_span_map_has(cx->expanded->task_frames, name)
               || slice_set_has(cx->expanded->unexpanded, name));
}

// components_admit.rs:515-518
static bool admit_keeps_task(const struct admit_cx *cx, const struct ast_component *c) {
    EACH (task, cx->expanded->framed_tasks)
        EACH (t, c->tasks)
            if (syntax_span_compare(t->span, task->span) == 0)
                return true;
    return false;
}

// components_admit.rs:484-488
static bool admit_anchored(const struct ast_component *c) {
    EACH (n, ast_node_walk(c->view))
        if ((*n)->kind == AST_NODE_ELEMENT)
            EACH (a, (*n)->element.attrs)
                if (slice_is(a->name, "contextTarget"))
                    return true;
    return false;
}

static bool admit_any_anchored(const struct ast_file *file) {
    EACH (c, file->components)
        if (admit_anchored(c))
            return true;
    return false;
}

// components_admit.rs:744-745
static bool admit_has_wheel(const struct ast_component *c) {
    EACH (n, ast_node_walk(c->view))
        if ((*n)->kind == AST_NODE_ELEMENT)
            EACH (a, (*n)->element.attrs)
                if (slice_is(a->name, "wheel"))
                    return true;
    return false;
}

// components_admit.rs:539-550
static const struct folding *admit_folding_get(void *context) {
    struct admit_folding *f = context;
    if (!f->folded_done) {
        f->folded = theme_lint_folding(f->file);
        f->folded_done = true;
    }
    return f->folded.some ? &f->folded.value : nullptr;
}

// components_admit.rs:551-564
static struct slice_slice_list_map admit_family_tokens(void *context) {
    struct admit_folding *f = context;
    if (!f->families_done) {
        f->families_done = true;
        const struct folding *folding = admit_folding_get(f);
        if (folding)
            EACH (token, folding->tokens)
                if (token->kind == MEASURE_KIND_FAMILY) {
                    struct slice_list stacks = {};
                    EACH (value, token->values)
                        PUSH(&stacks, forma_measure_value_css(value));
                    slice_slice_list_map_put(&f->families, token->name, stacks);
                }
    }
    return f->families;
}

// components_admit.rs:818
static bool admit_boxed(void *context, struct slice name) {
    const struct admit_cx *cx = context;
    return slice_set_has(cx->options->in_canvas, name) || cx->expanded->unexpanded.count > 0;
}

// components_admit.rs:824-828
static bool admit_site_allowed(void *context, struct slice name, struct syntax_span span, bool popover) {
    const struct slice_syntax_span_bool_triple_context_key_map_option *allowed = context;
    return !allowed->some
           || slice_syntax_span_bool_triple_context_key_map_has(
               allowed->value, (struct slice_syntax_span_bool_triple){name, span, popover});
}

// components_admit.rs:773-775
static bool admit_may_copy(void *context, struct slice holder, struct slice child) {
    const struct admit_copy *m = context;
    return slice_set_has(m->copied, child)
           && !(slice_set_has(m->readers, child) && slice_set_has(m->hiders, holder));
}

// components_admit.rs:691-694
static struct slice_option admit_router_of(const struct types *types, const struct ast_component *c) {
    return types_shapes_reads_router(&types->shapes, c->name) ? types->shapes.route_slot
                                                              : (struct slice_option){};
}

// components_admit.rs:695
static bool admit_reads_router(const struct types *types, const struct ast_component *c) {
    struct slice_option router = admit_router_of(types, c);
    return router.some && components_reads_outer(c, router.value);
}

// components_admit.rs:762-768
static bool admit_hides(const struct types *types, const struct ast_component *c,
                        const struct component_types *ct, struct slice name) {
    if (!components_declares(c, name))
        return false;
    struct types_scope scope = types_component_scope(types, c, ct);
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(&scope, name);
    bool router = found.some && found.value.second->kind == TYPES_TY_RECORD
                  && slice_is(found.value.second->record, "Router");
    return !router;
}

// components_admit.rs:596-644 (the candidate's first stage)
static bool admit_candidate(const struct admit_cx *cx, const struct ast_component *c,
                            const struct component_types *ct, struct admit_pick *pick, struct slice *reason) {
    bool shareable = true;
    EACH (r, c->resources)
        if (!inline_reads_device(r))
            shareable = false;
    shareable = shareable && c->mutations.count == 0 && c->sequences.count == 0 && c->tools.count == 0
                && c->provides.count == 0 && c->exposes.count == 0 && c->params.list.count == 0
                && c->anatomy.parts.count == 0 && c->anatomy.marks.count == 0;
    bool stateless = c->states.count == 0 && c->actions.count == 0;
    bool typed = true;
    EACH (t, ct->props)
        if (t->kind == TYPES_TY_ACTION || !types_ty_is_complete(t))
            typed = false;
    EACH (t, ct->derives)
        if (!types_ty_is_complete(t))
            typed = false;
    if (slice_set_has(cx->apart, c->name))
        return admit_refuse(reason, TEXT("apart"));
    if (slice_set_has(cx->placed_vars, c->name))
        return admit_refuse(reason, TEXT("scoped-property"));
    if (slice_set_has(cx->page_roots, c->name) && !admit_single_use(cx, c->name))
        return admit_refuse(reason, TEXT("page-root"));
    if (!cx->allow_frames && (!shareable || !stateless))
        return admit_refuse(reason, TEXT("has-state-action-or-host-decls"));
    if (!shareable)
        return admit_refuse(reason, TEXT("has-host-or-ambient-decls"));
    if (c->tasks.count && !ast_component_supports_frame_tasks(c, admit_keeps_task(cx, c)))
        return admit_refuse(reason, TEXT("task-needs-inline-owner"));
    if (stateless && typed && components_admit_display_only(c, cx->classes.some)) {
        pick->framed = false;
        pick->untyped = (struct slice_types_ty_list_map){};
        return true;
    }
    if (slice_set_has(cx->inline_edits, c->name))
        return admit_refuse(reason, TEXT("shared-record-edit"));
    if (cx->allow_frames) {
        struct bool_slice_types_ty_list_map_pair framed = {};
        if (!components_frames_framed_candidate(
                c, ct, cx->types, cx->classes,
                (struct bool_bool_pair){slice_set_has(cx->keyed, c->name), cx->strict}, &framed, reason))
            return false;
        pick->framed = framed.first;
        pick->untyped = framed.second;
        return true;
    }
    if (!typed)
        return admit_refuse(reason, TEXT("incomplete-or-action-prop-types"));
    return admit_refuse(reason, TEXT("non-display-view"));
}

// components_admit.rs:645-662 (the candidate's second stage)
static bool admit_inputs(const struct admit_cx *cx, const struct ast_component *c,
                         const struct component_types *ct, struct shared_inputs *inputs,
                         struct slice *reason) {
    if (components_admit_derive_depth(c) > DERIVE_DEPTH)
        return admit_refuse(reason, TEXT("derive-depth-exceeded"));
    struct shared_inputs_option found =
        components_inputs_shared_inputs(c, ct, cx->types, cx->file, admit_family_tokens, cx->folding,
                                        (struct bool_bool_pair){cx->keep_ids, cx->strict}, cx->style_map);
    if (!found.some || found.value.number_within)
        return admit_refuse(reason, TEXT("literal-input"));
    *inputs = found.value;
    return true;
}

// components_admit.rs:679 and 721 (`candidates.append`): a later body's entry replaces an earlier one.
static void admit_merge_styles(
    struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map *candidates,
    struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map styles) {
    EACH (style, styles)
        syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map_put(candidates, style->key,
                                                                                 style->value);
}

// The group of `ctx` in `groups`, added when absent.
static struct admit_group *admit_group_for(struct admit_group_list *groups, struct context_key ctx) {
    EACH (g, *groups)
        if (context_key_compare(g->ctx, ctx) == 0)
            return g;
    PUSH(groups, ((struct admit_group){ctx}));
    return &groups->at[groups->count - 1];
}

// components_admit.rs:916: more spans first, then the context order.
static int admit_group_order(const void *a, const void *b) {
    const struct admit_group *x = a;
    const struct admit_group *y = b;
    if (x->spans.count != y->spans.count)
        return x->spans.count > y->spans.count ? -1 : 1;
    return context_key_compare(x->ctx, y->ctx);
}

static const struct ast_component *admit_find_component(const struct ast_file *file, struct slice name) {
    EACH (c, file->components)
        if (slice_equal(c->name, name))
            return c;
    return nullptr;
}

// components_admit.rs:813-816 (`icons`): the drawings of the kept component `name`.
static struct drawings_option admit_drawings(const struct ast_file *file, struct slice name) {
    const struct ast_component *c = admit_find_component(file, name);
    return c ? components_drawings_drawings(c) : (struct drawings_option){};
}

// Removes from `set` each name that `removed` holds (`retain` in the Rust).
static void admit_set_drop(struct slice_set *set, struct slice_set removed) {
    struct slice_set kept = {};
    EACH (name, *set)
        if (!slice_set_has(removed, *name))
            slice_set_add(&kept, *name);
    *set = kept;
}

// components_admit.rs:470-1071
struct components_admit_prepared_option components_admit_prepare_with_expanded_tier(
    const struct ast_file *file, const struct types *types, const struct expanded *expanded,
    bool capture_callers, bool allow_frames, struct framing_census *census, struct slice_set *apart,
    const struct lower_options *options) {
    // Without the checks that `keep_keyed_calls` leaves out, a shared body can lose a style or
    // a native look of its caller.
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    bool strict = !allow_frames || !(vnext && vnext->keep_keyed_calls);
    if (file->components.count <= 1 || admit_any_anchored(file)) {
        if (census)
            framing_census_reject_all_unset(census, TEXT("has-context-target"));
        return (struct components_admit_prepared_option){};
    }
    struct slice_size_map use_counts = {};
    for (uint32_t i = 1; i < expanded->instances.count; i++)
        *slice_size_map_entry(&use_counts, expanded->instances.at[i].component, nullptr) += 1;
    struct slice_set keyed = {};
    if (allow_frames) {
        struct slice_size_map_slice_set_pair reach = components_frames_reachable_component_uses(file);
        EACH (e, reach.first) {
            size_t *count = slice_size_map_entry(&use_counts, e->key, nullptr);
            if (e->value > *count)
                *count = e->value;
        }
        keyed = reach.second;
    }

    // The classes that give a button the native look, or `None` when some class is placed.
    struct slice_set native = {};
    bool any_placed = false;
    EACH (s, file->styles) {
        bool native_look = false;
        EACH (a, s->attrs)
            native_look = native_look || components_frames_native_look(a);
        if (strict && native_look)
            slice_set_add(&native, s->name);
        EACH (a, s->attrs)
            if (components_admit_placed(a))
                any_placed = true;
    }
    struct slice_set_option classes = {!any_placed, native};
    struct slice_ast_attr_list_map style_map = {};
    EACH (s, file->styles)
        slice_ast_attr_list_map_put(&style_map, s->name, s->attrs);
    struct slice_set inline_edits = {};
    for (uint32_t i = 0; i < expanded->root.actions.count && i < expanded->action_instances.count; i++) {
        uint32_t instance = expanded->action_instances.at[i];
        if (instance != 0 && calls_joins_record_edits(&expanded->root.actions.at[i]))
            slice_set_add(&inline_edits, expanded->instances.at[instance].component);
    }
    struct slice_set placed_vars = scoped_placed(file);
    struct slice_set repeats = components_frames_draw_children_twice(file->components);
    struct slice_set page_roots = closed_page_roots(file, types);
    bool keep_ids = components_admit_needs_expanded_ids(file, expanded);

    struct admit_folding fold = {.file = file};
    struct admit_cx cx = {
        .file = file,
        .types = types,
        .expanded = expanded,
        .options = options,
        .allow_frames = allow_frames,
        .strict = strict,
        .keep_ids = keep_ids,
        .keyed = keyed,
        .apart = *apart,
        .placed_vars = placed_vars,
        .page_roots = page_roots,
        .inline_edits = inline_edits,
        .classes = classes,
        .style_map = style_map,
        .folding = &fold,
    };

    struct slice_set keep = {};
    struct slice_set no_label_template = {};
    struct slice_slice_types_ty_list_map_map untyped_actions = {};
    struct slice_slice_set_map svg_tint_props = {};
    struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map candidates = {};
    for (uint32_t ci = 1; ci < file->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        size_t min_count = admit_single_use(&cx, c->name) ? 1 : components_frames_min_uses(c, false);
        size_t *found = slice_size_map_get(use_counts, c->name);
        size_t count = found ? *found : 0;
        if (count < min_count) {
            admit_reject(census, c->name,
                         count == 0   ? TEXT("unused")
                         : count == 1 ? TEXT("single-use")
                                      : TEXT("insufficient-context-uses"));
            continue;
        }
        if (ci >= types->components.count) {
            admit_reject(census, c->name, TEXT("missing-types"));
            continue;
        }
        const struct component_types *ct = &types->components.at[ci];
        struct admit_pick pick = {};
        struct slice reason = {};
        struct shared_inputs inputs = {};
        if (!admit_candidate(&cx, c, ct, &pick, &reason) || !admit_inputs(&cx, c, ct, &inputs, &reason)) {
            admit_reject(census, c->name, reason);
            continue;
        }
        if (pick.untyped.count)
            slice_slice_types_ty_list_map_map_put(&untyped_actions, c->name, pick.untyped);
        slice_set_add(&keep, c->name);
        if (pick.framed || inputs.hidden_prop)
            slice_set_add(&no_label_template, c->name);
        if (inputs.tint_props.count)
            slice_slice_set_map_put(&svg_tint_props, c->name, slice_set_clone(inputs.tint_props));
        admit_merge_styles(&candidates, inputs.styles);
    }

    // A shared body can hold a copy of a child that is not shared. The copy lowers without
    // the caller's values, so its inputs pass the same check.
    struct slice_set copied = {};
    struct slice_set held = {};
    if (allow_frames && strict) {
        for (uint32_t i = 0; i < file->components.count; i++)
            if (slice_set_has(keep, file->components.at[i].name))
                EACH (target, components_frames_direct_use_targets(&file->components.at[i]))
                    slice_set_add(&held, *target);
        for (uint32_t i = 1; i < file->components.count && i < types->components.count; i++) {
            const struct ast_component *c = &file->components.at[i];
            const struct component_types *ct = &types->components.at[i];
            // Only the root owns the router, which a component that a route names can read.
            if (!slice_set_has(held, c->name) || admit_reads_router(types, c)
                || !components_frames_copyable(c, classes))
                continue;
            struct shared_inputs_option inputs =
                components_inputs_shared_inputs(c, ct, types, file, admit_family_tokens, &fold,
                                                (struct bool_bool_pair){keep_ids, strict}, style_map);
            // The body's label would include text that the caller's value hides.
            if (inputs.some && !inputs.value.hidden_prop) {
                slice_set_add(&copied, c->name);
                admit_merge_styles(&candidates, inputs.value.styles);
            }
        }
    }
    struct slice_set refused = components_inputs_expanded_style_refusals(file, types, expanded, candidates,
                                                                         admit_folding_get, &fold);
    EACH (name, refused) {
        slice_set_remove(&copied, *name);
        bool removed = slice_set_remove(&keep, *name);
        if (removed)
            admit_drop(census, *name, TEXT("expanded-style-refusal"));
    }
    if (!strict) {
        // A wheel veto depends on the caller's action, even through a wrapper.
        copied = (struct slice_set){};
        for (uint32_t i = 0; i < file->components.count && i < types->components.count; i++) {
            const struct ast_component *c = &file->components.at[i];
            if (admit_has_wheel(c)
                || components_inputs_text_menu_needs_caller(c, &types->components.at[i], style_map))
                continue;
            slice_set_add(&copied, c->name);
        }
    }
    // A child copied into a shared wrapper also loses the caller's ancestors.
    struct slice_set kept_copied = {};
    EACH (name, copied)
        if (!slice_set_has(placed_vars, *name)
            && !(slice_set_has(repeats, *name) && slice_set_has(*apart, *name)))
            slice_set_add(&kept_copied, *name);
    copied = kept_copied;

    // A copy reads the router by name, so a body that gives the name to another value cannot
    // hold one. A router that the body declares under the name serves the copy.
    struct slice_set readers = {};
    for (uint32_t i = 0; i < file->components.count && i < types->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        if (slice_set_has(copied, c->name) && admit_reads_router(types, c))
            slice_set_add(&readers, c->name);
    }
    struct slice_option router = {};
    if (types->shapes.route_slot.some && readers.count)
        router = types->shapes.route_slot;
    struct slice_set hiders = {};
    for (uint32_t i = 0; i < file->components.count && i < types->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        if (router.some && admit_hides(types, c, &types->components.at[i], router.value))
            slice_set_add(&hiders, c->name);
    }
    struct admit_copy mc = {copied, readers, hiders};
    if (allow_frames) {
        struct slice_set before = {};
        if (census)
            before = slice_set_clone(keep);
        components_frames_prune_nested_dag(file, &keep, admit_may_copy, &mc);
        if (census)
            components_census_record_pruned(census, before, keep, TEXT("nested-dag-pruned"));
    }
    if (keep.count == 0)
        return (struct components_admit_prepared_option){};

    // Precompute derive-hygienic a11y-merge templates for candidates so uses under
    // `a11y-merge=true` can compile once when extraction succeeds cleanly.
    struct slice_expr_option_map a11y_templates = {};
    for (uint32_t i = 1; i < file->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        if (!slice_set_has(keep, c->name) || slice_set_has(no_label_template, c->name))
            continue;
        struct expr_option tmpl = {};
        struct lower_error err = {};
        if (!a11y_merge_component_template(file, c, &tmpl, &err))
            continue;
        struct slice_option a11y_router = admit_router_of(types, c);
        if (a11y_router.some && components_declares(c, a11y_router.value))
            a11y_router = (struct slice_option){};
        // The caller that builds the merged label cannot see these names of a child.
        if (!(tmpl.some && components_reads_own_name(c, a11y_router, &tmpl.value)))
            slice_expr_option_map_put(&a11y_templates, c->name, tmpl);
    }

    // Selective per-use-site retention (`LLP 1243.002` D4):
    // Retain every `(name, ContextKey)` variant with `>= min_uses` (capped at 2 variants per
    // component) while selectively inlining singleton, tainted, or unproved-tint sites.
    struct slice_syntax_span_bool_triple_context_key_map_option allowed_sites = {};
    for (;;) {
        if (keep.count == 0)
            return (struct components_admit_prepared_option){};
        struct expanded_ast_component_list_syntax_error_list_triple expansion = inline_expand_selective_sites(
            file, keep, admit_site_allowed, &allowed_sites, capture_callers, expanded);
        struct expanded ex = expansion.first;
        struct ast_component_list called = expansion.second;
        struct syntax_error_list errors = expansion.third;
        // Collect use contexts from the expanded root AND from kept component bodies (for nested DAG uses).
        struct slice_syntax_span_context_key_option_slice_option_triple_list_map contexts =
            components_admit_use_contexts(&ex.root, expanded->task_frames, style_map, svg_tint_props,
                                          untyped_actions, admit_boxed, &cx, strict);
        // A key on another call can keep the frame of a page's component. The page's own call still
        // expands, so that its root element carries the visit's key.
        if (file->routes.some) {
            struct slice_syntax_span_pair_list page =
                components_frames_page_calls(ex.root.view, file->routes.value.slot);
            EACH (call, page) {
                struct syntax_span_context_key_option_slice_option_triple_list *sites =
                    slice_syntax_span_context_key_option_slice_option_triple_list_map_get(contexts,
                                                                                          call->first);
                if (!sites || !slice_set_has(page_roots, call->first))
                    continue;
                EACH (site, *sites)
                    if (syntax_span_compare(site->first, call->second) == 0) {
                        site->second = (struct context_key_option){};
                        site->third = (struct slice_option){true, TEXT("page-root")};
                    }
            }
        }
        struct slice_set body_called = {};
        struct slice_syntax_span_context_key_option_slice_tuple_list body_sites = {};
        if (allow_frames)
            for (uint32_t i = 1; i < called.count; i++) {
                const struct ast_component *c = &called.at[i];
                if (!slice_set_has(keep, c->name))
                    continue;
                struct slice_syntax_span_context_key_option_slice_option_triple_list_map body_ctxs =
                    components_admit_use_contexts(c, expanded->task_frames, style_map, svg_tint_props,
                                                  untyped_actions, admit_boxed, &cx, strict);
                EACH (entry, body_ctxs) {
                    slice_set_add(&body_called, entry->key);
                    EACH (site, entry->value)
                        PUSH(&body_sites, ((struct slice_syntax_span_context_key_option_slice_tuple){
                                              entry->key, site->first, site->second, c->name}));
                    struct syntax_span_context_key_option_slice_option_triple_list *own =
                        slice_syntax_span_context_key_option_slice_option_triple_list_map_entry(
                            &contexts, entry->key, nullptr);
                    EXTEND(own, entry->value);
                }
            }

        struct slice_set next_keep = {};
        struct slice_context_key_pair_set defs = {};
        struct slice_syntax_span_bool_triple_context_key_map site_contexts = {};
        EACH (name, keep) {
            struct syntax_span_context_key_option_slice_option_triple_list all = {};
            struct syntax_span_context_key_option_slice_option_triple_list *listed =
                slice_syntax_span_context_key_option_slice_option_triple_list_map_get(contexts, *name);
            if (listed)
                all = *listed;
            if (!allowed_sites.some && census)
                framing_census_set_contexts(census, *name, all);
            bool has_a11y_tmpl = slice_expr_option_map_has(a11y_templates, *name);
            struct admit_group_list by_ctx = {};
            EACH (site, all) {
                if (!site->second.some)
                    continue;
                struct context_key ctx = site->second.value;
                if (ctx.a11y_merged && !has_a11y_tmpl)
                    continue;
                PUSH(&admit_group_for(&by_ctx, ctx)->spans, site->first);
            }
            bool had_valid_ctx = by_ctx.count > 0;
            size_t min_uses = 2;
            if (admit_single_use(&cx, *name)) {
                min_uses = 1;
            } else {
                bool nested = slice_set_has(body_called, *name);
                const struct ast_component *body = admit_find_component(file, *name);
                if (body)
                    min_uses = components_frames_min_uses(body, nested);
            }
            RETAIN(group, &by_ctx, group->spans.count >= min_uses);
            SORT(&by_ctx, admit_group_order);
            if (by_ctx.count > 2)
                by_ctx.count = 2;
            if (by_ctx.count == 0) {
                admit_drop(census, *name, components_census_site_drop_reason(all, had_valid_ctx, false));
                continue;
            }
            // A tainted occurrence or inconsistent accessibility merge forces
            // the entire span inline. Popover variants can be retained separately.
            struct syntax_span_bool_option_map span_ctx = {};
            EACH (site, all) {
                struct bool_option merged = site->second.some
                                                ? (struct bool_option){true, site->second.value.a11y_merged}
                                                : (struct bool_option){};
                bool fresh = false;
                struct bool_option *prev = syntax_span_bool_option_map_entry(&span_ctx, site->first, &fresh);
                if (fresh)
                    *prev = merged;
                else if (prev->some != merged.some || (prev->some && prev->value != merged.value))
                    *prev = (struct bool_option){};
            }
            bool kept_any = false;
            struct slice dropped = components_census_site_drop_reason(all, had_valid_ctx, true);
            EACH (group, by_ctx) {
                struct syntax_span_list clean = {};
                EACH (sp, group->spans) {
                    struct bool_option *merged = syntax_span_bool_option_map_get(span_ctx, *sp);
                    if (merged && merged->some && merged->value == group->ctx.a11y_merged)
                        PUSH(&clean, *sp);
                }
                if (clean.count < min_uses)
                    continue;
                struct drawings_option drawings = admit_drawings(file, *name);
                if (drawings.some) {
                    struct ast_node_ref_list nodes = ast_node_walk(ex.root.view);
                    for (uint32_t i = 1; i < called.count; i++) {
                        const struct ast_component *body = &called.at[i];
                        if (slice_set_has(keep, body->name))
                            EXTEND(&nodes, ast_node_walk(body->view));
                    }
                    if (!drawings_repay(&drawings.value, *name, clean, nodes, options->web_target)) {
                        dropped = TEXT("conditional-svg");
                        continue;
                    }
                }
                kept_any = true;
                slice_context_key_pair_set_add(&defs, (struct slice_context_key_pair){*name, group->ctx});
                EACH (sp, clean)
                    slice_syntax_span_bool_triple_context_key_map_put(
                        &site_contexts,
                        (struct slice_syntax_span_bool_triple){*name, *sp, group->ctx.popover_child},
                        group->ctx);
            }
            if (kept_any)
                slice_set_add(&next_keep, *name);
            else
                admit_drop(census, *name, dropped);
        }
        if (allow_frames) {
            struct slice_set before = {};
            if (census)
                before = slice_set_clone(next_keep);
            components_frames_prune_nested_dag(file, &next_keep, admit_may_copy, &mc);
            if (census)
                components_census_record_pruned(census, before, next_keep, TEXT("nested-dag-pruned"));
        }
        if (!slice_set_equal(next_keep, keep)) {
            keep = next_keep;
            allowed_sites = (struct slice_syntax_span_bool_triple_context_key_map_option){};
            continue;
        }
        struct site_step step =
            components_admit_site_step(contexts, body_sites, allowed_sites, site_contexts);
        if (step.kind == SITE_STEP_FILTER) {
            allowed_sites =
                (struct slice_syntax_span_bool_triple_context_key_map_option){true, site_contexts};
            continue;
        }
        if (step.kind == SITE_STEP_INLINE) {
            struct slice_set names = step.inline_.names;
            bool nested = step.inline_.nested;
            admit_set_drop(&next_keep, names);
            if (allow_frames) {
                components_frames_prune_nested_dag(file, &next_keep, admit_may_copy, &mc);
            }
            bool unexpanded_dropped = false;
            EACH (name, keep)
                if (!slice_set_has(next_keep, *name) && slice_set_has(expanded->unexpanded, *name))
                    unexpanded_dropped = true;
            if (keep.count == next_keep.count || unexpanded_dropped) {
                if (census)
                    framing_census_reject_all_unset(census, nested ? TEXT("uncovered-body-site-fallback")
                                                                   : TEXT("site-fixpoint-fallback"));
                return (struct components_admit_prepared_option){};
            }
            if (census)
                EACH (name, keep)
                    if (!slice_set_has(next_keep, *name)) {
                        struct slice why = !slice_set_has(names, *name) ? TEXT("nested-dag-pruned")
                                           : nested ? TEXT("nested-parent-uncovered-body-site")
                                                    : TEXT("site-fixpoint-fallback");
                        framing_census_drop_candidate(census, *name, why);
                    }
            keep = next_keep;
            allowed_sites = (struct slice_syntax_span_bool_triple_context_key_map_option){};
            continue;
        }
        // SITE_STEP_READY
        bool same = errors.count == 0
                    && (allow_frames
                        || (ex.root.states.count == expanded->root.states.count
                            && ex.root.actions.count == expanded->root.actions.count));
        if (!same || defs.count == 0) {
            if (census)
                framing_census_reject_all_unset(census, TEXT("expansion-mismatch-fallback"));
            return (struct components_admit_prepared_option){};
        }
        struct types_option projected = {};
        if (!components_frames_project_types(expanded, types, &ex, false, &projected)) {
            if (census)
                framing_census_reject_all_unset(census, TEXT("type-projection-fallback"));
            // A kept call holds its `children` once, however many places draw them.
            EACH (name, repeats)
                slice_set_add(apart, *name);
            return (struct components_admit_prepared_option){};
        }
        struct components_admit_prepared prepared = {
            .types = components_frames_with_signatures(file, types, projected, untyped_actions),
            .expanded = ex,
            .called = called,
            .defs = defs,
            .site_contexts = site_contexts,
            .a11y_templates = a11y_templates,
        };
        return (struct components_admit_prepared_option){true, prepared};
    }
}
