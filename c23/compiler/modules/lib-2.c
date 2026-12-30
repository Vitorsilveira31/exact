// modules/schema/src/lib.rs
#include "modules.h"


// The operations of a schema by name, for the reentrant targets of the callbacks.
MAP(operation_map, struct slice, const struct operation_decl *, slice_order);

// The names of a declaration nested in another, for the paths of its callbacks and commands.
struct two_names {
    struct slice outer, inner;
};

// Whether `name` is not a unique identifier among `seen`; a valid name is then recorded.
static bool duplicate_ident(struct slice name, struct slice_set *seen) {
    return !modules_is_ident(name) || !slice_set_add(seen, name);
}

// Whether `id` is not a unique lowercase slug among `seen`; a valid id is then recorded.
static bool duplicate_slug(struct slice id, struct slice_set *seen) {
    return !modules_is_slug(id) || !slice_set_add(seen, id);
}

// Whether every resource of `a` is in `b`.
static bool resource_key_set_subset(struct resource_key_set a, struct resource_key_set b) {
    for (uint32_t i = 0; i < a.count; i++) {
        if (!resource_key_set_has(b, a.at[i]))
            return false;
    }
    return true;
}

// The path texts of the checks, one function for each place they name.
static struct slice operation_args_path(void *context, struct slice field) {
    return format("operations.{}.args.{}", *(const struct slice *)context, field);
}

static struct slice operation_result_path(void *context) {
    return format("operations.{}.result", *(const struct slice *)context);
}

static struct slice callback_args_path(void *context, struct slice field) {
    const struct two_names *names = context;
    return format("operations.{}.callbacks.{}.args.{}", names->outer, names->inner, field);
}

static struct slice callback_result_path(void *context) {
    const struct two_names *names = context;
    return format("operations.{}.callbacks.{}.result", names->outer, names->inner);
}

static struct slice published_value_path(void *context) {
    return format("published_values.{}", *(const struct slice *)context);
}

static struct slice stream_args_path(void *context, struct slice field) {
    return format("streams.{}.args.{}", *(const struct slice *)context, field);
}

static struct slice stream_item_path(void *context) {
    return format("streams.{}.item", *(const struct slice *)context);
}

static struct slice view_props_path(void *context, struct slice field) {
    return format("views.{}.props.{}", *(const struct slice *)context, field);
}

static struct slice view_command_args_path(void *context, struct slice field) {
    const struct two_names *names = context;
    return format("views.{}.commands.{}.args.{}", names->outer, names->inner, field);
}

static struct slice view_command_result_path(void *context) {
    const struct two_names *names = context;
    return format("views.{}.commands.{}.result", names->outer, names->inner);
}

static struct slice view_event_payload_path(void *context) {
    const struct two_names *names = context;
    return format("views.{}.events.{}.payload", names->outer, names->inner);
}

// The capacity of a bounded stream: the lossless and the loss-tolerant contracts have one.
static uint32_t stream_capacity(const struct stream_contract *contract) {
    return contract->kind == STREAM_CONTRACT_LOSSLESS ? contract->lossless.capacity
                                                      : contract->loss_tolerant.capacity;
}

// Whether a provider of the schema names the Linux target as supported.
static bool any_linux_target(const struct module_schema *self) {
    EACH (p, self->providers) {
        EACH (t, p->targets) {
            if (t->target == MODULES_TARGET_LINUX && t->supported)
                return true;
        }
    }
    return false;
}

// lib.rs:953-1104
void module_schema_validate_operations(const struct module_schema *self, struct slice_set type_names,
                                       struct slice_set slice_names, struct slice_set coord_names,
                                       struct schema_error_list *errors) {
    struct operation_map op_map = {};
    bool any_reentrant = false;
    EACH (op, self->operations) {
        // An invalid name is not entered in the map.
        bool duplicate = !modules_is_ident(op->name);
        if (!duplicate) {
            bool fresh;
            *operation_map_entry(&op_map, op->name, &fresh) = op;
            duplicate = !fresh;
        }
        if (duplicate)
            PUSH(errors, {TEXT("module.schema.operation"), format("operations.{}", op->name),
                          TEXT("operation name must be a unique identifier"),
                          TEXT("rename duplicate or invalid operation names")});
        if (!slice_set_has(slice_names, op->slice))
            PUSH(errors, {TEXT("module.schema.unknown-slice"), format("operations.{}.slice", op->name),
                          format("unknown capability slice {:?}", op->slice),
                          TEXT("reference a declared slice in [[slices]]")});
        if (op->read_only
            && (op->result.kind == TYPE_REF_UNIT || op->requires_user_activation || op->requires_foreground
                || op->durable.some))
            PUSH(errors, {TEXT("module.schema.read"), format("operations.{}", op->name),
                          TEXT("a read must be a repeatable call with a non-unit result"),
                          TEXT("return a value or declare an async or present operation")});
        if (op->affinity == EXECUTION_AFFINITY_MAIN && op->sync_from_owner)
            PUSH(errors,
                 {TEXT("module.schema.sync-main-call"), format("operations.{}", op->name),
                  TEXT("owner thread cannot call a main-bound operation synchronously (LLP 1172.008 E2)"),
                  TEXT("set sync_from_owner = false and call asynchronously via later")});
        EACH (coord, op->coordinators) {
            if (!slice_set_has(coord_names, *coord))
                PUSH(errors, {TEXT("module.schema.unknown-coordinator"),
                              format("operations.{}.coordinators", op->name),
                              format("unknown host coordinator {:?}", *coord),
                              TEXT("declare the coordinator in [[coordinators]]")});
        }
        names_fields(op->args, (struct names_position){.kind = NAMES_POSITION_ARGUMENT}, type_names,
                     operation_args_path, &op->name, errors);
        modules_validate_type_ref(&op->result, type_names, operation_result_path, &op->name, errors);
        EACH (cb, op->callbacks) {
            any_reentrant |= cb->allowed_reentrant_ops.count > 0;
            if (cb->budget_ms == 0)
                PUSH(errors, {TEXT("module.schema.callback-budget"),
                              format("operations.{}.callbacks.{}", op->name, cb->name),
                              TEXT("bidirectional callback must declare a positive session-clock budget_ms"),
                              TEXT("set budget_ms > 0")});
            struct two_names names = {op->name, cb->name};
            names_fields(cb->args, (struct names_position){.kind = NAMES_POSITION_ARGUMENT}, type_names,
                         callback_args_path, &names, errors);
            modules_validate_type_ref(&cb->result, type_names, callback_result_path, &names, errors);
        }
    }
    if (!any_reentrant)
        return;
    // Validate statically declared reentrant callback targets form subsets of the outer lease (E2).
    EACH (op, self->operations) {
        bool reentrant = false;
        EACH (cb, op->callbacks)
            reentrant |= cb->allowed_reentrant_ops.count > 0;
        if (!reentrant)
            continue;
        struct resource_key_set outer_resources = modules_effective_resources(self, op);
        EACH (cb, op->callbacks) {
            EACH (target_name, cb->allowed_reentrant_ops) {
                if (!op->retain_lease_across_callbacks) {
                    PUSH(errors,
                         {TEXT("module.schema.reentrant-without-retained-lease"),
                          format("operations.{}.callbacks.{}", op->name, cb->name),
                          format("callback {:?} lists reentrant target {:?} but outer op does not set "
                                 "retain_lease_across_callbacks = true",
                                 cb->name, *target_name),
                          TEXT("set retain_lease_across_callbacks = true or clear allowed_reentrant_ops")});
                    continue;
                }
                const struct operation_decl **target_op = operation_map_get(op_map, *target_name);
                if (!target_op) {
                    PUSH(errors, {TEXT("module.schema.unknown-reentrant-target"),
                                  format("operations.{}.callbacks.{}", op->name, cb->name),
                                  format("unknown reentrant target operation {:?}", *target_name),
                                  TEXT("reference an operation declared in [[operations]]")});
                    continue;
                }
                struct resource_key_set inner_resources = modules_effective_resources(self, *target_op);
                if (!resource_key_set_subset(inner_resources, outer_resources))
                    PUSH(errors, {TEXT("module.schema.reentrant-resource-expansion"),
                                  format("operations.{}.callbacks.{}", op->name, cb->name),
                                  format("reentrant target {:?} requests resources outside outer op {:?}'s "
                                         "declared lease set (LLP 1172.008 E2)",
                                         *target_name, op->name),
                                  TEXT("acquire all required resources in the outer operation's declared set "
                                       "or remove the reentrant edge")});
            }
        }
    }
}

// lib.rs:1106-1195
void module_schema_validate_published_and_streams(const struct module_schema *self,
                                                  struct slice_set type_names, struct slice_set slice_names,
                                                  struct schema_error_list *errors) {
    struct slice_set pseen = {};
    EACH (pv, self->published_values) {
        names_check(pv->name, (struct names_position){.kind = NAMES_POSITION_VALUE}, published_value_path,
                    &pv->name, errors);
        if (duplicate_ident(pv->name, &pseen))
            PUSH(errors, {TEXT("module.schema.published"), format("published_values.{}", pv->name),
                          TEXT("published value name must be a unique identifier"),
                          TEXT("rename duplicate or invalid published value")});
        if (!slice_set_has(slice_names, pv->slice))
            PUSH(errors,
                 {TEXT("module.schema.unknown-slice"), format("published_values.{}.slice", pv->name),
                  format("unknown capability slice {:?}", pv->slice), TEXT("reference a declared slice")});
        modules_validate_type_ref(&pv->ty, type_names, published_value_path, &pv->name, errors);
    }
    struct slice_set sseen = {};
    EACH (st, self->streams) {
        if (duplicate_ident(st->name, &sseen))
            PUSH(errors, {TEXT("module.schema.stream"), format("streams.{}", st->name),
                          TEXT("stream name must be a unique identifier"),
                          TEXT("rename duplicate or invalid stream")});
        if (!slice_set_has(slice_names, st->slice))
            PUSH(errors,
                 {TEXT("module.schema.unknown-slice"), format("streams.{}.slice", st->name),
                  format("unknown capability slice {:?}", st->slice), TEXT("reference a declared slice")});
        switch (st->contract.kind) {
        case STREAM_CONTRACT_LATEST_VALUE:
            if (st->contract.latest_value.window_ms == 0)
                PUSH(errors, {TEXT("module.schema.stream-window"), format("streams.{}.contract", st->name),
                              TEXT("latest-value stream window_ms must be > 0"),
                              TEXT("set window_ms to a positive value such as 16")});
            break;
        case STREAM_CONTRACT_LOSSLESS:
        case STREAM_CONTRACT_LOSS_TOLERANT:
            if (stream_capacity(&st->contract) == 0)
                PUSH(errors,
                     {TEXT("module.schema.stream-capacity"), format("streams.{}.contract", st->name),
                      TEXT("bounded stream capacity must be > 0"), TEXT("set capacity to a positive bound")});
            break;
        }
        names_fields(st->args, (struct names_position){.kind = NAMES_POSITION_ARGUMENT}, type_names,
                     stream_args_path, &st->name, errors);
        modules_validate_type_ref(&st->item, type_names, stream_item_path, &st->name, errors);
    }
}

// lib.rs:1197-1287
void module_schema_validate_views(const struct module_schema *self, struct slice_set type_names,
                                  struct slice_set slice_names, struct schema_error_list *errors) {
    struct slice_set vseen = {};
    bool on_linux = any_linux_target(self);
    EACH (v, self->views) {
        bool tag = slice_contains(v->name, TEXT("-")) && modules_is_slug(v->name);
        if (!(modules_is_ident(v->name) || tag) || !slice_set_add(&vseen, v->name))
            PUSH(errors,
                 {TEXT("module.schema.view"), format("views.{}", v->name),
                  TEXT("view name must be a unique identifier"), TEXT("rename duplicate or invalid view")});
        if (!slice_set_has(slice_names, v->slice))
            PUSH(errors,
                 {TEXT("module.schema.unknown-slice"), format("views.{}.slice", v->name),
                  format("unknown capability slice {:?}", v->slice), TEXT("reference a declared slice")});
        names_fields(v->props, (struct names_position){.kind = NAMES_POSITION_PROPERTY}, type_names,
                     view_props_path, &v->name, errors);
        struct slice_set cseen = {};
        EACH (cmd, v->commands) {
            struct two_names names = {v->name, cmd->name};
            if (duplicate_ident(cmd->name, &cseen))
                PUSH(errors,
                     {TEXT("module.schema.view-command"), format("views.{}.commands.{}", v->name, cmd->name),
                      TEXT("view command name must be unique per view"), TEXT("rename duplicate command")});
            names_fields(cmd->args, (struct names_position){.kind = NAMES_POSITION_COMMAND_ARGUMENT},
                         type_names, view_command_args_path, &names, errors);
            modules_validate_type_ref(&cmd->result, type_names, view_command_result_path, &names, errors);
            if (view_command_decl_answers(cmd) && cmd->replay != VIEW_REPLAY_POLICY_ONCE)
                PUSH(errors, {TEXT("module.schema.view-command-answer"), view_command_result_path(&names),
                              TEXT("a view command that answers its caller cannot run again"),
                              TEXT("declare it `once`")});
            struct slice method = names_snake_case(cmd->name);
            bool reserved_method = slice_in(method, "new", "widget", "update", "command");
            if (on_linux && view_command_decl_answers(cmd) && reserved_method)
                PUSH(errors,
                     {TEXT("module.schema.view-command"), format("views.{}.commands.{}", v->name, cmd->name),
                      format("a Linux view has a method named `{}`", cmd->name), TEXT("rename the command")});
        }
        struct slice_set eseen = {};
        EACH (ev, v->events) {
            if (duplicate_ident(ev->name, &eseen))
                PUSH(errors,
                     {TEXT("module.schema.view-event"), format("views.{}.events.{}", v->name, ev->name),
                      TEXT("view event name must be unique per view"), TEXT("rename duplicate event")});
            struct two_names names = {v->name, ev->name};
            modules_validate_type_ref(&ev->payload, type_names, view_event_payload_path, &names, errors);
        }
    }
}

// lib.rs:1289-1313
void module_schema_validate_activation_roots(const struct module_schema *self, struct slice_set slice_names,
                                             struct schema_error_list *errors) {
    struct slice_set seen = {};
    EACH (root, self->activation_roots) {
        if (duplicate_slug(root->id, &seen))
            PUSH(errors, {TEXT("module.schema.activation-root"), format("activation_roots.{}", root->id),
                          TEXT("activation root id must be a unique lowercase slug"),
                          TEXT("rename duplicate or invalid activation root")});
        if (!slice_set_has(slice_names, root->slice))
            PUSH(errors,
                 {TEXT("module.schema.unknown-slice"), format("activation_roots.{}.slice", root->id),
                  format("unknown capability slice {:?}", root->slice), TEXT("reference a declared slice")});
    }
}

// lib.rs:1319-1324
const struct provider_decl *module_schema_default_provider(const struct module_schema *self,
                                                           enum modules_target target) {
    EACH (p, self->providers) {
        EACH (t, p->default_for_targets) {
            if (*t == target)
                return p;
        }
    }
    return FIRST(self->providers);
}

// lib.rs:1333-1345
// Effective globally ordered resource set for an operation, combining its package resources and
// any host OS coordinators (addressed under synthetic `"host-coordinator"` package key).
struct resource_key_set modules_effective_resources(const struct module_schema *schema,
                                                           const struct operation_decl *op) {
    struct resource_key_set set = {};
    EACH (r, op->resources)
        resource_key_set_add(&set, *r);
    EACH (coord, op->coordinators)
        resource_key_set_add(&set, resource_key_new(format("coordinator:{}", schema->package_id), *coord));
    return set;
}

// lib.rs:1347-1404
void modules_validate_type_ref(const struct type_ref *ty, struct slice_set known,
                               struct slice (*path)(void *context), void *context,
                               struct schema_error_list *errors) {
    if (ty->kind == TYPE_REF_INT && ty->int_.min.some && ty->int_.max.some
        && ty->int_.min.value > ty->int_.max.value) {
        PUSH(errors, {TEXT("module.schema.range"), path(context),
                      format("integer min ({}) exceeds max ({})", ty->int_.min.value, ty->int_.max.value),
                      TEXT("ensure min <= max")});
    } else if (ty->kind == TYPE_REF_FLOAT) {
        struct f64_option lo = ty->float_.min, hi = ty->float_.max;
        if ((lo.some && !isfinite(lo.value)) || (hi.some && !isfinite(hi.value)))
            PUSH(errors, {TEXT("module.schema.range"), path(context), TEXT("float bounds must be finite"),
                          TEXT("use finite min/max values")});
        else if (lo.some && hi.some && lo.value > hi.value)
            PUSH(errors,
                 {TEXT("module.schema.range"), path(context),
                  format("float min ({}) exceeds max ({})", lo.value, hi.value), TEXT("ensure min <= max")});
    } else if (ty->kind == TYPE_REF_OPTION) {
        modules_validate_type_ref(ty->option.inner, known, path, context, errors);
    } else if (ty->kind == TYPE_REF_LIST) {
        modules_validate_type_ref(ty->list.item, known, path, context, errors);
    } else if (ty->kind == TYPE_REF_ID && !modules_is_ident(ty->id.entity)) {
        PUSH(errors,
             {TEXT("module.schema.invalid-id"), path(context),
              format("invalid Id entity {:?}", ty->id.entity), TEXT("use an identifier as the Id entity")});
    } else if (ty->kind == TYPE_REF_NAMED && !slice_set_has(known, ty->named.name)) {
        PUSH(errors, {TEXT("module.schema.unknown-type"), path(context),
                      format("unknown named type {:?}", ty->named.name),
                      TEXT("declare the shape or enum in the same schema")});
    }
}

// lib.rs:1406-1411
bool modules_is_slug(struct slice s) {
    if (!s.length)
        return false;
    for (uint32_t i = 0; i < s.length; i++) {
        if (!(is_ascii_lower(s.at[i]) || is_ascii_digit(s.at[i]) || s.at[i] == '-'))
            return false;
    }
    return is_ascii_lower(s.at[0]);
}

// lib.rs:1414-1418
bool modules_is_ident(struct slice s) {
    if (!s.length || !is_ascii_letter(s.at[0]))
        return false;
    for (uint32_t i = 0; i < s.length; i++) {
        if (!(is_ascii_alphanumeric(s.at[i]) || s.at[i] == '_'))
            return false;
    }
    return true;
}
