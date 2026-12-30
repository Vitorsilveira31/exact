// contract/lower/src/origin.rs
#include "lower.h"

static bool origin_served_part(const struct plan *plan, uint32_t shape, const struct collection_decl *decl,
                               const struct served_from *from, struct served_part *out,
                               struct lower_error *error);
static bool lower_lowerer_prepare_origin(struct lower_lowerer *self, struct origin_state *origin,
                                         struct lower_error *error);

// The writes of one action body that a bounded walk visits: whether one adds a row, and the
// first site of each named write with its name.
struct origin_scan {
    bool add;
    struct syntax_span_set seen;
    struct syntax_span_slice_pair_list names;
};

static void origin_collect_write(void *context, struct syntax_span at, const struct collection_write *write) {
    struct origin_scan *scan = context;
    scan->add |= write->op == COLLECTION_OP_ADD;
    if (write->result.some && syntax_span_set_add(&scan->seen, at))
        PUSH(&scan->names, {at, write->result.value.first});
}

static uint32_t origin_status_slot(struct plan_builder *b, struct slice name, struct slice subject,
                                   uint32_t ty, struct plan_code init) {
    return plan_builder_slot(b, format("#collection:{}:{}", name, subject), ty, init);
}

// The field of `fields` named `name`. A name that repeats takes its last field, as a map of
// the names read in order keeps it.
static bool origin_field_named(const struct plan *plan, struct fields_range fields, struct slice name,
                               uint32_t *out) {
    for (uint32_t i = fields.len; i-- > 0;) {
        if (slice_equal(plan_str(plan, plan_field(plan, fields.start + i)->name), name)) {
            *out = fields.start + i;
            return true;
        }
    }
    return false;
}

// origin.rs:30-35
bool origin_origin_new(const struct ast_file *file, struct origin_origin_option *out,
                       struct lower_error *error) {
    struct origin_state_option state = {};
    TRY(origin_state_new(file, &state, error));
    if (!state.some) {
        *out = (struct origin_origin_option){};
        return true;
    }
    *out = (struct origin_origin_option){.some = true, .value.state = state.value};
    return true;
}

// origin.rs:37-47
bool origin_origin_encode(struct origin_origin *self, struct plan plan,
                          struct collection_plan_u8_list_pair *out, struct lower_error *error) {
    if (self->state.decl.partition.some && self->finalize_account) {
        bool (*finalize)(void *, struct plan *, struct lower_error *) = self->finalize_account;
        self->finalize_account = nullptr;
        TRY(finalize(self->finalize_account_context, &plan, error));
    }
    return origin_state_encode(&self->state, plan, out, error);
}

// origin.rs:73-108
bool origin_state_new(const struct ast_file *file, struct origin_state_option *out,
                      struct lower_error *error) {
    struct collection_decl_list decls = ast_file_collections(file);
    struct collection_decl_ref_list refs = {};
    EACH (decl, decls)
        PUSH(&refs, decl);
    struct type_error_syntax_span_pair_option count = collections_collection_count_error(refs);
    if (count.some) {
        struct type_error refusal = count.value.first;
        *error = (struct lower_error){.id = refusal.id, .message = refusal.message, .span = refusal.span};
        return false;
    }
    const struct collection_decl *decl = FIRST(decls);
    if (!decl) {
        *out = (struct origin_state_option){};
        return true;
    }

    struct syntax_span_collection_write_ref_pair_list write_refs = name_spans_collection_writes(&file->names);
    struct syntax_span_collection_write_map writes = {};
    EACH (ref, write_refs)
        syntax_span_collection_write_map_put(&writes, ref->first, collection_write_clone(ref->second));
    struct syntax_span_list read_spans = name_spans_collection_reads(&file->names);
    struct syntax_span_set reads = {};
    EACH (at, read_spans)
        syntax_span_set_add(&reads, *at);

    struct origin_state state = {
        .decl = collection_decl_clone(decl),
        .writes = writes,
        .reads = reads,
    };
    *out = (struct origin_state_option){.some = true, .value = state};
    return true;
}

// origin.rs:110-115
bool origin_state_serves(const struct origin_state *self, struct slice source) {
    return self->decl.served.some && slice_equal(self->decl.served.value.source, source);
}

// origin.rs:117-119
void origin_state_set_paging(struct origin_state *self, struct paging paging) {
    self->paging = (struct paging_option){true, paging};
}

// origin.rs:121-185
bool origin_state_encode(struct origin_state *self, struct plan plan,
                         struct collection_plan_u8_list_pair *out, struct lower_error *error) {
    if (!self->region.some || !self->pitch.some)
        return error_err(TEXT("lower-collection-window"),
                         TEXT("place one direct collection repeat under a virtualized list "
                              "with literal estimated-item-height"),
                         self->decl.span, error);
    if (!self->types.some)
        UNREACHABLE("the collection shape is lowered first");
    uint32_t shape = self->types.value.first;
    uint32_t key = self->types.value.second;
    if (!self->statuses.some)
        UNREACHABLE("status slots are allocated first");
    uint32_t pending = self->statuses.value.first;
    uint32_t current = self->statuses.value.second;
    uint32_t failure = self->statuses.value.third;

    struct served_part_option served = {};
    if (self->decl.served.some) {
        struct served_part part;
        TRY(origin_served_part(&plan, shape, &self->decl, &self->decl.served.value, &part, error));
        served = (struct served_part_option){true, part};
    }

    struct u8_list order = {};
    if (self->decl.order_served) {
        PUSH(&order, SERVED_ORDER);
    } else {
        uint32_t order_field = key;
        if (!slice_equal(self->decl.order, self->decl.key)) {
            struct fields_range fields = plan_type(&plan, shape)->fields;
            bool found = false;
            for (uint32_t id = fields.start; !found && id < fields.start + fields.len; id++) {
                if (slice_equal(plan_str(&plan, plan_field(&plan, id)->name), self->decl.order)) {
                    order_field = id;
                    found = true;
                }
            }
            if (!found)
                UNREACHABLE("type checking admits the collection's order field");
        }
        order = collection_encode_origin_order(key, order_field, self->decl.descending);
    }

    struct collection_declaration declaration = {
        .name = self->decl.name,
        .shape = shape,
        .key = key,
        .authority = served.some ? SERVED : ORIGIN,
        .order = order,
        .region = self->region.value,
        .pitch = self->pitch.value,
        .pending = pending,
        .current = current,
        .failure = failure,
        .sites = TAKE(&self->sites),
        .entities = TAKE(&self->entities),
        .served = served,
    };
    struct collection_error refusal = {};
    bool ok;
    if (self->decl.partition.some)
        ok = collection_plan_from_plan_account(plan, declaration, account_partition_keep_sealed(), out,
                                               &refusal);
    else if (self->paging.some)
        ok = collection_plan_from_plan_paged(plan, declaration, &self->paging.value, out, &refusal);
    else
        ok = collection_plan_from_plan(plan, declaration, out, &refusal);
    if (ok)
        return true;
    *error = (struct lower_error){
        .id = TEXT("lower-collection-plan"),
        .message = collection_error_text(&refusal),
        .span = self->decl.span,
    };
    return false;
}

// origin.rs:187-189
bool origin_state_is_window(const struct origin_state *self, const struct expr *list) {
    return syntax_span_set_has(self->reads, expr_span(list));
}

// origin.rs:191-193
void origin_state_set_action(struct origin_state *self, uint32_t action) {
    self->action = action;
}

// origin.rs:195-197
bool origin_state_has_write(const struct origin_state *self, struct syntax_span at) {
    return syntax_span_collection_write_map_has(self->writes, at);
}

// origin.rs:199-209
void origin_state_list_pitch(struct origin_state *self, struct ast_attr_list attrs,
                             struct ast_node_list children) {
    if (children.count == 1 && children.at[0].kind == AST_NODE_EACH
        && origin_state_is_window(self, &children.at[0].each.list)) {
        struct f64_option pitch = {};
        EACH_BACK (attr, attrs) {
            if (slice_is(attr->name, "estimated-item-height")) {
                pitch = values_numeric_literal(&attr->value);
                break;
            }
        }
        self->pitch = pitch;
    }
}

// origin.rs:211-219
void origin_state_set_region(struct origin_state *self, const struct expr *list, uint32_t region) {
    if (origin_state_is_window(self, list))
        self->region = (struct u32_option){true, region};
}

// origin.rs:224-336
// The `fetches` row a served collection's rows come from: its source, declared with no parameters
// as a list of the collection's shape, and called with no arguments.
static bool origin_served_part(const struct plan *plan, uint32_t shape, const struct collection_decl *decl,
                               const struct served_from *from, struct served_part *out,
                               struct lower_error *error) {
    struct slice name = from->source;
    struct slice list = plan_str(plan, plan_type(plan, shape)->name);
    if (from->arguments.count)
        return error_err(
            TEXT("lower-collection-argument"),
            format("`{}` serves the whole collection: call it with no arguments, `{}()`", name, name),
            expr_span(FIRST(from->arguments)), error);

    uint32_t row = 0;
    bool found = false;
    EACH (fetch, plan->fetches) {
        if (slice_equal(plan_str(plan, plan->sources.at[fetch->source].name), name)) {
            row = fetch - plan->fetches.at;
            found = true;
            break;
        }
    }
    if (!found)
        return error_err(TEXT("lower-collection-source"),
                         format("declare `source {}() as shape {}[]` with its `url`", name, list), from->span,
                         error);

    const struct fetches_row *fetch = &plan->fetches.at[row];
    if (slice_is(plan_str(plan, fetch->body), "graphql")
        && !collection_served_graphql_pointer(plan_str(plan, fetch->pointer)))
        return error_err(
            TEXT("lower-collection-pointer"),
            format("serve `{}` from a named GraphQL root member, as in `pointer \"/data/items\"`", name),
            from->span, error);

    const struct sources_row *source = &plan->sources.at[fetch->source];
    if (source->params.len)
        return error_err(
            TEXT("lower-collection-argument"),
            format("declare `source {}()` with no parameters: it serves the whole collection", name),
            from->span, error);
    const struct types_row *ty = plan_type(plan, source->ty);
    if (ty->kind != TYPE_KIND_LIST || !ty->elem.some || ty->elem.value != shape)
        return error_err(
            TEXT("lower-collection-source"),
            format("declare `source {}() as shape {}[]`: its reply is the collection's rows", name, list),
            from->span, error);

    struct fields_range fields = plan_type(plan, shape)->fields;
    struct u32_option second_key = {};
    if (decl->second_key.some) {
        uint32_t id;
        if (origin_field_named(plan, fields, decl->second_key.value.first, &id))
            second_key = (struct u32_option){true, id};
    }
    struct slice_list field_pointers = {};
    if (decl->field_paths.count) {
        for (uint32_t i = 0; i < fields.len; i++)
            PUSH(&field_pointers, {});
        EACH (path, decl->field_paths) {
            uint32_t id;
            if (!origin_field_named(plan, fields, path->field, &id))
                return error_err(TEXT("lower-collection-field-path"),
                                 format("`{}` is not a field of shape `{}`", path->field, list),
                                 path->field_span, error);
            if (!path->pointer.length)
                return error_err(TEXT("lower-collection-field-path"), TEXT("start a field pointer with `/`"),
                                 path->pointer_span, error);
            field_pointers.at[id - fields.start] = path->pointer;
        }
        struct size_option slot = collection_invalid_field_pointer(plan, shape, field_pointers);
        if (slot.some) {
            struct slice field = plan_str(plan, plan_field(plan, fields.start + (uint32_t)slot.value)->name);
            struct syntax_span at = decl->span;
            EACH (path, decl->field_paths) {
                if (slice_equal(path->field, field)) {
                    at = path->pointer_span;
                    break;
                }
            }
            return error_err(TEXT("lower-collection-field-path"),
                             format("give `{}` a non-overlapping RFC 6901 pointer with at most {} tokens",
                                    field, FIELD_POINTER_DEPTH),
                             at, error);
        }
    }
    *out = (struct served_part){.source = row, .second_key = second_key, .field_pointers = field_pointers};
    return true;
}

// origin.rs:339-346
bool lower_lowerer_declare_origin(struct lower_lowerer *self, struct lower_error *error) {
    struct origin_state *origin = self->origin;
    if (!origin)
        return true;
    self->origin = nullptr;
    TRY(lower_lowerer_prepare_origin(self, origin, error));
    self->origin = origin;
    return true;
}

// origin.rs:348-428
static bool lower_lowerer_prepare_origin(struct lower_lowerer *self, struct origin_state *origin,
                                         struct lower_error *error) {
    struct types_ty record = {.kind = TYPES_TY_RECORD, .record = origin->decl.shape};
    uint32_t shape;
    TRY(lower_lowerer_ty_id(self, &record, &shape, error));
    const struct slice_types_ty_pair_list *declared =
        slice_slice_types_ty_pair_list_map_get(self->types->shapes.map, origin->decl.shape);
    struct slice_list entities = {};
    if (declared) {
        EACH (pair, *declared)
            PUSH(&entities, pair->second.kind == TYPES_TY_ID ? pair->second.id.entity : (struct slice){});
    }
    origin->entities = entities;

    struct origin_scan scan = {};
    EACH (action, self->root->actions) {
        uint8_t bounded;
        TRY(origin_write_bound(action->body, origin->writes, 0, (struct syntax_span_option){},
                               origin_collect_write, &scan, &bounded, error));
    }

    const struct plan *plan = plan_builder_plan(&self->b);
    struct u32_option key = {};
    struct slice_u32_pair_list fields = {};
    struct fields_range shape_fields = plan_type(plan, shape)->fields;
    for (uint32_t id = shape_fields.start; id < shape_fields.start + shape_fields.len; id++) {
        const struct fields_row *field = plan_field(plan, id);
        struct slice name = plan_str(plan, field->name);
        if (slice_equal(name, origin->decl.key))
            key = (struct u32_option){true, id};
        else if (scan.add)
            PUSH(&fields, {name, field->ty});
    }
    if (!key.some)
        UNREACHABLE("the type pass resolves the collection key");
    struct u32_option draft = {};
    if (scan.add)
        draft = (struct u32_option){true, plan_builder_record(&self->b, TEXT("#collection-add"), fields)};
    origin->types = (struct u32_u32_u32_option_triple_option){true, {shape, key.value, draft}};

    struct types_ty bool_value = {.kind = TYPES_TY_BOOL};
    uint32_t bool_ty;
    TRY(lower_lowerer_ty_id(self, &bool_value, &bool_ty, error));
    struct types_ty failure_value = origin_failure_type();
    uint32_t failure_ty;
    TRY(lower_lowerer_ty_id(self, &failure_value, &failure_ty, error));
    struct plan_code yes =
        plan_builder_constant(&self->b, &(struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = true});
    struct plan_code no =
        plan_builder_constant(&self->b, &(struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = false});
    struct plan_code none = plan_builder_constant(&self->b, &(struct plan_value){.kind = PLAN_VALUE_OPTION});

    uint32_t pending = origin_status_slot(&self->b, TEXT("pending"), origin->decl.name, bool_ty, yes);
    uint32_t current = origin_status_slot(&self->b, TEXT("current"), origin->decl.name, bool_ty, no);
    uint32_t failure = origin_status_slot(&self->b, TEXT("failure"), origin->decl.name, failure_ty, none);
    origin->statuses = (struct u32_u32_u32_triple_option){true, {pending, current, failure}};
    EACH (named, scan.names) {
        uint32_t named_pending = origin_status_slot(&self->b, TEXT("pending"), named->second, bool_ty, no);
        uint32_t named_failure =
            origin_status_slot(&self->b, TEXT("failure"), named->second, failure_ty, none);
        syntax_span_u32_u32_pair_map_put(&origin->outcomes, named->first,
                                         (struct u32_u32_pair){named_pending, named_failure});
    }
    return true;
}
