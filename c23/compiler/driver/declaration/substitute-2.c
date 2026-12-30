// contract/cli/src/declaration/substitute.rs
#include "../driver.h"

// Whether `x` is text equal to `want`: `x == want` for a Value, false when `x` is absent.
static bool grant_text_is(const struct json *x, struct slice want) {
    struct slice text;
    return x && json_is_text(x, &text) && slice_equal(text, want);
}

// The grant lines a value names: one line, or the text elements of a list (`lines` in Rust).
static struct slice_list grant_lines(const struct json *value) {
    struct slice_list out = {};
    struct slice text;
    if (json_is_text(value, &text)) {
        PUSH(&out, text);
        return out;
    }
    struct json_list *items = json_is_array(value);
    if (items) {
        EACH (item, *items) {
            if (json_is_text(item, &text))
                PUSH(&out, text);
        }
    }
    return out;
}

// The first declared permission whose grant lines include one of `wanted` (`covering` in Rust).
static bool grant_covering(struct json_list permissions, struct slice_list wanted, struct slice name,
                           struct json *out, struct slice *error) {
    EACH (permission, permissions) {
        struct json grants = json_member(permission, TEXT("grants"));
        struct slice_list lines = grant_lines(&grants);
        EACH (line, lines) {
            if (slice_list_has(wanted, *line)) {
                *out = json_clone(*permission);
                return true;
            }
        }
    }
    *error = format("`{}`'s grant {} is covered by no declared `permission`", name,
                    slice_join(wanted, TEXT(" or ")));
    return false;
}

// substitute.rs:555-574
bool substitute_argument_grant(const struct json *spec) {
    if (spec->kind == JSON_STRING)
        return true;
    struct json_list *lines = json_is_array(spec);
    if (lines) {
        EACH (line, *lines) {
            if (line->kind != JSON_STRING)
                return false;
        }
        return true;
    }
    struct slice_json_map *members = json_is_object(spec);
    if (!members)
        return false;
    const struct json *line = json_get(spec, TEXT("line"));
    const struct json *matches = json_get(spec, TEXT("matches"));
    const struct json *refuse = json_get(spec, TEXT("refuse"));
    const struct json *omitted = json_get(spec, TEXT("omitted"));
    const struct json *when = json_get(spec, TEXT("when"));
    if (!line || line->kind != JSON_STRING)
        return false;
    if (matches && !grant_text_is(matches, TEXT("target")))
        return false;
    if (refuse && refuse->kind != JSON_STRING)
        return false;
    if (omitted && !grant_text_is(omitted, TEXT("page")))
        return false;
    if (when && !json_is_object(when))
        return false;
    EACH (member, *members) {
        if (!slice_in(member->key, "line", "matches", "refuse", "omitted", "when"))
            return false;
    }
    return true;
}

// substitute.rs:588-663
bool substitute_permission_of(const struct json *entry, struct slice name, struct json_list permissions,
                              struct json_option_json_json_list_triple *out, struct slice *error) {
    EACH (permission, permissions) {
        if (grant_text_is(json_get(permission, TEXT("status")), name)) {
            *out = (struct json_option_json_json_list_triple){.first = {true, json_clone(*permission)},
                                                              .second = json_object()};
            return true;
        }
    }
    struct json asked = json_member(entry, TEXT("permission"));
    struct slice word = {};
    bool named = json_is_text(&asked, &word);
    // The admission words leave the choice to the grant lines below.
    bool admission = named && slice_in(word, "asks", "request", "none");
    if (asked.kind == JSON_BOOL && !asked.boolean) {
        *out = (struct json_option_json_json_list_triple){.second = json_object()};
        return true;
    }
    if (named && slice_is(word, "narrowest")) {
        struct json_list any = {};
        struct json grants = json_member(entry, TEXT("grants"));
        struct slice_list lines = grant_lines(&grants);
        EACH (line, lines) {
            struct slice_list single = {};
            PUSH(&single, *line);
            struct json chosen = {};
            if (!grant_covering(permissions, single, name, &chosen, error))
                return false;
            bool seen = false;
            EACH (p, any) {
                if (json_equal(*p, chosen))
                    seen = true;
            }
            if (!seen)
                PUSH(&any, chosen);
        }
        if (!any.count) {
            *error = format("`{}` asks the narrowest permission of no grant lines", name);
            return false;
        }
        *out = (struct json_option_json_json_list_triple){
            .first = {true, any.at[0]}, .second = json_object(), .third = any};
        return true;
    }
    if (named && !admission) {
        EACH (permission, permissions) {
            if (grant_text_is(json_get(permission, TEXT("name")), word)) {
                *out = (struct json_option_json_json_list_triple){.first = {true, json_clone(*permission)},
                                                                  .second = json_object()};
                return true;
            }
        }
        *error = format("`{}` asks permission `{}`, which is not declared", name, word);
        return false;
    }
    if (asked.kind != JSON_NULL && !named) {
        *error = format("`{}`'s `permission` is a permission's name, \"narrowest\" or false, not `{}`", name,
                        json_print(asked));
        return false;
    }
    struct json grant_value = json_member(entry, TEXT("grants"));
    struct slice_json_map *by_argument = json_is_object(&grant_value);
    if (by_argument) {
        struct json by = json_object();
        EACH (member, *by_argument) {
            struct json chosen = {};
            struct slice_list wanted = grant_lines(&member->value);
            if (!grant_covering(permissions, wanted, name, &chosen, error))
                return false;
            json_set(&by, member->key, chosen);
        }
        *out = (struct json_option_json_json_list_triple){.second = by};
        struct slice_json_map *members = json_is_object(&by);
        if (members->count)
            out->first = (struct json_option){true, members->at[0].value};
        return true;
    }
    if (grant_value.kind == JSON_NULL) {
        *out = (struct json_option_json_json_list_triple){.second = json_object()};
        return true;
    }
    struct slice_list wanted = grant_lines(&grant_value);
    struct json chosen = {};
    if (!grant_covering(permissions, wanted, name, &chosen, error))
        return false;
    *out = (struct json_option_json_json_list_triple){.first = {true, chosen}, .second = json_object()};
    return true;
}

// Whether a declared permission is `p`, a `<prefix>.*` one standing for it included (`declared` in Rust).
static bool template_declared(struct json_list permissions, struct slice p) {
    EACH (permission, permissions) {
        const struct json *name_value = json_get(permission, TEXT("name"));
        struct slice text = {};
        if (!name_value || !json_is_text(name_value, &text))
            continue;
        struct slice prefix = {};
        if (slice_equal(text, p) || (slice_strip_suffix(text, TEXT("*"), &prefix) && slice_starts(p, prefix)))
            return true;
    }
    return false;
}

// One of `permissionBy` and `permissionEach`, written to `out` under `key` (a loop body of Rust).
static bool template_field(const struct json *entry, struct slice name, struct json_list permissions,
                           struct json *out, struct slice field, struct slice key, struct slice *error) {
    struct json by = json_member(entry, field);
    struct slice_json_map *options = json_is_object(&by);
    if (!options) {
        if (by.kind != JSON_NULL) {
            *error = format("`{}`'s `{}` maps options to permission names", name, field);
            return false;
        }
        return true;
    }
    struct json options_value = json_member(entry, TEXT("options"));
    EACH (member, *options) {
        struct slice template = {};
        if (!json_is_text(&member->value, &template)) {
            *error =
                format("`{}`'s `{}.{}` is a permission name, `{{}}` for the value", name, field, member->key);
            return false;
        }
        // Each value an enum option can take must name a declared permission.
        struct json type = json_member(declaration_object(&options_value), member->key);
        struct json named_type = json_member(&type, TEXT("type"));
        struct slice type_text = {};
        if (!json_is_text(&type, &type_text))
            json_is_text(&named_type, &type_text);
        struct slice bare_type = declaration_bare(type_text).first;
        struct slice_list members = {};
        struct slice rest = {};
        struct slice member_text = {};
        if (slice_strip_prefix(bare_type, TEXT("enum<"), &rest)
            && slice_strip_suffix(rest, TEXT(">"), &member_text))
            members = slice_split(member_text, TEXT("|"));
        else
            PUSH(&members, TEXT("x"));
        EACH (option_value, members) {
            struct slice asked = slice_replace(template, TEXT("{}"), *option_value);
            if (!template_declared(permissions, asked)) {
                *error = format("`{}`'s `{}.{}` asks `{}`, which is not declared", name, field, member->key,
                                asked);
                return false;
            }
        }
    }
    // A platform's word (one with a `.`) beats the shared option it stands beside in `permissionValue`;
    // a list's flags are asked after its values in `permissionEach`. The order is stable within each group.
    bool by_value = slice_is(key, "permissionValue");
    struct json_list list = {};
    for (int group = 0; group < 2; group++) {
        EACH (member, *options) {
            struct slice template = {};
            json_is_text(&member->value, &template);
            bool late = slice_contains(member->key, TEXT(".")) != by_value;
            if (late == group)
                PUSH(&list, JSON_LIST(json_text(member->key), json_text(template)));
        }
    }
    json_set(out, key, json_array(list));
    return true;
}

// substitute.rs:674-746
bool substitute_permission_templates(const struct json *entry, struct slice name,
                                     struct json_list permissions, struct json *out, struct slice *error) {
    return template_field(entry, name, permissions, out, TEXT("permissionBy"), TEXT("permissionValue"), error)
           && template_field(entry, name, permissions, out, TEXT("permissionEach"), TEXT("permissionEach"),
                             error);
}
