// contract/cli/src/sources/platform.rs
#include "../driver.h"

static bool loader_parse_interface(struct loader *self, const struct use_decl *u,
                                   const struct resolve_resolved *interface, struct ast_file *out,
                                   struct compile_error_list *error);
static struct syntax_span_option platform_call_site(const struct ast_file *file, struct slice component,
                                                    struct slice_option prop);

// The `Refuse` closure of loader_check_selected: an error at `at`, or at the name, that points at `declared`.
static void platform_refuse(struct compile_error_list *errors, const struct use_name *name,
                            struct slice message, struct syntax_span_option at, struct syntax_span declared) {
    struct compile_error error =
        helpers_name_error(TEXT("contract-use-interface"), message, at.some ? at.value : name->span);
    error.related =
        LIST_OF(struct related_location_list,
                (struct related_location){declared, {}, format("the `{}` this target selects", name->name)});
    PUSH(errors, error);
}

static void platform_note(struct slice_slice_option_syntax_span_triple_list *found, struct slice message,
                          struct slice_option prop, struct syntax_span span) {
    PUSH(found, (struct slice_slice_option_syntax_span_triple){message, prop, span});
}

static struct size_option platform_component_index(const struct ast_file *file, struct slice name) {
    for (size_t i = 0; i < file->components.count; i++) {
        if (slice_equal(file->components.at[i].name, name))
            return (struct size_option){true, i};
    }
    return (struct size_option){};
}

// The nodes of every component's view that are `Name(…)` uses of `component`, in order.
static struct ast_node_ref_list platform_uses(const struct ast_file *file, struct slice component) {
    struct ast_node_ref_list uses = {};
    EACH (c, file->components) {
        struct ast_node_ref_list nodes = ast_node_walk(c->view);
        EACH (node, nodes) {
            if ((*node)->kind == AST_NODE_USE && slice_equal((*node)->use.name, component))
                PUSH(&uses, *node);
        }
    }
    return uses;
}

// The `bound` closure of signature: the refinement that a declaration target carries, as text.
static struct slice platform_refinement_text(const struct v_next_syntax *vnext,
                                             struct refinement_target target) {
    if (!vnext)
        return TEXT("");
    EACH (r, vnext->refinements) {
        if (refinement_target_equal(&r->target, &target)) {
            if (r->kind.kind == REFINEMENT_KIND_RANGE)
                return format(" where {}..{}", r->kind.range.min, r->kind.range.max);
            return TEXT(" where !isEmpty");
        }
    }
    return TEXT("");
}

// The `row` closure of signature: `name: type`, or the name alone when the type is not written.
static struct slice platform_row(struct slice name, const struct type_expr *ty) {
    if (!ty)
        return name;
    return format("{}: {}", name, type_expr_text(ty));
}

static const struct syntax_ast_param *platform_prop(const struct syntax_ast_param_list *props,
                                                    struct slice name) {
    EACH (p, *props) {
        if (slice_equal(p->name, name))
            return p;
    }
    return nullptr;
}

static struct slice_option platform_prop_type(const struct syntax_ast_param *p) {
    if (!p->ty.some)
        return (struct slice_option){};
    return (struct slice_option){true, type_expr_text(&p->ty.value)};
}

static bool platform_same_text(struct slice_option a, struct slice_option b) {
    return a.some == b.some && (!a.some || slice_equal(a.value, b.value));
}

static bool platform_optional(const struct ast_file *file, const struct ast_component *c, struct slice prop) {
    return ast_file_prop_default(file, c->name, prop) != nullptr;
}

// Whether `have` binds the same value and action props as `want`.
static bool platform_same_bind(const struct ast_component *want, const struct ast_component *have) {
    if (!have->binding)
        return false;
    return slice_equal(want->props.at[want->binding->value].name, have->props.at[have->binding->value].name)
           && slice_equal(want->props.at[want->binding->edit].name, have->props.at[have->binding->edit].name);
}

// platform.rs:327-422
// Refuse a `by platform` line of unit `index` whose selected unit `used` a
// caller of the named file could not use alike. The named file's own `use`
// lines are not loaded.
bool loader_check_selected(struct loader *self, const struct use_decl *u, size_t index, size_t used,
                           struct resolve_resolved_option interface, struct compile_error_list *error) {
    if (!interface.some)
        return true;
    // A file that did not parse whole already has its refusals.
    if (self->refused.errors.count)
        return true;
    struct ast_file expected_file = {};
    TRY(loader_parse_interface(self, u, &interface.value, &expected_file, error));
    const struct ast_file *expected = &expected_file;
    const struct ast_file *actual = &self->units.at[used].file;
    const struct ast_file *caller = &self->units.at[index].file;
    struct slice shown = loader_shown(self, used);
    struct compile_error_list errors = {};
    EACH (name, u->names) {
        struct scope_kind_slice_pair_list wanted = {};
        EACH (d, helpers_declarations(expected)) {
            if (slice_equal(d->second, name->name))
                PUSH(&wanted, *d);
        }
        if (!wanted.count) {
            PUSH(&errors,
                 helpers_name_error(
                     TEXT("contract-use-interface"),
                     format("`by platform` needs `{}` to declare every name of the line, and it declares no "
                            "`{}`: declare it there, or `use` it from the file that does",
                            u->path, name->name),
                     name->span));
            continue;
        }
        EACH (d, wanted) {
            if (d->first == SCOPE_KIND_COMPONENT)
                continue;
            enum scope_kind kind = d->first;
            struct slice_syntax_span_pair_option want = platform_signature(expected, kind, name->name);
            bool declared = false;
            EACH (a, helpers_declarations(actual)) {
                if (a->first == kind && slice_equal(a->second, name->name))
                    declared = true;
            }
            if (!declared) {
                // A signature starts with the word that declares it.
                struct slice what = scope_kind_what(kind);
                if (want.some) {
                    struct slice word = {};
                    struct slice after = {};
                    what = slice_split_once(want.value.first, TEXT(" "), &word, &after) ? word
                                                                                        : want.value.first;
                }
                struct slice message =
                    format("`{}` declares no {} `{}`, which `{}` does: declare it in both files", shown, what,
                           name->name, u->path);
                platform_refuse(&errors, name, message, (struct syntax_span_option){},
                                syntax_span_at(1, 1, 1, (uint32_t)used));
                continue;
            }
            struct slice_syntax_span_pair_option have = platform_signature(actual, kind, name->name);
            if (want.some && have.some && !slice_equal(want.value.first, have.value.first)) {
                struct slice message = format("`{}` declares `{}`, and `{}` declares `{}`: both need the "
                                              "same parameters, result, fields or values",
                                              shown, have.value.first, u->path, want.value.first);
                platform_refuse(&errors, name, message, (struct syntax_span_option){}, have.value.second);
            }
        }
        struct size_option want_index = platform_component_index(expected, name->name);
        if (!want_index.some)
            continue;
        struct size_option have_index = platform_component_index(actual, name->name);
        if (!have_index.some) {
            struct slice message = format(
                "`{}` declares no component `{}`, which `{}` does: declare it with the same props and slot",
                shown, name->name, u->path);
            platform_refuse(&errors, name, message,
                            platform_call_site(caller, use_name_local(name), (struct slice_option){}),
                            syntax_span_at(1, 1, 1, (uint32_t)used));
            continue;
        }
        struct ast_file_ref_ast_component_ref_pair wanted_component = {
            expected, &expected->components.at[want_index.value]};
        struct ast_file_ref_ast_component_ref_pair having_component = {
            actual, &actual->components.at[have_index.value]};
        struct slice_slice_option_syntax_span_triple_list differences =
            platform_differences(wanted_component, having_component);
        EACH (d, differences) {
            struct slice message =
                format("`{}` in `{}` {}: match the props, callbacks and slot that `{}` declares", name->name,
                       shown, d->first, u->path);
            platform_refuse(&errors, name, message,
                            platform_call_site(caller, use_name_local(name), d->second), d->third);
        }
    }
    if (errors.count) {
        *error = errors;
        return false;
    }
    return true;
}

// platform.rs:424-456
static bool loader_parse_interface(struct loader *self, const struct use_decl *u,
                                   const struct resolve_resolved *interface, struct ast_file *out,
                                   struct compile_error_list *error) {
    struct slice_option held = compile_cx_held_contract_text(self->cx, interface->key);
    struct slice text = held.value;
    if (!held.some) {
        struct file_error read_error = {};
        if (!resolve_resolved_read_in(interface, self->cx->policy.some ? &self->cx->policy.value : nullptr,
                                      self->app_root, &text, &read_error)) {
            struct slice message = format("{}: {}", helpers_described(u), read_error.text);
            *error = LIST_OF(struct compile_error_list,
                             helpers_use_error(TEXT("contract-use-unreadable"), message, u));
            return false;
        }
    }
    // Its text is an input of this program: a link's target is watched too.
    PUSH(&self->sources.consulted, interface->key);
    struct ast_file_file_ref_summary_shared_pair_partial_result_option cached =
        compile_cx_try_parse_cached(self->cx, &self->file_load, interface->key, text, 0);
    struct ast_file parsed = {};
    struct partial partial = {};
    bool ok;
    if (cached.some) {
        ok = cached.value.ok;
        if (ok)
            parsed = cached.value.value.first;
        else
            partial = cached.value.error;
    } else {
        ok = parser_parse_source_partial_raw(text, 0, &parsed, &partial);
    }
    if (!ok) {
        const struct syntax_error *first = FIRST(partial.errors);
        struct slice at = {};
        if (first)
            at = format(" at {}:{}: {}", first->span.line, first->span.col, first->message);
        struct slice message = format("{}: the file does not parse{}", helpers_described(u), at);
        *error =
            LIST_OF(struct compile_error_list, helpers_use_error(TEXT("contract-use-interface"), message, u));
        return false;
    }
    *out = parsed;
    return true;
}

// platform.rs:461-539
// What callers of the style, `fn`, type or `data` that `file` declares as `name`
// rely on, as written, and where it is declared.
struct slice_syntax_span_pair_option platform_signature(const struct ast_file *file, enum scope_kind kind,
                                                        struct slice name) {
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    if (kind == SCOPE_KIND_STYLE) {
        const struct style_decl *style = nullptr;
        EACH (s, file->styles) {
            if (slice_equal(s->name, name)) {
                style = s;
                break;
            }
        }
        if (!style)
            return (struct slice_syntax_span_pair_option){};
        struct slice of = {};
        if (style->params.count) {
            struct slice_list rows = {};
            EACH (p, style->params)
                PUSH(&rows, platform_row(p->name, p->ty.some ? &p->ty.value : nullptr));
            of = format("({})", slice_join(rows, TEXT(", ")));
        }
        return (struct slice_syntax_span_pair_option){true, {format("style {}{}", name, of), style->span}};
    }
    if (kind != SCOPE_KIND_CALL)
        return (struct slice_syntax_span_pair_option){};
    const struct fn_decl *f = nullptr;
    EACH (candidate, file->fns) {
        if (slice_equal(candidate->name, name)) {
            f = candidate;
            break;
        }
    }
    if (f) {
        struct slice_list params = {};
        EACH (p, f->params) {
            struct slice bound = platform_refinement_text(
                vnext, (struct refinement_target){REFINEMENT_TARGET_FN_PARAM, .fn_param = {name, p->name}});
            struct slice row = platform_row(p->name, p->ty.some ? &p->ty.value : nullptr);
            PUSH(&params, format("{}{}", row, bound));
        }
        struct slice bound = platform_refinement_text(
            vnext, (struct refinement_target){REFINEMENT_TARGET_FN_RET, .fn_ret = {name}});
        return (struct slice_syntax_span_pair_option){
            true,
            {format("fn {}({}) -> {}{}", name, slice_join(params, TEXT(", ")), type_expr_text(&f->ret),
                    bound),
             f->span}};
    }
    const struct ast_shape_decl *s = nullptr;
    EACH (candidate, file->shapes) {
        if (slice_equal(candidate->name, name)) {
            s = candidate;
            break;
        }
    }
    if (s) {
        // A caller can leave out a field that has a default. The default itself can differ.
        struct slice_list fields = {};
        EACH (field, s->fields) {
            struct slice_slice_pair key = {name, field->name};
            bool has_default = vnext && slice_slice_pair_field_default_map_has(vnext->field_defaults, key);
            struct slice bound = platform_refinement_text(
                vnext, (struct refinement_target){REFINEMENT_TARGET_SHAPE_FIELD,
                                                  .shape_field = {name, field->name}});
            struct slice row = platform_row(field->name, &field->ty);
            PUSH(&fields, format("{}{}{}", row, bound, has_default ? " = …" : ""));
        }
        return (struct slice_syntax_span_pair_option){
            true, {format("type {} = {{ {} }}", name, slice_join(fields, TEXT(", "))), s->span}};
    }
    const struct ast_enum_decl *e = nullptr;
    EACH (candidate, file->enums) {
        if (slice_equal(candidate->name, name)) {
            e = candidate;
            break;
        }
    }
    if (e) {
        struct slice_list of = {};
        EACH (v, e->variants) {
            if (!v->fields.count) {
                PUSH(&of, v->name);
                continue;
            }
            struct slice_list rows = {};
            EACH (field, v->fields)
                PUSH(&rows, platform_row(field->name, &field->ty));
            PUSH(&of, format("{}({})", v->name, slice_join(rows, TEXT(", "))));
        }
        return (struct slice_syntax_span_pair_option){
            true, {format("enum {} = {}", name, slice_join(of, TEXT(" | "))), e->span}};
    }
    struct data_decl_list data = ast_file_data_decls(file);
    EACH (d, data) {
        if (slice_equal(d->name, name)) {
            struct slice bound = platform_refinement_text(
                vnext, (struct refinement_target){REFINEMENT_TARGET_DATA, .data = {name}});
            return (struct slice_syntax_span_pair_option){
                true, {format("data {}: {}{}", name, type_expr_text(&d->ty), bound), d->span}};
        }
    }
    if (!vnext)
        return (struct slice_syntax_span_pair_option){};
    const struct enum_vocab *of = slice_enum_vocab_map_get(vnext->enum_vocabs, name);
    if (!of)
        return (struct slice_syntax_span_pair_option){};
    struct slice_list values = {};
    EACH (v, of->values)
        PUSH(&values, format("{:?}", *v));
    return (struct slice_syntax_span_pair_option){
        true, {format("enum {} = {}", name, slice_join(values, TEXT(" | "))), of->span}};
}

// platform.rs:541-557
// Where `file` first gives `component` the argument `prop`, or uses it at all.
static struct syntax_span_option platform_call_site(const struct ast_file *file, struct slice component,
                                                    struct slice_option prop) {
    struct ast_node_ref_list uses = platform_uses(file, component);
    if (prop.some) {
        EACH (node, uses) {
            EACH (arg, (*node)->use.args) {
                if (slice_equal(arg->name, prop.value))
                    return (struct syntax_span_option){true, arg->span};
            }
        }
    }
    if (uses.count)
        return (struct syntax_span_option){true, (*FIRST(uses))->use.span};
    return (struct syntax_span_option){};
}

// platform.rs:561-621
// How `have` refuses a use that `want` admits: what differs, the prop it
// concerns and where `have` declares it.
struct slice_slice_option_syntax_span_triple_list platform_differences(
    struct ast_file_ref_ast_component_ref_pair arg0, struct ast_file_ref_ast_component_ref_pair arg1) {
    const struct ast_file *wanted = arg0.first;
    const struct ast_component *want = arg0.second;
    const struct ast_file *having = arg1.first;
    const struct ast_component *have = arg1.second;
    struct slice_slice_option_syntax_span_triple_list found = {};
    EACH (prop, want->props) {
        const struct syntax_ast_param *p = platform_prop(&have->props, prop->name);
        struct slice_option named = {true, prop->name};
        if (!p)
            platform_note(&found, format("has no prop `{}`", prop->name), named, have->span);
        else if (!platform_same_text(platform_prop_type(p), platform_prop_type(prop)))
            platform_note(&found, format("declares `{}` as `{}`", prop->name, platform_prop_type(p).value),
                          named, p->span);
        else if (platform_optional(wanted, want, prop->name) && !platform_optional(having, have, prop->name))
            platform_note(&found, format("gives `{}` no default", prop->name), named, p->span);
    }
    EACH (prop, have->props) {
        if (!platform_prop(&want->props, prop->name) && !platform_optional(having, have, prop->name))
            platform_note(&found, format("needs `{}`", prop->name), (struct slice_option){}, prop->span);
    }
    if (want->binding && !platform_same_bind(want, have))
        platform_note(&found, TEXT("declares another `bind` pair"), (struct slice_option){}, have->span);
    if (want->unnamed_slot && !have->unnamed_slot)
        platform_note(&found, TEXT("takes no such slot"), (struct slice_option){}, have->span);
    struct named_slot_list slots = ast_file_named_slots(having, have->name);
    struct named_slot_list wanted_slots = ast_file_named_slots(wanted, want->name);
    EACH (slot, wanted_slots) {
        bool given = false;
        EACH (s, slots) {
            if (slice_equal(s->name, slot->name))
                given = true;
        }
        if (!given)
            platform_note(&found, format("has no slot `@{}`", slot->name), (struct slice_option){},
                          have->span);
    }
    EACH (slot, slots) {
        if (!slot->required)
            continue;
        bool shared = false;
        EACH (s, wanted_slots) {
            if (slice_equal(s->name, slot->name) && s->required)
                shared = true;
        }
        if (!shared)
            platform_note(&found, format("needs `@{}`", slot->name), (struct slice_option){}, have->span);
    }
    EACH (exposed, want->exposes) {
        bool given = false;
        EACH (e, have->exposes) {
            if (slice_equal(e->name, exposed->name))
                given = true;
        }
        if (!given)
            platform_note(&found, format("does not give its slot `{}`", exposed->name),
                          (struct slice_option){}, have->span);
    }
    return found;
}
