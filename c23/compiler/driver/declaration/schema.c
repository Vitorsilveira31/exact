// contract/cli/src/declaration/schema.rs
#include "schema-view.h"

// The `#[derive(Deserialize)]` readers of the module schema. Each member is read in the order of the
// JSON keys, as serde reads a map; then the first required member that is missing is reported.
enum schema_slot_type : uint8_t {
    SCHEMA_SLOT_TEXT,
    SCHEMA_SLOT_BOOL,
    SCHEMA_SLOT_I64,
    SCHEMA_SLOT_F64,
    SCHEMA_SLOT_U32,
    SCHEMA_SLOT_TYPE,
    SCHEMA_SLOT_BOX_TYPE,
    SCHEMA_SLOT_FIELDS,
    SCHEMA_SLOT_REPLAY,
    SCHEMA_SLOT_COMMANDS,
    SCHEMA_SLOT_EVENTS,
    SCHEMA_SLOT_GRANTS,
};

struct schema_slot {
    struct slice name;
    enum schema_slot_type type;
    bool required;
    void *target;
};

// What a declaration's modules share while they are read.
struct schema_cx {
    struct slice package;
    const struct json *json;
    struct slice digest;
    struct syntax_span span;
    bool local;
    struct json shapes;
    struct ast_file *file;
};

static bool schema_convert(const struct json *value, enum schema_slot_type type, void *target,
                           struct slice *error);
static bool schema_replay(const struct json *value, enum view_replay_policy *out, struct slice *error);
static bool schema_type_ref(const struct json *value, struct type_ref *out, struct slice *error);
static bool schema_field_decl(const struct json *value, struct field_decl *out, struct slice *error);
static bool schema_fields(const struct json *value, struct field_decl_list *out, struct slice *error);
static bool schema_view_command(const struct json *value, struct view_command_decl *out, struct slice *error);
static bool schema_view_event(const struct json *value, struct view_event_decl *out, struct slice *error);
static bool schema_grant(const struct json *value, struct grant_spec *out, struct slice *error);
static bool schema_object(const struct json *value, struct slice expected, const struct schema_slot *slots,
                          uint32_t count, struct slice *error);
static bool schema_add(const struct schema_cx *cx, const struct json *entry, struct slice slice,
                       struct slice *error);

// The name of a JSON value in serde's `invalid type` errors.
static struct slice schema_unexpected(const struct json *value) {
    switch (value->kind) {
    case JSON_NULL:
        return TEXT("unit value");
    case JSON_BOOL:
        return format("boolean `{}`", value->boolean);
    case JSON_UNSIGNED:
        return format("integer `{}`", value->whole);
    case JSON_SIGNED:
        return format("integer `{}`", value->negative);
    case JSON_DOUBLE:
        return format("floating point `{}`", value->number);
    case JSON_STRING:
        return format("string {}", json_string(value->string));
    case JSON_ARRAY:
        return TEXT("sequence");
    case JSON_OBJECT:
        return TEXT("map");
    }
    UNREACHABLE("unknown JSON kind");
}

static bool schema_invalid(const struct json *value, struct slice expected, struct slice *error) {
    *error = format("invalid type: {}, expected {}", schema_unexpected(value), expected);
    return false;
}

static bool schema_text(const struct json *value, struct slice *out, struct slice *error) {
    if (json_is_text(value, out))
        return true;
    return schema_invalid(value, TEXT("a string"), error);
}

static bool schema_bool(const struct json *value, bool *out, struct slice *error) {
    if (json_is_bool(value, out))
        return true;
    return schema_invalid(value, TEXT("a boolean"), error);
}

static bool schema_i64(const struct json *value, int64_t *out, struct slice *error) {
    switch (value->kind) {
    case JSON_SIGNED:
        *out = value->negative;
        return true;
    case JSON_UNSIGNED:
        if (value->whole <= INT64_MAX) {
            *out = (int64_t)value->whole;
            return true;
        }
        *error = format("invalid value: {}, expected i64", schema_unexpected(value));
        return false;
    default:
        return schema_invalid(value, TEXT("i64"), error);
    }
}

static bool schema_u32(const struct json *value, uint32_t *out, struct slice *error) {
    if (value->kind == JSON_UNSIGNED && value->whole <= UINT32_MAX) {
        *out = (uint32_t)value->whole;
        return true;
    }
    if (value->kind == JSON_UNSIGNED || value->kind == JSON_SIGNED) {
        *error = format("invalid value: {}, expected u32", schema_unexpected(value));
        return false;
    }
    return schema_invalid(value, TEXT("u32"), error);
}

static bool schema_f64(const struct json *value, double *out, struct slice *error) {
    switch (value->kind) {
    case JSON_DOUBLE:
        *out = value->number;
        return true;
    case JSON_UNSIGNED:
        *out = (double)value->whole;
        return true;
    case JSON_SIGNED:
        *out = (double)value->negative;
        return true;
    default:
        return schema_invalid(value, TEXT("f64"), error);
    }
}

// An `Option<T>` with a default: null is `None`.
static bool schema_optional_i64(const struct json *value, struct i64_option *out, struct slice *error) {
    *out = (struct i64_option){};
    if (value->kind == JSON_NULL)
        return true;
    int64_t number = 0;
    if (!schema_i64(value, &number, error))
        return false;
    *out = (struct i64_option){true, number};
    return true;
}

static bool schema_optional_f64(const struct json *value, struct f64_option *out, struct slice *error) {
    *out = (struct f64_option){};
    if (value->kind == JSON_NULL)
        return true;
    double number = 0;
    if (!schema_f64(value, &number, error))
        return false;
    *out = (struct f64_option){true, number};
    return true;
}

static bool schema_optional_u32(const struct json *value, struct u32_option *out, struct slice *error) {
    *out = (struct u32_option){};
    if (value->kind == JSON_NULL)
        return true;
    uint32_t number = 0;
    if (!schema_u32(value, &number, error))
        return false;
    *out = (struct u32_option){true, number};
    return true;
}

// The elements of a JSON array, or none when the value is of another kind.
static struct json_list schema_items(const struct json *value) {
    struct json_list *items = json_is_array(value);
    return items ? *items : (struct json_list){};
}

// A `Vec<String>`.
static bool schema_text_list(const struct json *value, struct slice_list *out, struct slice *error) {
    struct json_list *items = json_is_array(value);
    if (!items)
        return schema_invalid(value, TEXT("a sequence"), error);
    EACH (item, *items) {
        struct slice text = {};
        TRY(schema_text(item, &text, error));
        PUSH(out, text);
    }
    return true;
}

bool schema_view_enums(const struct json *value, struct slice_slice_list_map *out, struct slice *error) {
    *out = (struct slice_slice_list_map){};
    if (value->kind == JSON_NULL)
        return true;
    if (value->kind != JSON_OBJECT)
        return schema_invalid(value, TEXT("a map"), error);
    EACH (entry, value->object) {
        struct slice_list members = {};
        TRY(schema_text_list(&entry->value, &members, error));
        slice_slice_list_map_put(out, entry->key, members);
    }
    return true;
}

// A `Vec<FieldDecl>`.
static bool schema_fields(const struct json *value, struct field_decl_list *out, struct slice *error) {
    struct json_list *items = json_is_array(value);
    if (!items)
        return schema_invalid(value, TEXT("a sequence"), error);
    EACH (item, *items) {
        struct field_decl field = {};
        TRY(schema_field_decl(item, &field, error));
        PUSH(out, field);
    }
    return true;
}

static bool schema_convert(const struct json *value, enum schema_slot_type type, void *target,
                           struct slice *error) {
    switch (type) {
    case SCHEMA_SLOT_TEXT:
        return schema_text(value, target, error);
    case SCHEMA_SLOT_BOOL:
        return schema_bool(value, target, error);
    case SCHEMA_SLOT_I64:
        return schema_optional_i64(value, target, error);
    case SCHEMA_SLOT_F64:
        return schema_optional_f64(value, target, error);
    case SCHEMA_SLOT_U32:
        return schema_optional_u32(value, target, error);
    case SCHEMA_SLOT_TYPE:
        return schema_type_ref(value, target, error);
    case SCHEMA_SLOT_BOX_TYPE: {
        struct type_ref **inner = target;
        *inner = NEW(struct type_ref);
        return schema_type_ref(value, *inner, error);
    }
    case SCHEMA_SLOT_FIELDS:
        return schema_fields(value, target, error);
    case SCHEMA_SLOT_REPLAY:
        return schema_replay(value, target, error);
    case SCHEMA_SLOT_COMMANDS:
    case SCHEMA_SLOT_EVENTS:
    case SCHEMA_SLOT_GRANTS:
        if (value->kind != JSON_ARRAY)
            return schema_invalid(value, TEXT("a sequence"), error);
        EACH (item, value->array) {
            if (type == SCHEMA_SLOT_COMMANDS) {
                struct view_command_decl command = {};
                TRY(schema_view_command(item, &command, error));
                PUSH((struct view_command_decl_list *)target, command);
            } else if (type == SCHEMA_SLOT_EVENTS) {
                struct view_event_decl event = {};
                TRY(schema_view_event(item, &event, error));
                PUSH((struct view_event_decl_list *)target, event);
            } else {
                struct grant_spec grant = {};
                TRY(schema_grant(item, &grant, error));
                PUSH((struct grant_spec_list *)target, grant);
            }
        }
        return true;
    }
    UNREACHABLE("unknown schema slot type");
}

static bool schema_object(const struct json *value, struct slice expected, const struct schema_slot *slots,
                          uint32_t count, struct slice *error) {
    if (value->kind != JSON_OBJECT)
        return schema_invalid(value, expected, error);
    bool seen[8] = {};
    EACH (member, value->object) {
        for (uint32_t i = 0; i < count; i++)
            if (slice_equal(member->key, slots[i].name)) {
                if (seen[i]) {
                    *error = format("duplicate field `{}`", slots[i].name);
                    return false;
                }
                TRY(schema_convert(&member->value, slots[i].type, slots[i].target, error));
                seen[i] = true;
            }
    }
    for (uint32_t i = 0; i < count; i++)
        if (slots[i].required && !seen[i]) {
            *error = format("missing field `{}`", slots[i].name);
            return false;
        }
    return true;
}

// A `FieldDecl`: its `type` is a `TypeRef`.
static bool schema_field_decl(const struct json *value, struct field_decl *out, struct slice *error) {
    *out = (struct field_decl){};
    struct schema_slot slots[] = {
        {TEXT("name"), SCHEMA_SLOT_TEXT, true, &out->name},
        {TEXT("type"), SCHEMA_SLOT_TYPE, true, &out->ty},
        {TEXT("optional"), SCHEMA_SLOT_BOOL, false, &out->optional},
        {TEXT("doc"), SCHEMA_SLOT_TEXT, false, &out->doc},
    };
    return schema_object(value, TEXT("struct FieldDecl"), slots, 4, error);
}

// A `ViewCommandDecl`: the result is `unit` unless the command says otherwise.
static bool schema_view_command(const struct json *value, struct view_command_decl *out,
                                struct slice *error) {
    *out = (struct view_command_decl){.result = modules_unit()};
    struct schema_slot slots[] = {
        {TEXT("name"), SCHEMA_SLOT_TEXT, true, &out->name},
        {TEXT("args"), SCHEMA_SLOT_FIELDS, false, &out->args},
        {TEXT("result"), SCHEMA_SLOT_TYPE, false, &out->result},
        {TEXT("replay"), SCHEMA_SLOT_REPLAY, true, &out->replay},
        {TEXT("doc"), SCHEMA_SLOT_TEXT, false, &out->doc},
    };
    return schema_object(value, TEXT("struct ViewCommandDecl"), slots, 5, error);
}

static bool schema_view_event(const struct json *value, struct view_event_decl *out, struct slice *error) {
    struct schema_slot slots[] = {
        {TEXT("name"), SCHEMA_SLOT_TEXT, true, &out->name},
        {TEXT("payload"), SCHEMA_SLOT_TYPE, true, &out->payload},
        {TEXT("doc"), SCHEMA_SLOT_TEXT, false, &out->doc},
    };
    return schema_object(value, TEXT("struct ViewEventDecl"), slots, 3, error);
}

static bool schema_tag(const struct json *value, struct slice expected, struct slice *kind,
                       struct slice *error) {
    if (value->kind != JSON_OBJECT)
        return schema_invalid(value, expected, error);
    const struct json *tag = json_get(value, TEXT("kind"));
    if (!tag) {
        *error = TEXT("missing field `kind`");
        return false;
    }
    if (!json_is_text(tag, kind))
        return schema_invalid(tag, TEXT("variant identifier"), error);
    return true;
}

static bool schema_grant(const struct json *value, struct grant_spec *out, struct slice *error) {
    struct slice expected = TEXT("internally tagged enum GrantSpec"), kind;
    TRY(schema_tag(value, expected, &kind, error));
    if (slice_is(kind, "capability")) {
        out->kind = GRANT_SPEC_CAPABILITY;
        struct schema_slot name = {TEXT("name"), SCHEMA_SLOT_TEXT, true, &out->capability.name};
        return schema_object(value, expected, &name, 1, error);
    }
    if (!slice_in(kind, "path-prefix", "url-origin")) {
        *error =
            format("unknown variant `{}`, expected one of `capability`, `path-prefix`, `url-origin`", kind);
        return false;
    }
    bool path = slice_is(kind, "path-prefix");
    out->kind = path ? GRANT_SPEC_PATH_PREFIX : GRANT_SPEC_URL_ORIGIN;
    struct schema_slot slots[] = {
        {TEXT("capability"), SCHEMA_SLOT_TEXT, true,
         path ? &out->path_prefix.capability : &out->url_origin.capability},
        {TEXT("arg"), SCHEMA_SLOT_TEXT, true, path ? &out->path_prefix.arg : &out->url_origin.arg},
    };
    return schema_object(value, expected, slots, 2, error);
}

bool schema_view_decl(const struct json *value, struct view_decl *out, struct slice *error) {
    *out = (struct view_decl){};
    struct schema_slot slots[] = {
        {TEXT("name"), SCHEMA_SLOT_TEXT, true, &out->name},
        {TEXT("slice"), SCHEMA_SLOT_TEXT, true, &out->slice},
        {TEXT("props"), SCHEMA_SLOT_FIELDS, false, &out->props},
        {TEXT("commands"), SCHEMA_SLOT_COMMANDS, false, &out->commands},
        {TEXT("events"), SCHEMA_SLOT_EVENTS, false, &out->events},
        {TEXT("grants"), SCHEMA_SLOT_GRANTS, false, &out->grants},
        {TEXT("doc"), SCHEMA_SLOT_TEXT, false, &out->doc},
    };
    return schema_object(value, TEXT("struct ViewDecl"), slots, 7, error);
}

// A `ViewReplayPolicy`: a unit enum named in kebab case.
static bool schema_replay(const struct json *value, enum view_replay_policy *out, struct slice *error) {
    struct slice text = {};
    if (!json_is_text(value, &text))
        return schema_invalid(value, TEXT("string or map"), error);
    if (slice_is(text, "once"))
        *out = VIEW_REPLAY_POLICY_ONCE;
    else if (slice_is(text, "replay-safe"))
        *out = VIEW_REPLAY_POLICY_REPLAY_SAFE;
    else if (slice_is(text, "coalesce-latest"))
        *out = VIEW_REPLAY_POLICY_COALESCE_LATEST;
    else {
        *error =
            format("unknown variant `{}`, expected one of `once`, `replay-safe`, `coalesce-latest`", text);
        return false;
    }
    return true;
}

static struct slice schema_replay_name(enum view_replay_policy policy) {
    switch (policy) {
    case VIEW_REPLAY_POLICY_ONCE:
        return TEXT("once");
    case VIEW_REPLAY_POLICY_REPLAY_SAFE:
        return TEXT("replay-safe");
    case VIEW_REPLAY_POLICY_COALESCE_LATEST:
        return TEXT("coalesce-latest");
    }
    UNREACHABLE("unknown replay policy");
}

// A `TypeRef`, an internally tagged enum: `kind` names the variant, and the other members are its fields.
static bool schema_variant(const struct json *value, struct type_ref *out, enum type_ref_kind kind,
                           const struct schema_slot *slots, uint32_t count, struct slice *error) {
    out->kind = kind;
    return schema_object(value, TEXT("internally tagged enum TypeRef"), slots, count, error);
}

static bool schema_type_ref(const struct json *value, struct type_ref *out, struct slice *error) {
    struct slice kind;
    TRY(schema_tag(value, TEXT("internally tagged enum TypeRef"), &kind, error));
    *out = (struct type_ref){};
    if (slice_is(kind, "id")) {
        struct schema_slot slots[] = {{TEXT("entity"), SCHEMA_SLOT_TEXT, true, &out->id.entity}};
        return schema_variant(value, out, TYPE_REF_ID, slots, 1, error);
    }
    if (slice_is(kind, "unit"))
        return schema_variant(value, out, TYPE_REF_UNIT, nullptr, 0, error);
    if (slice_is(kind, "bool"))
        return schema_variant(value, out, TYPE_REF_BOOL, nullptr, 0, error);
    if (slice_is(kind, "int")) {
        struct schema_slot slots[] = {
            {TEXT("min"), SCHEMA_SLOT_I64, false, &out->int_.min},
            {TEXT("max"), SCHEMA_SLOT_I64, false, &out->int_.max},
        };
        return schema_variant(value, out, TYPE_REF_INT, slots, 2, error);
    }
    if (slice_is(kind, "float")) {
        struct schema_slot slots[] = {
            {TEXT("min"), SCHEMA_SLOT_F64, false, &out->float_.min},
            {TEXT("max"), SCHEMA_SLOT_F64, false, &out->float_.max},
        };
        return schema_variant(value, out, TYPE_REF_FLOAT, slots, 2, error);
    }
    if (slice_is(kind, "string")) {
        struct schema_slot slots[] = {{TEXT("max_bytes"), SCHEMA_SLOT_U32, false, &out->string.max_bytes}};
        return schema_variant(value, out, TYPE_REF_STRING, slots, 1, error);
    }
    if (slice_is(kind, "bytes")) {
        struct schema_slot slots[] = {{TEXT("max_bytes"), SCHEMA_SLOT_U32, false, &out->bytes.max_bytes}};
        return schema_variant(value, out, TYPE_REF_BYTES, slots, 1, error);
    }
    if (slice_is(kind, "option")) {
        struct schema_slot slots[] = {{TEXT("inner"), SCHEMA_SLOT_BOX_TYPE, true, &out->option.inner}};
        return schema_variant(value, out, TYPE_REF_OPTION, slots, 1, error);
    }
    if (slice_is(kind, "list")) {
        struct schema_slot slots[] = {
            {TEXT("item"), SCHEMA_SLOT_BOX_TYPE, true, &out->list.item},
            {TEXT("max_len"), SCHEMA_SLOT_U32, false, &out->list.max_len},
        };
        return schema_variant(value, out, TYPE_REF_LIST, slots, 2, error);
    }
    if (slice_is(kind, "handle")) {
        struct schema_slot slots[] = {
            {TEXT("handle_kind"), SCHEMA_SLOT_TEXT, true, &out->handle.handle_kind},
            {TEXT("borrowed"), SCHEMA_SLOT_BOOL, false, &out->handle.borrowed},
        };
        return schema_variant(value, out, TYPE_REF_HANDLE, slots, 2, error);
    }
    if (slice_is(kind, "named")) {
        struct schema_slot slots[] = {{TEXT("name"), SCHEMA_SLOT_TEXT, true, &out->named.name}};
        return schema_variant(value, out, TYPE_REF_NAMED, slots, 1, error);
    }
    *error = format("unknown variant `{}`, expected one of `id`, `unit`, `bool`, `int`, `float`, `string`, "
                    "`bytes`, `option`, `list`, `handle`, `named`",
                    kind);
    return false;
}

static struct json schema_optional_json_i64(struct i64_option value) {
    return value.some ? json_i64(value.value) : json_null();
}

static struct json schema_optional_json_f64(struct f64_option value) {
    return value.some ? json_f64(value.value) : json_null();
}

static struct json schema_optional_json_u32(struct u32_option value) {
    return value.some ? json_u64(value.value) : json_null();
}

// A `TypeRef` as serde writes it: the `kind` member, then the fields of its variant.
static struct json schema_type_json(const struct type_ref *ty) {
    switch (ty->kind) {
    case TYPE_REF_ID:
        return OBJECT({TEXT("kind"), json_text(TEXT("id"))}, {TEXT("entity"), json_text(ty->id.entity)});
    case TYPE_REF_UNIT:
        return OBJECT({TEXT("kind"), json_text(TEXT("unit"))});
    case TYPE_REF_BOOL:
        return OBJECT({TEXT("kind"), json_text(TEXT("bool"))});
    case TYPE_REF_INT:
        return OBJECT({TEXT("kind"), json_text(TEXT("int"))},
                      {TEXT("min"), schema_optional_json_i64(ty->int_.min)},
                      {TEXT("max"), schema_optional_json_i64(ty->int_.max)});
    case TYPE_REF_FLOAT:
        return OBJECT({TEXT("kind"), json_text(TEXT("float"))},
                      {TEXT("min"), schema_optional_json_f64(ty->float_.min)},
                      {TEXT("max"), schema_optional_json_f64(ty->float_.max)});
    case TYPE_REF_STRING:
        return OBJECT({TEXT("kind"), json_text(TEXT("string"))},
                      {TEXT("max_bytes"), schema_optional_json_u32(ty->string.max_bytes)});
    case TYPE_REF_BYTES:
        return OBJECT({TEXT("kind"), json_text(TEXT("bytes"))},
                      {TEXT("max_bytes"), schema_optional_json_u32(ty->bytes.max_bytes)});
    case TYPE_REF_OPTION:
        return OBJECT({TEXT("kind"), json_text(TEXT("option"))},
                      {TEXT("inner"), schema_type_json(ty->option.inner)});
    case TYPE_REF_LIST:
        return OBJECT({TEXT("kind"), json_text(TEXT("list"))},
                      {TEXT("item"), schema_type_json(ty->list.item)},
                      {TEXT("max_len"), schema_optional_json_u32(ty->list.max_len)});
    case TYPE_REF_HANDLE:
        return OBJECT({TEXT("kind"), json_text(TEXT("handle"))},
                      {TEXT("handle_kind"), json_text(ty->handle.handle_kind)},
                      {TEXT("borrowed"), json_bool(ty->handle.borrowed)});
    case TYPE_REF_NAMED:
        return OBJECT({TEXT("kind"), json_text(TEXT("named"))}, {TEXT("name"), json_text(ty->named.name)});
    }
    UNREACHABLE("unknown type reference");
}

// Reads the module of `entry` and appends it to the file, with its request and its view.
static bool schema_add(const struct schema_cx *cx, const struct json *entry, struct slice slice,
                       struct slice *error) {
    struct module_decl module = {};
    TRY(declaration_module(entry, cx->package, cx->json, cx->span, &module, error));
    if (cx->local)
        module.extension = cx->package;
    module.request = format("schema:{}:{}", slice, cx->digest);
    struct json substitute = json_member(entry, TEXT("substitute"));
    struct json command = json_member(&substitute, TEXT("viewCommand"));
    struct json tag = json_member(&command, TEXT("tag"));
    struct slice tag_text = {};
    module.command_view =
        json_is_text(&tag, &tag_text) ? (struct slice_option){true, tag_text} : (struct slice_option){};
    if (slice_equal(cx->package, WEBVIEW_PACKAGE_ID) && slice_equal(slice, BROWSER))
        module.extension = module.request;
    PUSH(&cx->file->modules, module);
    return true;
}

// One command of a view: its arguments are options, its answer is its result, and it is a view command.
static bool schema_command(const struct schema_cx *cx, struct slice view, struct slice slice,
                           struct slice tag, const struct json *command_value, struct slice *error) {
    struct view_command_decl cmd = {};
    TRY(schema_view_command(command_value, &cmd, error));
    struct json options =
        OBJECT({TEXT("target"), OBJECT({TEXT("type"), json_text(TEXT("string"))},
                                       {TEXT("wire"), OBJECT({TEXT("kind"), json_text(TEXT("string"))})},
                                       {TEXT("optional"), json_bool(false)})});
    EACH (field, cmd.args) {
        if (slice_is(field->name, "target")) {
            *error = format("`{}.{}` reserves `target` for the view id", view, cmd.name);
            return false;
        }
        struct slice ty = {};
        TRY(export_type_string(&field->ty, (struct slice_slice_list_map){}, &ty, error));
        json_set(&options, field->name,
                 OBJECT({TEXT("type"), json_text(ty)}, {TEXT("wire"), schema_type_json(&field->ty)},
                        {TEXT("optional"), json_bool(field->optional)}));
    }
    struct json answers = json_null();
    if (view_command_decl_answers(&cmd)) {
        struct slice result = {};
        TRY(export_type_string(&cmd.result, (struct slice_slice_list_map){}, &result, error));
        answers = json_text(result);
    }
    struct json entry =
        OBJECT({TEXT("send"), json_text(format("{}.{}", view, cmd.name))}, {TEXT("options"), options},
               {TEXT("answers"), answers},
               {TEXT("substitute"),
                OBJECT({TEXT("schemaWire"), options}, {TEXT("schemaShapes"), cx->shapes},
                       {TEXT("viewCommand"),
                        OBJECT({TEXT("tag"), json_text(tag)}, {TEXT("command"), json_text(cmd.name)},
                               {TEXT("replay"), json_text(schema_replay_name(cmd.replay))})})});
    return schema_add(cx, &entry, slice, error);
}

// The `streams` or the `publishedValues` of the declaration: each one is a source of its module.
static bool schema_exports(const struct schema_cx *cx, struct slice group, struct slice field,
                           struct slice *error) {
    struct json exports = json_member(cx->json, group);
    EACH (item, declaration_object(&exports)->object) {
        if (!preflight_admits_source(cx->package, group, item->key))
            continue;
        struct json wire_value = json_member(&item->value, field);
        struct type_ref wire = {};
        TRY(schema_type_ref(&wire_value, &wire, error));
        struct slice ty = {};
        TRY(export_type_string(&wire, (struct slice_slice_list_map){}, &ty, error));
        struct json export_slice = json_member(&item->value, TEXT("slice"));
        struct slice slice = {};
        if (!json_is_text(&export_slice, &slice)) {
            *error = TEXT("source missing `slice`");
            return false;
        }
        struct json *given = json_get(&item->value, TEXT("options"));
        struct json options = given ? *given : json_object();
        bool streams = slice_equal(group, TEXT("streams"));
        struct json descriptor = OBJECT({TEXT("schemaWire"), options}, {TEXT("schemaShapes"), cx->shapes});
        if (streams) {
            json_set(&descriptor, TEXT("stream"), json_member(&item->value, TEXT("contract")));
            if (!cx->local)
                json_set(&descriptor, TEXT("streamItem"), json_member(&item->value, field));
        } else {
            json_set(&descriptor, TEXT("publishedValue"), json_bool(true));
        }
        struct json entry = OBJECT({TEXT("source"), json_text(item->key)}, {TEXT("answers"), json_text(ty)},
                                   {TEXT("live"), json_bool(streams)}, {TEXT("options"), options},
                                   {TEXT("substitute"), descriptor});
        TRY(schema_add(cx, &entry, slice, error));
    }
    return true;
}

// schema.rs:8-145
bool schema_read(const struct json *json, struct slice digest, struct syntax_span span, struct ast_file *file,
                 struct slice *error) {
    struct json version = json_member(json, TEXT("schemaVersion"));
    if (!(version.kind == JSON_UNSIGNED && version.whole == 1)) {
        *error = TEXT("module-schema declaration must have `schemaVersion: 1`");
        return false;
    }
    struct json name = json_member(json, TEXT("name"));
    struct slice package = {};
    if (!json_is_text(&name, &package)) {
        *error = TEXT("declaration missing `name`");
        return false;
    }
    bool local = slice_starts(package, TEXT("local/"));
    struct json shapes = json_member(json, TEXT("shapes"));
    // A caller can leave an optional field of a record out.
    EACH (shape, declaration_object(&shapes)->object) {
        EACH (field, declaration_object(&shape->value)->object) {
            struct json optional = json_member(&field->value, TEXT("optional"));
            bool flag = false;
            if (!json_is_bool(&optional, &flag) || !flag)
                continue;
            struct field_default absent = {
                .literal = {.kind = FIELD_LITERAL_NONE}, .optional = true, .span = span};
            struct slice_slice_pair key = {shape->key, field->key};
            slice_slice_pair_field_default_map_put(&name_spans_vnext_mut(&file->names)->field_defaults, key,
                                                   absent);
        }
    }
    struct json enums = json_member(json, TEXT("enums"));
    EACH (item, declaration_object(&enums)->object) {
        struct slice_list values = {};
        TRY(schema_text_list(&item->value, &values, error));
        struct enum_vocab vocab = {.values = values, .span = span};
        slice_enum_vocab_map_put(&name_spans_vnext_mut(&file->names)->enum_vocabs, item->key, vocab);
    }
    struct schema_cx cx = {
        .package = package,
        .json = json,
        .digest = digest,
        .span = span,
        .local = local,
        .shapes = shapes,
        .file = file,
    };
    struct json operations = json_member(json, TEXT("operations"));
    EACH (op, schema_items(&operations)) {
        struct json op_name = json_member(op, TEXT("name"));
        struct slice name_text = {};
        if (!json_is_text(&op_name, &name_text)) {
            *error = TEXT("operation missing `name`");
            return false;
        }
        struct json op_slice = json_member(op, TEXT("slice"));
        struct slice slice = {};
        if (!json_is_text(&op_slice, &slice)) {
            *error = TEXT("operation missing `slice`");
            return false;
        }
        struct json options = json_member(op, TEXT("options"));
        struct json read_only = json_member(op, TEXT("readOnly"));
        bool flag = false;
        bool source = json_is_bool(&read_only, &flag) && flag;
        struct json entry = json_object();
        json_set(&entry, source ? TEXT("source") : TEXT("send"), json_text(name_text));
        json_set(&entry, TEXT("options"), options);
        json_set(&entry, TEXT("answers"), json_member(op, TEXT("answers")));
        json_set(&entry, TEXT("substitute"),
                 OBJECT({TEXT("schemaWire"), options}, {TEXT("schemaShapes"), shapes}));
        TRY(schema_add(&cx, &entry, slice, error));
    }
    if (slice_equal(package, SHADER_PACKAGE_ID)) {
        struct json views = json_member(json, TEXT("views"));
        struct json surface = json_member(&views, SURFACE);
        struct json surface_slice = json_member(&surface, TEXT("slice"));
        struct slice slice = {};
        if (!json_is_text(&surface_slice, &slice)) {
            *error = TEXT("view missing `slice`");
            return false;
        }
        struct json entry = OBJECT({TEXT("send"), json_text(SURFACE)}, {TEXT("options"), json_object()},
                                   {TEXT("answers"), json_null()});
        TRY(schema_add(&cx, &entry, slice, error));
        LAST(file->modules)->kind = MODULE_DECL_MODULE_KIND_SURFACE;
        return true;
    }
    bool browser = slice_equal(package, WEBVIEW_PACKAGE_ID);
    if (local || browser) {
        struct json views = json_member(json, TEXT("views"));
        EACH (view, declaration_object(&views)->object) {
            struct json view_slice = json_member(&view->value, TEXT("slice"));
            struct slice slice = {};
            if (!json_is_text(&view_slice, &slice)) {
                *error = TEXT("view missing `slice`");
                return false;
            }
            if (!preflight_admits_source(package, TEXT("views"), view->key))
                continue;
            struct slice provider = browser ? BROWSER_PROVIDER : package;
            struct slice tag = local_view_tag(provider, view->key);
            struct json commands = json_member(&view->value, TEXT("commands"));
            EACH (command, schema_items(&commands)) {
                TRY(schema_command(&cx, view->key, slice, tag, command, error));
            }
        }
    }
    TRY(schema_exports(&cx, TEXT("streams"), TEXT("item"), error));
    TRY(schema_exports(&cx, TEXT("publishedValues"), TEXT("type"), error));
    return true;
}
