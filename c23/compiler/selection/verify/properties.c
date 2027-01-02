// session/verify/src/properties.rs; property claims use the caller's session arena.
// Include after walk.inc and properties.inc in the walk translation unit.

struct properties_instance_scope {
    struct slice instance_id;
    bool slot_scope_complete;
    struct verify_property_slot_binding_list slot_bindings;
};
LIST(properties_instance_scope_list, struct properties_instance_scope);

static struct slice properties_scope_logical_slot(const struct ast_component *component,
                                                  struct slice expanded_name) {
    struct slice base = expanded_name;
    for (size_t i = 0; i < expanded_name.length; i++)
        if (expanded_name.at[i] == '#') {
            base = (struct slice){expanded_name.at, i};
            break;
        }
    EACH (state, component->states)
        if (slice_equal(state->name, base))
            return state->name;
    return (struct slice){};
}

static bool properties_scope_build(const struct ast_component *component,
                                   const struct expanded *expanded, uint32_t instance,
                                   struct properties_instance_scope *scope) {
    if (expanded->root.states.count != expanded->state_instances.count)
        return false;
    scope->instance_id = properties_sites_instance_id(instance);
    for (uint32_t i = 0; i < expanded->root.states.count; i++) {
        if (expanded->state_instances.at[i] != instance)
            continue;
        const struct ast_binding *state = &expanded->root.states.at[i];
        struct slice logical = properties_scope_logical_slot(component, state->name);
        if (logical.length)
            PUSH(&scope->slot_bindings,
                 ((struct verify_property_slot_binding){logical, state->name}));
    }
    scope->slot_scope_complete = true;
    return true;
}

static struct properties_instance_scope_list properties_scopes_for(
    const struct ast_component *component, const struct expanded *expanded) {
    struct properties_instance_scope_list scopes = {};
    for (uint32_t i = 0; i < expanded->instances.count; i++) {
        if (!slice_equal(expanded->instances.at[i].component, component->name))
            continue;
        struct properties_instance_scope scope = {};
        (void)properties_scope_build(component, expanded, i, &scope);
        PUSH(&scopes, scope);
    }
    return scopes;
}

static bool properties_project_state(const struct verify_state *source,
                                     const struct properties_instance_scope *scope,
                                     struct verify_state *out) {
    if (!scope->slot_scope_complete)
        return false;
    *out = *source;
    out->observed.writes = (struct verify_write_list){};
    EACH (binding, scope->slot_bindings) {
        EACH (write, source->observed.writes) {
            if (!slice_equal(write->slot, binding->observed_slot))
                continue;
            struct verify_write projected = *write;
            projected.slot = binding->logical_slot;
            struct slice raw = slice_trim(write->value);
            if (slice_equal(raw, TEXT("none")) || slice_equal(raw, TEXT("()"))) {
                projected.value = TEXT("null");
            } else {
                struct json parsed = {};
                struct slice error = {};
                if (!json_parse(raw, &parsed, &error))
                    projected.value = json_string(raw);
            }
            PUSH(&out->observed.writes, projected);
            break;
        }
        for (uint32_t i = 0; i < out->observed.writes.count; i++)
            for (uint32_t j = i + 1; j < out->observed.writes.count; j++)
                if (slice_equal(out->observed.writes.at[i].slot,
                                out->observed.writes.at[j].slot))
                    return false;
    }
    return true;
}

static struct json properties_walk_evidence(const struct verify_walk *walk) {
    bool exhaustive = walk->cut == 0
                      && (walk->merge_kind == 2 || verify_walk_exact_is_exhaustive(walk));
    struct json evidence = json_object();
    struct json details = json_object();
    json_set(&details, TEXT("budget"), json_u64(walk->budget));
    json_set(&details, TEXT("cut"), json_u64(walk->cut));
    json_set(&details, TEXT("deepest"), json_u64(walk->deepest));
    json_set(&details, TEXT("depth"), json_u64(walk->depth));
    json_set(&details, TEXT("elapsed_ms"), json_u64((uint64_t)walk->elapsed_ms));
    json_set(&details, TEXT("events"), json_u64(walk->events));
    json_set(&details, TEXT("fixed"), json_texts(walk->fixed));
    json_set(&details, TEXT("merge"), json_text(walk->merge_word));
    json_set(&details, TEXT("roots"), json_texts(walk->roots));
    json_set(&details, TEXT("states"), json_u64(walk->states.count));
    json_set(&details, TEXT("varied"), json_texts(walk->varied));
    struct slice_list degraded = {};
    if (walk->merge_kind == 1 && walk->projection_degraded)
        PUSH(&degraded, TEXT("canonical projection is degraded"));
    if (walk->merge_kind == 1 && walk->exact_falsified)
        PUSH(&degraded, TEXT("merge-falsification replay failed"));
    if (walk->merge_kind == 1 && walk->projection_opaque.count)
        EACH (field, walk->projection_opaque)
            if (*field == VERIFY_PROJECTION_OPAQUE_CORE_ENGINE_NATIVE)
                PUSH(&degraded, TEXT("CoreEngine.native is opaque"));
    if (degraded.count)
        json_set(&details, TEXT("exact_degraded"), json_texts(degraded));
    json_set(&evidence, TEXT("kind"),
             json_text(exhaustive ? TEXT("exhaustive") : TEXT("tested")));
    json_set(&evidence, TEXT("walk"), details);
    return evidence;
}

static struct json properties_checked_evidence(struct slice validator_name) {
    struct json evidence = json_object();
    struct json validation = json_object();
    json_set(&validation, TEXT("validator"), json_text(validator_name));
    json_set(&evidence, TEXT("kind"), json_text(TEXT("checked")));
    json_set(&evidence, TEXT("walk"), validation);
    return evidence;
}

static struct slice properties_state_values(const struct verify_state *state,
                                            const struct properties_instance_scope *scope) {
    struct builder out = {};
    bool first = true;
    EACH (binding, scope->slot_bindings) {
        if (slice_find(binding->logical_slot, TEXT("."), 0) != NONE)
            continue;
        EACH (write, state->observed.writes) {
            if (!slice_equal(write->slot, binding->logical_slot))
                continue;
            struct json parsed = {};
            struct slice error = {};
            if (!json_parse(write->value, &parsed, &error))
                continue;
            if (!first)
                put(&out, TEXT(", "));
            switch (parsed.kind) {
            case JSON_BOOL:
                put_format(&out, "{}={}", binding->logical_slot,
                           parsed.boolean ? TEXT("true") : TEXT("false"));
                break;
            case JSON_UNSIGNED:
                put_format(&out, "{}={}", binding->logical_slot, parsed.whole);
                break;
            case JSON_SIGNED:
                put_format(&out, "{}={}", binding->logical_slot, parsed.negative);
                break;
            case JSON_DOUBLE:
                put_format(&out, "{}={}", binding->logical_slot, parsed.number);
                break;
            case JSON_STRING:
                put_format(&out, "{}={:?}", binding->logical_slot, parsed.string);
                break;
            case JSON_NULL:
                put_format(&out, "{}=none", binding->logical_slot);
                break;
            default:
                continue;
            }
            first = false;
            break;
        }
    }
    return built(&out);
}

static struct json properties_false_claim(
    struct verify_app *app, const struct verify_walk *walk,
    const struct property_decl *property, const struct verify_state *state,
    const struct verify_state *old_state, const struct expr *expression,
    const struct ast_component *component,
    const struct properties_instance_scope *scope, struct slice_list assumptions) {
    struct verify_state replay_state = {};
    struct slice checkpoint = {};
    struct slice error = {};
    if (!verify_property_replay_state(app, walk, state, &replay_state, &checkpoint, &error))
        return verify_property_unknown_claim(
            property, format("a counterexample that replays ({})",
                             error.length ? error : TEXT("state key changed")),
            format("property violated at `{}`", verify_path_text(&state->path)));

    struct verify_state scoped_current = {};
    if (!properties_project_state(&replay_state, scope, &scoped_current))
        return verify_property_unknown_claim(
            property, TEXT("complete component instance slot projection"),
            TEXT("replayed state could not be projected to the property instance"));

    struct verify_state replay_old = {};
    const struct verify_state *old_for_check = nullptr;
    if (old_state) {
        struct verify_state old_replay_state = {};
        struct slice old_error = {};
        if (!verify_property_replay_state(app, walk, old_state, &old_replay_state,
                                          nullptr, &old_error))
            return verify_property_unknown_claim(
                property, format("a prior state that replays ({})",
                                 old_error.length ? old_error : TEXT("state key changed")),
                TEXT("cannot confirm old(...) against the replayed prior state"));
        if (!properties_project_state(&old_replay_state, scope, &replay_old))
            return verify_property_unknown_claim(
                property, TEXT("complete prior-state slot projection"),
                TEXT("replayed prior state could not be projected to the property instance"));
        old_for_check = &replay_old;
    }

    const struct verify_property_context context = {.component = component};
    struct verify_property_eval checked = verify_property_expr_with_context(
        expression, &scoped_current, old_for_check, &context, 0);
    if (!checked.known || checked.value.kind != VERIFY_PROPERTY_BOOL || checked.value.boolean)
        return verify_property_unknown_claim(
            property, TEXT("a counterexample that replays the property violation"),
            TEXT("replay did not confirm the same false property result"));

    struct json witness = json_object();
    struct slice_list inputs = {};
    EACH (input, state->path)
        PUSH(&inputs, verify_input_text(input));
    json_set(&witness, TEXT("inputs"), json_texts(inputs));
    json_set(&witness, TEXT("checkpoint"), json_text(checkpoint));
    struct json claim = json_object();
    json_set(&claim, TEXT("assumes"), json_texts(assumptions));
    json_set(&claim, TEXT("counterexample"), witness);
    json_set(&claim, TEXT("detail"),
             json_text(format("property violated at `{}` (state values: {})",
                             verify_path_text(&state->path),
                             properties_state_values(&scoped_current, scope))));
    json_set(&claim, TEXT("evidence"), properties_walk_evidence(walk));
    json_set(&claim, TEXT("fact"), json_text(property->name));
    json_set(&claim, TEXT("verdict"), json_text(TEXT("false")));
    return claim;
}

static void properties_eval_over_walk(
    struct verify_app *app, const struct verify_walk *walk,
    const struct verify_property_site *site,
    const struct expanded *expanded,
    const struct property_arrival_provenance_list *provenance,
    struct slice cert_reason, const struct property_program_footprints *footprints,
    struct json *properties) {
    const struct property_decl *property = site->property;
    const struct ast_component *component = site->component;
    struct properties_instance_scope_list scopes = properties_scopes_for(component, expanded);
    struct slice_list assumptions =
        verify_property_locality_assumptions(component, property, footprints);

    if (!scopes.count) {
        PUSH(&properties->array, verify_property_unknown_claim(
            property, cert_reason.length ? cert_reason : TEXT("a reached component instance"),
            TEXT("no instance of the component was reached")));
        return;
    }
    if (site->matching_instances != scopes.count) {
        PUSH(&properties->array, verify_property_unknown_claim(
            property, TEXT("complete component instance scopes"),
            TEXT("component instance scope data is incomplete")));
        return;
    }
    if (property->kind.kind == PROPERTY_KIND_AFTER && scopes.count > 1) {
        PUSH(&properties->array, verify_property_unknown_claim(
            property,
            format("use `{}` once, or move `after \"{}\"` to a component that is used once",
                   component->name, property->kind.after),
            format("`{}` checks `after \"{}\"` in `{}`, which is used {} times. The walk cannot tell which use ran the action",
                   property->name, property->kind.after, component->name,
                   (uint64_t)scopes.count)));
        return;
    }

    struct verify_property_target_list targets = {};
    if (property->kind.kind == PROPERTY_KIND_ALWAYS) {
        EACH (state, walk->states)
            PUSH(&targets, ((struct verify_property_target){.state = state}));
    } else if (property->kind.kind == PROPERTY_KIND_CLOCK) {
        EACH (arrival, walk->arrivals) {
            if (arrival->input.kind != VINPUT_TIMER)
                continue;
            if (arrival->target >= walk->states.count
                || arrival->parent >= walk->states.count) {
                PUSH(&properties->array, verify_property_unknown_claim(
                    property, TEXT("valid clock-arrival state indices"),
                    TEXT("a clock arrival references a missing walk state")));
                return;
            }
            const struct verify_state *state = &walk->states.at[arrival->target];
            const struct verify_state *old_state = &walk->states.at[arrival->parent];
            struct verify_state counterexample = *state;
            counterexample.path = old_state->path;
            PUSH(&counterexample.path, arrival->input);
            PUSH(&targets, ((struct verify_property_target){state, old_state, counterexample}));
        }
    } else if (property->kind.kind == PROPERTY_KIND_AFTER) {
        struct property_arrival_selection selected = properties_arrival_select_after(
            provenance, site->eligible_action_keys, component->name, site->instance_id,
            site->matching_instances);
        if (!selected.known) {
            PUSH(&properties->array, verify_property_unknown_claim(
                property, selected.obligation, selected.detail));
            return;
        }
        EACH (match, selected.matches) {
            const struct property_arrival_provenance *arrival = match->arrival;
            if (!arrival->input || arrival->target_state >= walk->states.count
                || arrival->parent_state >= walk->states.count) {
                PUSH(&properties->array, verify_property_unknown_claim(
                    property, TEXT("valid after-arrival state indices and input"),
                    TEXT("an after arrival references incomplete walk provenance")));
                return;
            }
            const struct verify_state *state = &walk->states.at[arrival->target_state];
            const struct verify_state *old_state = &walk->states.at[arrival->parent_state];
            struct verify_state counterexample = *state;
            counterexample.path = old_state->path;
            PUSH(&counterexample.path, *arrival->input);
            PUSH(&targets, ((struct verify_property_target){state, old_state, counterexample}));
        }
    } else {
        PUSH(&properties->array, verify_property_unknown_claim(
            property, cert_reason,
            TEXT("property kind is not evaluated dynamically by hostless walk")));
        return;
    }

    if (!targets.count) {
        PUSH(&properties->array, verify_property_unknown_claim(
            property,
            format("reach the property's triggering transition or certify statically ({})",
                   cert_reason.length ? cert_reason : TEXT("property kind requires walk")),
            TEXT("no reached state triggered this property")));
        return;
    }

    uint32_t checked_count = 0;
    EACH (target, targets) {
        if (verify_cancelled(app)) {
            PUSH(&properties->array, verify_property_unknown_claim(
                property, TEXT("verification completion"), TEXT("verification was cancelled")));
            return;
        }
        EACH (scope, scopes) {
            if (!scope->slot_scope_complete) {
                PUSH(&properties->array, verify_property_unknown_claim(
                    property, TEXT("complete component instance slot projection"),
                    TEXT("component instance slot mapping is incomplete")));
                return;
            }
            EACH (line, property->lines) {
                const struct verify_property_context context = {.component = component};
                struct verify_state current = {}, old = {};
                if (!properties_project_state(target->state, scope, &current)
                    || (target->old_state
                        && !properties_project_state(target->old_state, scope, &old))) {
                    PUSH(&properties->array, verify_property_unknown_claim(
                        property, TEXT("complete component instance slot projection"),
                        TEXT("component instance slot projection is incomplete")));
                    return;
                }
                struct verify_property_eval evaluated = verify_property_expr_with_context(
                    &line->form.expr, &current, target->old_state ? &old : nullptr,
                    &context, 0);
                if (!evaluated.known) {
                    PUSH(&properties->array, verify_property_unknown_claim(
                        property,
                        format("evaluate property expression ({}); static certifier: {}",
                               evaluated.why,
                               cert_reason.length ? cert_reason : TEXT("property kind requires walk")),
                        TEXT("property expression could not be evaluated on walk state")));
                    return;
                }
                if (evaluated.value.kind != VERIFY_PROPERTY_BOOL) {
                    PUSH(&properties->array, verify_property_unknown_claim(
                        property, TEXT("boolean property expression"),
                        TEXT("property did not evaluate to a boolean")));
                    return;
                }
                if (!evaluated.value.boolean) {
                    PUSH(&properties->array, properties_false_claim(
                        app, walk, property, &target->counterexample, target->old_state,
                        &line->form.expr, component, scope, assumptions));
                    return;
                }
            }
        }
        checked_count++;
    }

    if (!checked_count) {
        PUSH(&properties->array, verify_property_unknown_claim(
            property, TEXT("at least one reached state or matching transition"),
            TEXT("property has no reached state to check")));
        return;
    }
    struct json claim = json_object();
    json_set(&claim, TEXT("assumes"), json_texts(assumptions));
    json_set(&claim, TEXT("detail"),
             json_text(format("held across {} {}(s)", (uint64_t)checked_count,
                              property->kind.kind == PROPERTY_KIND_ALWAYS
                                  ? TEXT("reached state") : TEXT("transition"))));
    json_set(&claim, TEXT("evidence"), properties_walk_evidence(walk));
    json_set(&claim, TEXT("fact"), json_text(property->name));
    json_set(&claim, TEXT("verdict"), json_text(TEXT("held")));
    PUSH(&properties->array, claim);
}

static void properties_check_one(
    struct verify_app *app, const struct verify_walk *walk,
    const struct verify_property_site *site,
    const struct property_arrival_provenance_list *provenance,
    const struct ast_file *file, const struct expanded *expanded,
    struct property_cert_linear_session *linear_session,
    const struct property_program_footprints *footprints, struct json *properties) {
    const struct property_decl *property = site->property;
    if (!property)
        return;
    if (!site->component) {
        PUSH(&properties->array, verify_property_unknown_claim(
            property, TEXT("component owning the property"),
            TEXT("property declaration has no resolved component")));
        return;
    }

    struct verify_property_cert_result certificate =
        verify_property_certify(file, expanded, site->component, property,
                                linear_session, footprints);
    bool all_frame = property->lines.count != 0;
    bool all_expressions = property->lines.count != 0;
    struct slice cert_reason = certificate.reason;
    EACH (line, property->lines) {
        all_frame &= line->form.kind == PROPERTY_FORM_ONLY_WRITES;
        all_expressions &= line->form.kind == PROPERTY_FORM_EXPR;
    }
    if (certificate.status == VERIFY_PROPERTY_CERT_CHECKED) {
        struct slice validator = all_frame ? TEXT("contract-effect-footprint-frame")
                                           : TEXT("contract-certify-validator");
        json_set(&certificate.claim, TEXT("evidence"), properties_checked_evidence(validator));
        PUSH(&properties->array, certificate.claim);
        return;
    }
    if (certificate.status == VERIFY_PROPERTY_CERT_INVALID) {
        PUSH(&properties->array, verify_property_unknown_claim(
            property, certificate.reason,
            TEXT("internal validator mismatch; checked certificate was not accepted")));
        return;
    }
    if (certificate.status == VERIFY_PROPERTY_CERT_UNKNOWN) {
        if (all_frame) {
            PUSH(&properties->array, verify_property_unknown_claim(
                property, certificate.reason,
                TEXT("static write-frame property could not be certified")));
            return;
        }
        if (!all_expressions) {
            PUSH(&properties->array, verify_property_unknown_claim(
                property, certificate.reason,
                TEXT("property requires static certification or unsupported form")));
            return;
        }
    } else if (certificate.status == VERIFY_PROPERTY_CERT_NOT_APPLICABLE) {
        cert_reason = TEXT("property kind requires walk or frame");
        if (!all_expressions) {
            PUSH(&properties->array, verify_property_unknown_claim(
                property, cert_reason,
                TEXT("property requires static certification or unsupported form")));
            return;
        }
    }

    if (!all_expressions) {
        PUSH(&properties->array, verify_property_unknown_claim(
            property, cert_reason,
            TEXT("property requires static certification or unsupported form")));
        return;
    }
    properties_eval_over_walk(app, walk, site, expanded, provenance, cert_reason,
                              footprints, properties);
}

void verify_named_properties(
    struct verify_app *app, const struct verify_walk *walk,
    const struct verify_property_site_list *sites,
    const struct property_arrival_provenance_list *provenance,
    const struct ast_file *file, const struct expanded *expanded,
    struct property_cert_linear_session *linear_session, struct json *properties) {
    struct property_program_footprints footprints = {};
    if (!properties_cert_compute_footprints(file, expanded, &footprints)) {
        EACH (site, *sites)
            if (site->property)
                PUSH(&properties->array, verify_property_unknown_claim(
                    site->property, TEXT("complete AST effect footprints"),
                    TEXT("component/action footprints could not be computed")));
        return;
    }
    EACH (site, *sites)
        properties_check_one(app, walk, site, provenance, file, expanded,
                             linear_session, &footprints, properties);
}
