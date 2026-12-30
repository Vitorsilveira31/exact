// contract/lower/src/sites.rs
#include "lower.h"

// sites.rs:37-39
bool capture_sites_is_mapped(struct capture_sites self) {
    return self.kind != CAPTURE_SITES_NONE;
}

// sites.rs:391-397
const struct sites_written *sites_origin_written(const struct sites_origin *self) {
    switch (self->kind) {
    case SITES_ORIGIN_OWN:
        return self->own.some ? &self->own.value : nullptr;
    case SITES_ORIGIN_CLASS:
        return self->class.second.some ? &self->class.second.value : nullptr;
    case SITES_ORIGIN_TAG:
    case SITES_ORIGIN_STATE:
        return nullptr;
    case SITES_ORIGIN_FOLDED:
        return self->folded.base ? sites_origin_written(self->folded.base) : nullptr;
    }
    UNREACHABLE("sites origin kind");
}

// sites.rs:401-422
static bool carries_visit(struct slice event, const struct types_ty *ty, const struct types_shapes *shapes,
                          struct slice_set *seen) {
    switch (ty->kind) {
    case TYPES_TY_LIST:
        return carries_visit(event, ty->list, shapes, seen);
    case TYPES_TY_BOUNDED_LIST:
        return carries_visit(event, ty->bounded_list.item, shapes, seen);
    case TYPES_TY_OPTION:
        return carries_visit(event, ty->option, shapes, seen);
    case TYPES_TY_RECORD:
        if (slice_equal(ty->record, event))
            return true;
        if (!slice_set_add(seen, ty->record))
            return false;
        const struct slice_types_ty_pair_list *fields =
            slice_slice_types_ty_pair_list_map_get(shapes->map, ty->record);
        if (!fields)
            return false;
        EACH (field, *fields)
            if (carries_visit(event, &field->second, shapes, seen))
                return true;
        return false;
    case TYPES_TY_TAGGED_ENUM:
        if (!slice_set_add(seen, ty->tagged_enum))
            return false;
        const struct slice_slice_types_ty_pair_list_pair_list *variants =
            slice_slice_slice_types_ty_pair_list_pair_list_map_get(shapes->tagged_enums, ty->tagged_enum);
        if (!variants)
            UNREACHABLE("tagged enum without shape");
        EACH (variant, *variants)
            EACH (field, variant->second)
                if (carries_visit(event, &field->second, shapes, seen))
                    return true;
        return false;
    default:
        return false;
    }
}

// sites.rs:401-422
bool sites_carries(struct slice event, const struct types_ty *ty, const struct types_shapes *shapes) {
    struct slice_set seen = {};
    return carries_visit(event, ty, shapes, &seen);
}

// sites.rs:425-430
void sites_compare_events(struct sites *self, const struct types_ty *a, const struct types_ty *b,
                          const struct types_shapes *shapes, struct syntax_span span) {
    // Comparing an option with none never inspects its payload.
    if (sites_carries(TEXT("FocusEvent"), a, shapes) && sites_carries(TEXT("FocusEvent"), b, shapes))
        sites_read_event_field(self, TEXT("FocusEvent"), TEXT("within"), span,
                               (struct expr_ref_types_scope_ref_pair_option){});
}

// The name of the event field that a read of `shape.field` records, empty when none is kept.
static struct slice event_field_name(struct slice shape, struct slice field) {
    if (slice_is(shape, "MouseEvent") && slice_is(field, "offsetX"))
        return TEXT("MouseEvent.offsetX");
    if (slice_is(shape, "MouseEvent") && slice_is(field, "offsetY"))
        return TEXT("MouseEvent.offsetY");
    if (slice_is(shape, "MouseEvent") && slice_is(field, "detail"))
        return TEXT("MouseEvent.detail");
    if (slice_is(shape, "PointerEvent") && slice_is(field, "characterRange"))
        return TEXT("PointerEvent.characterRange");
    if (slice_is(shape, "FocusEvent") && slice_is(field, "within"))
        return TEXT("FocusEvent.within");
    return (struct slice){};
}

// sites.rs:432-459
void sites_read_event_field(struct sites *self, struct slice shape, struct slice field,
                            struct syntax_span span, struct expr_ref_types_scope_ref_pair_option source) {
    struct slice name = event_field_name(shape, field);
    if (!name.length)
        return;
    if (slice_is(name, "FocusEvent.within")) {
        bool param = false;
        if (source.some && source.value.first->kind == EXPR_IDENT) {
            struct ref_types_ty_ref_pair_option found =
                types_scope_lookup(source.value.second, source.value.first->ident.name);
            param = found.some && found.value.first.kind == REF_PARAM;
        }
        self->reads_saved_focus |= !param;
    }
    bool fresh = false;
    struct event_field *read = slice_event_field_map_entry(&self->event_fields, name, &fresh);
    if (fresh)
        *read = (struct event_field){.first = span};
    if (self->current_action.some)
        u32_set_add(&read->actions, self->current_action.value);
}

// True when the handler's first arguments include a `FocusEvent` parameter of its action.
static bool handler_takes_focus(const struct plan *plan, const struct handlers_row *h) {
    const struct actions_row *action = plan_action(plan, h->action);
    for (uint32_t i = 0; i < h->args.len && i < action->params.len; i++) {
        uint32_t param = action->params.start + i;
        const struct types_row *ty = plan_type(plan, plan_param(plan, param)->ty);
        if (slice_is(plan_str(plan, ty->name), "FocusEvent"))
            return true;
    }
    return false;
}

// sites.rs:461-487
void sites_connect_saved_focus(struct sites *self, const struct plan *plan) {
    struct event_field *read = slice_event_field_map_get(self->event_fields, TEXT("FocusEvent.within"));
    if (!read)
        return;
    if (!self->focus_stores.count)
        return;
    // A parameter can also receive a saved event through an authored
    // argument or a component callback. A direct listener alone cannot.
    bool connects = self->reads_saved_focus;
    EACH (h, plan->handlers)
        if (!connects && u32_set_has(read->actions, h->action) && handler_takes_focus(plan, h))
            connects = true;
    EACH (a, plan->component_use_actions)
        if (!connects && u32_set_has(read->actions, a->target))
            connects = true;
    if (connects) {
        EACH (action, self->focus_stores)
            u32_set_add(&read->actions, *action);
        self->focus_stores = (struct u32_set){};
    }
}

// sites.rs:489-497
void sites_record_filter(struct sites *self, const struct tag *tag, struct syntax_span span) {
    struct slice name;
    if (tag->node_type == GENERATED_NODE_TYPE_SVG_FILTER) {
        name = TEXT("filter");
    } else if (tag->node_type == GENERATED_NODE_TYPE_SVG_FE && tag->fixed_props.count == 1
               && tag->fixed_props.at[0].first == GENERATED_PROP_ID_FE) {
        name = tag->fixed_props.at[0].second;
    } else {
        return;
    }
    struct syntax_span_set *set = slice_syntax_span_set_map_entry(&self->svg_filters, name, nullptr);
    syntax_span_set_add(set, span);
}

// sites.rs:499-529
void sites_record_bindings(struct sites *self, uint32_t node, const struct plan *plan,
                           struct ast_attr_list attrs, struct bindings_row_list bindings,
                           struct sites_origin_list origins) {
    if (!self->binding_spans.some)
        return;
    struct binding_spans *spans = &self->binding_spans.value;
    for (uint32_t i = 0; i < bindings.count && i < origins.count; i++) {
        const struct bindings_row *binding = &bindings.at[i];
        const struct sites_origin *origin = &origins.at[i];
        if (binding->kind == BINDING_KIND_PROP
            && (spans->literal_props
                // Web checks the radius against its material even for a literal.
                || binding->id == GENERATED_PROP_ID_PROGRESSIVE_BLUR_RADIUS
                || !unsettled_is_literal(plan, plan_code_at(plan, binding->expr)))) {
            const struct sites_written *written = sites_origin_written(origin);
            if (written)
                u32_u16_pair_syntax_span_map_put(&spans->props, (struct u32_u16_pair){node, binding->id},
                                                 written->span);
        }
    }
    if (plan_node(plan, node).handlers.len) {
        EACH (attr, attrs) {
            if (!attr->written)
                continue;
            struct event_kind_option event = event_kind_from_name(attr->name);
            if (event.some)
                u32_u32_pair_syntax_span_map_put(&spans->events, (struct u32_u32_pair){node, event.value},
                                                 attr->span);
        }
    }
}

// sites.rs:532-562
uint32_t sites_shared_body(struct sites *self, const struct ast_component *body,
                           struct instance_list_option instances) {
    uint32_t base = self->instances.count;
    if (instances.some) {
        EACH (instance, instances.value) {
            struct instance copy = instance_clone(instance);
            if (copy.parent.some)
                copy.parent = (struct u32_option){true, base + copy.parent.value};
            PUSH(&self->instances, copy);
        }
    } else {
        PUSH(&self->instances, ((struct instance){
                                   .component = body->name,
                                   .call = body->span,
                               }));
        EACH (n, ast_node_walk(body->view))
            if ((*n)->kind == AST_NODE_USE) {
                struct instance use = {
                    .component = (*n)->use.name,
                    .parent = {true, base},
                    .call = (*n)->use.span,
                };
                if (self->capture_uses)
                    use.span = (struct syntax_span_option){true, (*n)->use.span};
                PUSH(&self->instances, use);
            }
    }
    return base;
}

// sites.rs:569-577
void sites_region(struct sites *self, uint32_t tag, struct syntax_span span, struct u32_option active) {
    const uint32_t *owner_of_tag = u32_u32_map_get(self->region_tags, tag);
    uint32_t owner = 0;
    if (active.some)
        owner = active.value;
    else if (owner_of_tag)
        owner = *owner_of_tag;
    PUSH(&self->regions, owner);
    const struct syntax_span *found = syntax_span_syntax_span_map_get(self->extents, span);
    struct syntax_span end = found ? *found : span;
    PUSH(&self->region_spans, ((struct syntax_span_syntax_span_pair){span, end}));
}

// sites.rs:582-596
bool sites_check_regions(const struct sites *self, size_t regions, struct syntax_span at,
                         struct lower_error *error) {
    if (self->regions.count == regions && self->region_spans.count == regions)
        return true;
    *error = (struct lower_error){
        TEXT("lower-region-sites"),
        format("the plan has {} regions but lowering recorded {} region owners and {} region spans; record "
               "`Sites::region` beside each region the lowering creates",
               regions, self->regions.count, self->region_spans.count),
        at,
    };
    return false;
}

// The declared site of a named declaration.
static struct sites_declared declared_site(struct slice name, struct syntax_span span, uint32_t instance) {
    return (struct sites_declared){.name = name, .span = span, .instance = instance};
}

// The declared site of a resource, whose component is the part of its name after the last `@`.
static struct sites_declared resource_site(const struct resource_decl *r, struct slice name) {
    struct sites_declared site = declared_site(name, r->span, 0);
    struct slice before, component;
    if (slice_rsplit_once(r->name, TEXT("@"), &before, &component))
        site.component = (struct slice_option){true, component};
    return site;
}

// sites.rs:600-702
struct sites sites_declared(const struct ast_file *file, const struct expanded *ex,
                            struct capture_sites capture) {
    const struct ast_component *root = &ex->root;
    bool for_host = capture.kind == CAPTURE_SITES_ADMISSION || capture.kind == CAPTURE_SITES_PUBLICATION;
    struct sites sites = {};
    sites.capture_omissions = capture.kind == CAPTURE_SITES_WITH_OMISSIONS
                              || capture.kind == CAPTURE_SITES_ADMISSION
                              || capture.kind == CAPTURE_SITES_SELECTION
                              || (capture.kind == CAPTURE_SITES_PUBLICATION && capture.publication.omissions);
    sites.capture_uses = capture.kind != CAPTURE_SITES_VERIFICATION;
    if (for_host)
        sites.surface_signatures = (struct u32_surface_type_list_map_option){true, {}};
    sites.needs_signatures = capture.kind != CAPTURE_SITES_ADMISSION;
    if (for_host)
        sites.binding_spans = (struct binding_spans_option){
            .some = true, .value.literal_props = capture.kind == CAPTURE_SITES_ADMISSION};
    if (capture.kind == CAPTURE_SITES_ADMISSION) {
        EACH (tool, root->tools)
            PUSH(&sites.tool_names, name_spans_name(&file->names, tool->span));
        sites.translations = (struct syntax_span_set_option){true, {}};
    }
    if (capture.kind == CAPTURE_SITES_WITH_OMISSIONS || capture.kind == CAPTURE_SITES_ADMISSION
        || capture.kind == CAPTURE_SITES_PUBLICATION)
        sites.commands = (struct u32_size_pair_syntax_span_map_option){true, {}};
    sites.extents = syntax_span_syntax_span_map_clone(file->names.extents);
    sites.instances = instance_list_clone(ex->instances);
    sites.region_tags = u32_u32_map_clone(ex->region_instances);
    EACH (task, root->tasks)
        PUSH(&sites.timers, task->span);
    EACH (sequence, root->sequences)
        PUSH(&sites.sequences, sequence->span);
    for (uint32_t i = 0; i < root->states.count && i < ex->state_instances.count; i++)
        PUSH(&sites.slots,
             declared_site(root->states.at[i].name, root->states.at[i].span, ex->state_instances.at[i]));
    EACH (m, root->mutations) {
        uint32_t count = slice_set_has(ex->instance_mutations, m->name) ? 3 : 1;
        for (uint32_t i = 0; i < count; i++)
            PUSH(&sites.slots, declared_site(m->name, m->span, 0));
    }
    EACH (d, root->derives)
        PUSH(&sites.derives, declared_site(d->name, d->span, 0));
    EACH (r, root->resources)
        PUSH(&sites.resources, resource_site(r, r->name));
    EACH (r, root->resources)
        if (r->placeholder.some && !slice_equal(r->placeholder.value.source, PLACEHOLDER_EMPTY))
            PUSH(&sites.resources, resource_site(r, format("{}#else", r->name)));
    for (uint32_t i = 0; i < root->actions.count && i < ex->action_instances.count; i++)
        PUSH(&sites.actions,
             declared_site(root->actions.at[i].name, root->actions.at[i].span, ex->action_instances.at[i]));
    return sites;
}

// sites.rs:707-731
struct node_site sites_node_site(struct syntax_span span, uint32_t instance, struct u32_option parent,
                                 struct button_site_option button, struct bindings_row_list bindings,
                                 struct sites_origin_list origins,
                                 struct slice_generated_style_id_sites_origin_pair_list_pair_list looks) {
    return (struct node_site){
        .span = span,
        .end = span,
        .instance = instance,
        .parent = parent,
        .rows = sites_style_rows(bindings, origins),
        .looks = looks,
        .button = button,
    };
}

// sites.rs:734-741
struct generated_style_id_sites_origin_pair_list sites_style_rows(struct bindings_row_list bindings,
                                                                  struct sites_origin_list origins) {
    struct generated_style_id_sites_origin_pair_list rows = {};
    for (uint32_t i = 0; i < bindings.count && i < origins.count; i++) {
        if (bindings.at[i].kind != BINDING_KIND_STYLE)
            continue;
        struct generated_style_id_option row = generated_style_id_from_bit(bindings.at[i].id);
        if (row.some) {
            struct generated_style_id_sites_origin_pair pair = {row.value,
                                                                sites_origin_clone(&origins.at[i])};
            PUSH(&rows, pair);
        }
    }
    return rows;
}
