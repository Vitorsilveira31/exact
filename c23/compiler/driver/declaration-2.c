// contract/cli/src/declaration.rs
#include "driver.h"

static const struct slice HOST_SCHEMES_1[] = {
    TEXT("app"),   TEXT("doc"),  TEXT("symbol"), TEXT("data"),  TEXT("http"),
    TEXT("https"), TEXT("blob"), TEXT("file"),   TEXT("asset"),
};
static const struct slice_list HOST_SCHEMES = {(void *)HOST_SCHEMES_1, 9, 0};

static const struct json DECLARATION_EMPTY_OBJECT = {.kind = JSON_OBJECT};

// The part of a package name after its last `/`, as `rsplit('/').next()` gives it.
static struct slice declaration_last_segment(struct slice name) {
    struct slice last = name;
    slice_rsplit_once(name, TEXT("/"), nullptr, &last);
    return last;
}

// Whether a pinned version is empty or a range rather than one exact version.
static bool declaration_is_range(struct slice version) {
    if (!version.length)
        return true;
    uint32_t first = slice_first(version);
    return first == '^' || first == '~' || first == '>' || first == '<' || first == '*';
}

// The shape that `spec[key]` names, which the interface must declare.
static bool declaration_member_shape(struct slice member, const struct json *spec,
                                     const struct json *interface, struct slice key, struct slice *out,
                                     struct slice *error) {
    struct json name = json_member(spec, key);
    struct slice shape = {};
    json_is_text(&name, &shape);
    struct json shapes = json_member(interface, TEXT("shapes"));
    struct json value = json_member(&shapes, shape);
    if (!json_is_object(&value)) {
        *error =
            format("member `{}`'s `{}` names one of the interface's shapes, not `{}`", member, key, shape);
        return false;
    }
    *out = shape;
    return true;
}

static bool declaration_all_text(struct json_list list) {
    struct slice text = {};
    EACH (item, list)
        if (!json_is_text(item, &text))
            return false;
    return true;
}

static bool declaration_all_text_values(struct slice_json_map map) {
    struct slice text = {};
    EACH (entry, map)
        if (!json_is_text(&entry->value, &text))
            return false;
    return true;
}

// Whether `text` is an identifier that starts with an uppercase ASCII letter.
static bool declaration_is_shape_name(struct slice text) {
    if (!text.length || !is_ascii_upper(text.at[0]))
        return false;
    for (uint32_t i = 0; i < text.length; i++)
        if (!is_ascii_alphanumeric(text.at[i]) && text.at[i] != '_')
            return false;
    return true;
}

// declaration.rs:467-556
bool declaration_member_decl(struct slice owner, struct slice member, const struct json *spec,
                             struct slice package, const struct json *interface, struct syntax_span span,
                             struct module_decl *out, struct slice *error) {
    struct slice owner_package = {}, owner_name = {};
    if (!slice_split_once(owner, TEXT("#"), &owner_package, &owner_name)) {
        *error = format("a member's owner is `<package>#<name>` (`@exact/passkeys#get`), not `{}`", owner);
        return false;
    }
    if (slice_equal(owner_package, package)) {
        *error = format("`{}` is a member of the interface's own `{}`: declare it among its options", member,
                        owner_name);
        return false;
    }
    struct json uses_member = json_member(interface, TEXT("uses"));
    struct slice uses = {};
    json_is_text(&uses_member, &uses);
    struct slice rest = {}, version = {};
    bool pinned =
        slice_strip_prefix(uses, owner_package, &rest) && slice_strip_prefix(rest, TEXT("@"), &version);
    if (!pinned || declaration_is_range(version)) {
        *error = format("a member of `{}` needs `\"uses\": \"{}@<version>\"`, pinned exactly", owner,
                        owner_package);
        return false;
    }
    struct slice options_shape = {}, answers_shape = {};
    if (!declaration_member_shape(member, spec, interface, TEXT("type"), &options_shape, error))
        return false;
    if (!declaration_member_shape(member, spec, interface, TEXT("answers"), &answers_shape, error))
        return false;
    struct json substitute = json_member(spec, TEXT("substitute"));
    if (substitute.kind != JSON_NULL && !json_is_object(&substitute)) {
        *error = format("member `{}`'s `substitute` is an object, not `{}`", member, json_print(substitute));
        return false;
    }
    struct json sub = substitute.kind == JSON_NULL ? json_object() : json_clone(substitute);
    json_set(&sub, TEXT("memberOf"),
             json_text(format("{}.{}", declaration_last_segment(owner_package), owner_name)));
    json_set(&sub, TEXT("member"), json_text(member));
    struct slice fields[] = {TEXT("origin"), TEXT("foreground"), TEXT("handles"), TEXT("grants")};
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; i++) {
        struct json field = json_member(spec, fields[i]);
        if (field.kind != JSON_NULL)
            json_set(&sub, fields[i], json_clone(field));
    }
    struct json interface_grants = json_member(interface, TEXT("grants"));
    if (interface_grants.kind != JSON_NULL && !json_get(&sub, TEXT("grants")))
        json_set(&sub, TEXT("grants"), json_clone(interface_grants));
    struct type_expr options_type, answers_type;
    if (!declaration_type_expr(options_shape, span, &options_type, error))
        return false;
    if (!declaration_type_expr(answers_shape, span, &answers_type, error))
        return false;
    struct ast_field_list option_fields = {};
    PUSH(&option_fields, {member, options_type, span});
    *out = (struct module_decl){
        .name = member,
        .declared = member,
        .package = package,
        .extension = declaration_last_segment(package),
        .kind = MODULE_DECL_MODULE_KIND_SEND,
        .options = option_fields,
        .answers = {true, answers_type},
        .request = TEXT("always"),
        .data_only = true,
        .substitute = json_print(sub),
        .span = span,
    };
    return true;
}

// An interface's `images`: `{"scheme", "grants", "permission"?, "owned"?}`, its scheme a lowercase
// word no host owns.
// declaration.rs:566-598
bool declaration_images_checked(const struct json *images, struct slice *error) {
    struct slice text = {};
    struct json *scheme_value = json_get(images, TEXT("scheme"));
    struct slice scheme = {};
    if (scheme_value)
        json_is_text(scheme_value, &scheme);
    bool word = scheme.length && is_ascii_lower(scheme.at[0]);
    for (uint32_t i = 1; word && i < scheme.length; i++)
        word = is_ascii_lower(scheme.at[i]) || is_ascii_digit(scheme.at[i]) || scheme.at[i] == '-';
    if (!word) {
        *error = format("`images.scheme` `{}` is a lowercase word", scheme);
        return false;
    }
    if (slice_list_has(HOST_SCHEMES, scheme)) {
        *error = format("`images.scheme` `{}` is a host's own", scheme);
        return false;
    }
    struct json *grants = json_get(images, TEXT("grants"));
    struct json_list *grant_lines = grants ? json_is_array(grants) : nullptr;
    if (!grant_lines || !grant_lines->count || !declaration_all_text(*grant_lines)) {
        *error = TEXT("`images.grants` lists the grant lines a picture is drawn under");
        return false;
    }
    struct json *permission = json_get(images, TEXT("permission"));
    if (permission && !json_is_text(permission, &text)) {
        *error = TEXT("`images.permission` names the permission a picture is drawn under");
        return false;
    }
    struct json *owned = json_get(images, TEXT("owned"));
    if (owned) {
        struct slice_json_map *targets = json_is_object(owned);
        if (!targets || !declaration_all_text_values(*targets)) {
            *error = TEXT("`images.owned` names a grant line for each target");
            return false;
        }
    }
    return true;
}

// Module names and package views share the interface's agent type grammar.
// declaration.rs:601-615
bool declaration_agent_words(const struct json *words, struct slice *out, struct slice *error) {
    struct slice_json_map *members = json_is_object(words);
    if (members) {
        EACH (member, *members) {
            struct slice text = {}, unused = {};
            struct type_expr ty;
            if (!json_is_text(&member->value, &text)
                || !declaration_type_expr(text, (struct syntax_span){}, &ty, &unused)) {
                *error = TEXT("an interface's `agent` names each word's type");
                return false;
            }
        }
    }
    *out = words->kind == JSON_NULL ? TEXT("{}") : json_print(*words);
    return true;
}

// A declaration's type (LLP 1133.002 D13): `number`, `string`, `bool`, `option<T>`, `T[]`, `Id<T>`,
// `enum<a|b>`, a shape's name, and the string-carried kinds, each a string here.
// declaration.rs:625-687
bool declaration_type_expr(struct slice ty, struct syntax_span span, struct type_expr *out,
                           struct slice *error) {
    ty = slice_trim(ty);
    struct slice body = {}, inner = {};
    if (slice_strip_suffix(ty, TEXT("[]"), &body)) {
        struct type_expr item;
        if (!declaration_type_expr(body, span, &item, error))
            return false;
        *out = (struct type_expr){TYPE_EXPR_LIST, .list = {BOX(item), span}};
        return true;
    }
    if (slice_strip_prefix(ty, TEXT("option<"), &body) && slice_strip_suffix(body, TEXT(">"), &inner)) {
        struct type_expr item;
        if (!declaration_type_expr(inner, span, &item, error))
            return false;
        *out = (struct type_expr){TYPE_EXPR_OPTION, .option = {BOX(item), span}};
        return true;
    }
    struct slice_option entity = native_view_id_entity(ty);
    if (entity.some) {
        if (!modules_is_ident(entity.value)) {
            *error = format("invalid Id entity `{}`", entity.value);
            return false;
        }
        *out = (struct type_expr){TYPE_EXPR_ID, .id = {entity.value, ID_CARRIER_STRING, span}};
        return true;
    }
    if (slice_strip_prefix(ty, TEXT("enum<"), &body) && slice_strip_suffix(body, TEXT(">"), &inner)) {
        struct slice_list members = {};
        EACH (part, slice_split(inner, TEXT("|")))
            PUSH(&members, slice_trim(*part));
        EACH (member, members)
            if (!member->length) {
                *error = format("`{}` has an empty member", ty);
                return false;
            }
        *out = (struct type_expr){TYPE_EXPR_ENUM, .enum_ = {members, span}};
        return true;
    }
    if (slice_strip_prefix(ty, TEXT("json<"), &body) && slice_strip_suffix(body, TEXT(">"), &inner)) {
        if (!json_holds(inner)) {
            *error = format("`{}` is not a JSON value's type: {}", ty, JSON_HOLDS);
            return false;
        }
        *out = (struct type_expr){TYPE_EXPR_NAMED, .named = {TEXT("string"), span}};
        return true;
    }
    // `handle<kind>`, `shape-name` and `handler` are all strings here.
    bool string_named = (slice_starts(ty, TEXT("handle<")) && slice_ends(ty, TEXT(">")))
                        || slice_is(ty, "shape-name") || slice_is(ty, "handler");
    struct slice named = {};
    if (string_named || slice_in(ty, "strings-key", "surface", "color", "bytes", "string|bytes"))
        named = TEXT("string");
    else if (slice_in(ty, "number", "string", "bool", "unit"))
        named = ty;
    else if (declaration_is_shape_name(ty))
        named = ty;
    else {
        *error = format("`{}` is not a declaration's type", ty);
        return false;
    }
    *out = (struct type_expr){TYPE_EXPR_NAMED, .named = {named, span}};
    return true;
}

// Whether a value of `ty` carries bytes in every form: `bytes` itself, or a record of the
// interface's shapes with such a field, at any depth.
// declaration.rs:691-707
bool declaration_carries_bytes(const struct json *ty, const struct json *interface, struct slice_list *seen) {
    struct slice text = {};
    if (!json_is_text(ty, &text)) {
        struct json type = json_member(ty, TEXT("type"));
        if (!json_is_text(&type, &text))
            return false;
    }
    struct slice named = declaration_bare(text).first;
    if (slice_is(named, "bytes"))
        return true;
    struct json shapes = json_member(interface, TEXT("shapes"));
    struct json shape = json_member(&shapes, named);
    struct slice_json_map *fields = json_is_object(&shape);
    if (!fields)
        return false;
    if (slice_list_has(*seen, named))
        return false;
    PUSH(seen, named);
    EACH (field, *fields)
        if (declaration_carries_bytes(&field->value, interface, seen))
            return true;
    return false;
}

// `ty` without `option<…>` and a list's `[]`, and whether a list was there.
// declaration.rs:710-723
struct slice_bool_pair declaration_bare(struct slice ty) {
    ty = slice_trim(ty);
    bool list = false;
    for (;;) {
        struct slice body = {}, inner = {};
        if (slice_strip_prefix(ty, TEXT("option<"), &body) && slice_strip_suffix(body, TEXT(">"), &inner)) {
            ty = slice_trim(inner);
        } else if (slice_strip_suffix(ty, TEXT("[]"), &inner)) {
            ty = slice_trim(inner);
            list = true;
        } else {
            return (struct slice_bool_pair){ty, list};
        }
    }
}

// The paths in a call of `entry` at which a shape's name is written: an option of type `shape-name`,
// or such a field of the interface's shape an option takes, `tools[].inputSchema`.
// declaration.rs:728-745
struct json_list declaration_shape_names(const struct json *entry, const struct json *interface) {
    struct json_list out = {};
    struct json options = json_member(entry, TEXT("options"));
    EACH (option, *json_is_object(declaration_object(&options))) {
        struct slice ty = {};
        if (!json_is_text(&option->value, &ty))
            continue;
        struct slice_bool_pair shape_type = declaration_bare(ty);
        if (slice_is(shape_type.first, "shape-name")) {
            PUSH(&out, json_text(option->key));
            continue;
        }
        struct json shapes = json_member(interface, TEXT("shapes"));
        struct json shape = json_member(&shapes, shape_type.first);
        EACH (field, *json_is_object(declaration_object(&shape))) {
            struct slice field_ty = {};
            if (json_is_text(&field->value, &field_ty)
                && slice_is(declaration_bare(field_ty).first, "shape-name")) {
                const char *at = shape_type.second ? "[]." : ".";
                PUSH(&out, json_text(format("{}{}{}", option->key, at, field->key)));
            }
        }
    }
    return out;
}

// Whether `option` is one of `entry`'s `shape-name` options.
// declaration.rs:748-750
bool declaration_names_option(const struct json *entry, struct slice option) {
    struct json options = json_member(entry, TEXT("options"));
    struct json *ty = json_get(declaration_object(&options), option);
    if (!ty)
        UNREACHABLE("no entry found for key");
    struct slice text = {};
    return json_is_text(ty, &text) && slice_is(declaration_bare(text).first, "shape-name");
}

// declaration.rs:752-757
const struct json *declaration_object(const struct json *value) {
    return json_is_object(value) ? value : &DECLARATION_EMPTY_OBJECT;
}
