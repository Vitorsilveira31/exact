// modules/schema/src/export.rs
#include "schema-wire.h"

#define DECLARATION_KIND TEXT("module-schema")
enum : uint32_t { DECLARATION_SCHEMA_VERSION = 1 };

static bool export_fields(struct field_decl_list fields, struct slice_slice_list_map enums,
                          struct json *out, struct slice *error) {
    *out = json_object();
    EACH (field, fields) {
        struct slice type;
        TRY(export_type_string(&field->ty, enums, &type, error));
        if (field->optional && field->ty.kind != TYPE_REF_OPTION)
            type = format("option<{}>", type);
        struct json wire;
        TRY(serde_value(&module_wire_type, &field->ty, &wire, error));
        json_set(out, field->name, OBJECT({TEXT("type"), json_text(type)}, {TEXT("wire"), wire},
                                         {TEXT("optional"), json_bool(field->optional)}));
    }
    return true;
}

static bool export_slices(const struct module_schema *schema, struct json *out, struct slice *error) {
    *out = json_object();
    EACH (slice, schema->slices) {
        struct json grants;
        TRY(serde_value(&module_wire_grants, &slice->grants, &grants, error));
        struct json row = OBJECT({TEXT("linkUnit"), json_text(slice->link_unit)}, {TEXT("grants"), grants});
        struct json refused = json_object();
        EACH (provider, schema->providers)
            EACH (target, provider->targets) {
                if (!target->supported)
                    continue;
                struct slice_option why = target_support_refusal_for_slice(target, slice->name);
                if (why.some)
                    json_set(&refused, modules_target_as_str(target->target), json_text(why.value));
            }
        if (refused.object.count)
            json_set(&row, TEXT("targetRefusals"), refused);
        export_requirements(&row, slice->required_config_keys, slice->contributions);
        export_packaging_inputs(&row, slice->contributions);
        json_set(out, slice->name, row);
    }
    return true;
}

static int export_operation_order(const void *a, const void *b) {
    const struct operation_decl *const *left = a, *const *right = b;
    return slice_compare((*left)->name, (*right)->name);
}

static bool export_operations(const struct module_schema *schema, struct slice_slice_list_map enums,
                              struct json *out, struct slice *error) {
    struct operation_decl_ref_list sorted = {};
    EACH (op, schema->operations)
        PUSH(&sorted, op);
    SORT(&sorted, export_operation_order);
    struct json_list operations = {};
    EACH (item, sorted) {
        const struct operation_decl *op = *item;
        struct json answers = json_null();
        if (!modules_is_unit(&op->result)) {
            struct slice type;
            TRY(export_type_string(&op->result, enums, &type, error));
            answers = json_text(type);
        }
        struct json options, result, grants;
        TRY(export_fields(op->args, enums, &options, error));
        TRY(serde_value(&module_wire_type, &op->result, &result, error));
        TRY(serde_value(&module_wire_grants, &op->grants, &grants, error));
        struct json row = OBJECT({TEXT("name"), json_text(op->name)}, {TEXT("slice"), json_text(op->slice)},
                                 {TEXT("options"), options}, {TEXT("answers"), answers},
                                 {TEXT("result"), result}, {TEXT("grants"), grants});
        if (op->requires_user_activation)
            json_set(&row, TEXT("activation"), json_bool(true));
        if (op->read_only)
            json_set(&row, TEXT("readOnly"), json_bool(true));
        PUSH(&operations, row);
    }
    *out = json_array(operations);
    return true;
}

// A target refusal applies only when no provider serves the target.
static struct slice_option export_refusal(const struct module_schema *schema, enum modules_target target) {
    struct slice_list reasons = {};
    EACH (provider, schema->providers)
        EACH (row, provider->targets) {
            if (row->target != target)
                continue;
            if (row->supported)
                return (struct slice_option){};
            if (row->refusal_reason.some) {
                struct slice why = slice_trim(row->refusal_reason.value);
                if (why.length)
                    PUSH(&reasons, why);
            }
        }
    SORT(&reasons, slice_order);
    DEDUP(&reasons, slice_order);
    struct slice message = reasons.count
        ? slice_join(reasons, TEXT("; "))
        : format("{} is not supported on {}", schema->package_id, modules_target_as_str(target));
    return (struct slice_option){true, message};
}

static void export_targets(const struct module_schema *schema, struct json *doc) {
    struct json refusals = json_object(), requirements = json_object();
    EACH (target, MODULES_TARGET_ALL) {
        struct slice name = modules_target_as_str(*target);
        struct slice_option refusal = export_refusal(schema, *target);
        if (refusal.some) {
            json_set(&refusals, name, json_text(refusal.value));
            continue;
        }
        const struct provider_decl *provider = module_schema_default_provider(schema, *target);
        if (!provider)
            continue;
        struct json row = json_object();
        export_requirements(&row, provider->required_config_keys, provider->contributions);
        if (!modules_target_is_apple(*target))
            slice_json_map_remove(&row.object, TEXT("usageDescriptions"), nullptr);
        if (*target != MODULES_TARGET_ANDROID)
            slice_json_map_remove(&row.object, TEXT("androidPermissions"), nullptr);
        if (row.object.count)
            json_set(&requirements, name, row);
    }
    json_set(doc, TEXT("targetRefusals"), refusals);
    if (requirements.object.count)
        json_set(doc, TEXT("targetRequirements"), requirements);
}

// export.rs:15-149
bool export_declaration_json(const struct module_schema *schema, struct slice *out, struct slice *error) {
    struct schema_error_list invalid = {};
    if (!module_schema_validate(schema, &invalid)) {
        struct slice_list messages = {};
        EACH (issue, invalid)
            PUSH(&messages, schema_error_text(issue));
        *error = format("invalid {}: {}", schema->package_id, slice_join(messages, TEXT("; ")));
        return false;
    }
    struct slice_slice_list_map enums = {};
    struct json members = json_object(), shapes = json_object();
    EACH (item, schema->enums) {
        slice_slice_list_map_put(&enums, item->name, item->members);
        json_set(&members, item->name, json_texts(item->members));
    }
    EACH (shape, schema->shapes) {
        struct json fields;
        TRY(export_fields(shape->fields, enums, &fields, error));
        json_set(&shapes, shape->name, fields);
    }
    struct json slices, operations;
    TRY(export_slices(schema, &slices, error));
    TRY(export_operations(schema, enums, &operations, error));
    struct json streams = json_object(), views = json_object(), published = json_object();
    EACH (stream, schema->streams) {
        struct json row;
        TRY(serde_value(&module_wire_stream, stream, &row, error));
        if (stream->args.count) {
            struct json options;
            TRY(export_fields(stream->args, enums, &options, error));
            json_set(&row, TEXT("options"), options);
        }
        json_set(&streams, stream->name, row);
    }
    EACH (view, schema->views) {
        struct json row;
        TRY(serde_value(&module_wire_view, view, &row, error));
        json_set(&views, view->name, row);
    }
    EACH (value, schema->published_values)
        json_set(&published, value->name, json_text(value->slice));
    struct json doc = OBJECT({TEXT("kind"), json_text(DECLARATION_KIND)},
                             {TEXT("schemaVersion"), json_u64(DECLARATION_SCHEMA_VERSION)},
                             {TEXT("name"), json_text(schema->package_id)},
                             {TEXT("version"), json_text(schema->version)},
                             {TEXT("slices"), slices}, {TEXT("shapes"), shapes},
                             {TEXT("enums"), members}, {TEXT("operations"), operations},
                             {TEXT("streams"), streams}, {TEXT("views"), views},
                             {TEXT("publishedValues"), published});
    export_targets(schema, &doc);
    *out = format("{}\n", json_print_pretty(doc));
    return true;
}

// export.rs:151-177
void export_requirements(struct json *row, struct slice_list config,
                         struct bundle_contribution_list contributions) {
    if (config.count)
        json_set(row, TEXT("requiredConfigKeys"), json_texts(config));
    struct slice_list usage = {};
    EACH (contribution, contributions)
        if (contribution->kind == BUNDLE_CONTRIBUTION_INFO_PLIST
            && slice_ends(contribution->info_plist.key, TEXT("UsageDescription")))
            PUSH(&usage, contribution->info_plist.key);
    SORT(&usage, slice_order);
    DEDUP(&usage, slice_order);
    if (usage.count)
        json_set(row, TEXT("usageDescriptions"), json_texts(usage));
    struct slice_list android = {};
    EACH (contribution, contributions)
        if (contribution->kind == BUNDLE_CONTRIBUTION_ANDROID_PERMISSION)
            PUSH(&android, contribution->android_permission.name);
    SORT(&android, slice_order);
    DEDUP(&android, slice_order);
    if (android.count)
        json_set(row, TEXT("androidPermissions"), json_texts(android));
}

// export.rs:181-201
// A slice's per-target implementation files and its Android manifest fragments: what a standalone
// build of the slice compiles and packages.
void export_packaging_inputs(struct json *row, struct bundle_contribution_list contributions) {
    struct json sources = json_object();
    struct slice_list fragments = {};
    EACH (contribution, contributions) {
        if (contribution->kind == BUNDLE_CONTRIBUTION_ADAPTER_SOURCES)
            json_set(&sources, modules_target_as_str(contribution->adapter_sources.target),
                     json_texts(contribution->adapter_sources.paths));
        else if (contribution->kind == BUNDLE_CONTRIBUTION_ANDROID_MANIFEST_FRAGMENT)
            PUSH(&fragments, contribution->android_manifest_fragment.path);
    }
    if (sources.object.count)
        json_set(row, TEXT("adapterSources"), sources);
    SORT(&fragments, slice_order);
    DEDUP(&fragments, slice_order);
    if (fragments.count)
        json_set(row, TEXT("androidManifestFragments"), json_texts(fragments));
}

// export.rs:203-219
bool export_type_string(const struct type_ref *ty, struct slice_slice_list_map enums, struct slice *out,
                        struct slice *error) {
    switch (ty->kind) {
    case TYPE_REF_BOOL:
        *out = TEXT("bool");
        return true;
    case TYPE_REF_INT:
    case TYPE_REF_FLOAT:
        *out = TEXT("number");
        return true;
    case TYPE_REF_ID:
        *out = format("Id<{}>", ty->id.entity);
        return true;
    case TYPE_REF_STRING:
        *out = TEXT("string");
        return true;
    case TYPE_REF_BYTES:
        *out = TEXT("bytes");
        return true;
    case TYPE_REF_HANDLE:
        *out = format("handle<{}>", ty->handle.handle_kind);
        return true;
    case TYPE_REF_OPTION: {
        struct slice inner;
        if (!export_type_string(ty->option.inner, enums, &inner, error))
            return false;
        *out = format("option<{}>", inner);
        return true;
    }
    case TYPE_REF_LIST: {
        struct slice item;
        if (!export_type_string(ty->list.item, enums, &item, error))
            return false;
        *out = format("{}[]", item);
        return true;
    }
    case TYPE_REF_NAMED: {
        const struct slice_list *members = slice_slice_list_map_get(enums, ty->named.name);
        *out = members ? format("enum<{}>", slice_join(*members, TEXT("|"))) : ty->named.name;
        return true;
    }
    case TYPE_REF_UNIT:
        *error = TEXT("unit is not a value type");
        return false;
    }
    UNREACHABLE("export_type_string: unknown type kind");
}
