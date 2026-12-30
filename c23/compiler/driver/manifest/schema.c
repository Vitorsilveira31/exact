// contract/cli/src/manifest/schema.rs
#include "minimum.h"

// schema.rs:9-9
static const uint8_t SCHEMA_BYTES[] = {
#embed "../../../../tools/browser/app.schema.json"
};
const struct slice SCHEMA_SOURCE = {(const char *)SCHEMA_BYTES, sizeof SCHEMA_BYTES};

// schema.rs:10-11
thread_local struct schema_option SCHEMA;

// The `properties` or `$defs` object of the schema: each rule keeps the text of its value and is parsed on first use.
static struct slice_schema_rule_map schema_rules(struct slice text) {
    struct slice_slice_map members = {};
    struct slice error = {};
    if (!json_members(text, &members, &error))
        panic(TEXT("app schema"));
    struct slice_schema_rule_map rules = {};
    EACH (member, members)
        slice_schema_rule_map_put(&rules, member->key, (struct schema_rule){member->value, {}});
    return rules;
}

// The schema as the Rust splits it: `properties` and `$defs`, and `root` with the other members.
static struct schema schema_load(void) {
    struct slice_slice_map members = {};
    struct slice error = {};
    if (!json_members(SCHEMA_SOURCE, &members, &error))
        panic(TEXT("app schema"));
    struct slice *properties = slice_slice_map_get(members, TEXT("properties"));
    struct slice *definitions = slice_slice_map_get(members, TEXT("$defs"));
    if (!properties || !definitions)
        panic(TEXT("app schema"));
    struct json root = {};
    if (!json_parse(SCHEMA_SOURCE, &root, &error))
        panic(TEXT("app schema"));
    slice_json_map_remove(&root.object, TEXT("properties"), nullptr);
    slice_json_map_remove(&root.object, TEXT("$defs"), nullptr);
    return (struct schema){schema_rules(*properties), schema_rules(*definitions), root};
}

// SCHEMA, read on first use.
static const struct schema *schema_get(void) {
    if (!SCHEMA.some) {
        clear_at_end(&SCHEMA, sizeof SCHEMA);
        SCHEMA = (struct schema_option){true, schema_load()};
    }
    return &SCHEMA.value;
}

// `Value::pointer`: the value that a JSON pointer names, or null.
static const struct json *schema_pointer(const struct json *value, struct slice pointer) {
    if (!pointer.length)
        return value;
    if (!slice_starts(pointer, TEXT("/")))
        return nullptr;
    struct slice_list tokens = slice_split(pointer, TEXT("/"));
    for (uint32_t i = 1; i < tokens.count; i++) {
        struct slice token =
            slice_replace(slice_replace(tokens.at[i], TEXT("~1"), TEXT("/")), TEXT("~0"), TEXT("~"));
        if (value->kind == JSON_OBJECT) {
            value = json_get(value, token);
        } else if (value->kind == JSON_ARRAY) {
            uint32_t index = 0;
            bool numeral = token.length && token.at[0] != '+' && (token.at[0] != '0' || token.length == 1);
            value = numeral && slice_u32(token, &index) ? json_at(value, index) : nullptr;
        } else {
            return nullptr;
        }
        if (!value)
            return nullptr;
    }
    return value;
}

// `x[key]` as a whole number. The schema always has it, so a missing one is a bug.
static uint64_t schema_whole(const struct json *x, struct slice key) {
    struct json member = json_member(x, key);
    uint64_t number = 0;
    if (!json_is_u64(&member, &number))
        UNREACHABLE("app schema lacks a whole number");
    return number;
}

// schema.rs:34-37
const struct json *schema_rule_get(struct schema_rule *self) {
    if (!self->parsed.some) {
        struct json value = {};
        struct slice error = {};
        if (!json_parse(self->raw, &value, &error))
            panic(TEXT("app schema rule"));
        self->parsed = (struct json_option){true, value};
    }
    return &self->parsed.value;
}

// schema.rs:40-51
const struct json *schema_resolve(struct slice pointer) {
    const struct schema *schema = schema_get();
    struct slice path = {};
    struct slice_schema_rule_map rules = {};
    if (slice_strip_prefix(pointer, TEXT("/properties/"), &path))
        rules = schema->properties;
    else if (slice_strip_prefix(pointer, TEXT("/$defs/"), &path))
        rules = schema->definitions;
    else
        return schema_pointer(&schema->root, pointer);
    uint32_t slash = slice_find(path, TEXT("/"), 0);
    struct slice key = slash == NONE ? path : slice_to(path, slash);
    struct slice name = slice_replace(slice_replace(key, TEXT("~1"), TEXT("/")), TEXT("~0"), TEXT("~"));
    struct schema_rule *rule = slice_schema_rule_map_get(rules, name);
    return rule ? schema_pointer(schema_rule_get(rule), slice_from(path, key.length)) : nullptr;
}

// schema.rs:78-110
// The schema supplies the bounds. A local build can narrow them to the NDK it will use.
bool manifest_android_minimum(const struct json *config, bool world, struct u32_option ndk_max,
                              uint32_t *out, struct slice *error) {
    const struct json *requested = schema_pointer(config, MANIFEST_ANDROID_MINIMUM);
    const struct json *rule =
        schema_resolve(TEXT("/properties/host/properties/android/properties/minSdkVersion"));
    uint32_t target = (uint32_t)schema_whole(rule, TEXT("maximum"));
    uint32_t maximum = ndk_max.some ? ndk_max.value : target;
    if (maximum > target)
        maximum = target;
    const struct json *range = rule;
    if (world)
        range = schema_resolve(TEXT("/then/properties/host/properties/android/properties/minSdkVersion"));
    uint32_t minimum = (uint32_t)schema_whole(range, TEXT("minimum"));
    struct json fallback = json_member(range, TEXT("default"));
    uint64_t fallback_number = 0;
    uint32_t default_value = json_is_u64(&fallback, &fallback_number) ? (uint32_t)fallback_number : minimum;
    uint32_t needed = requested ? minimum : default_value;
    if (maximum < needed) {
        *error =
            format("The installed NDK supports up to API {}. Install an NDK supporting API {} through {}.",
                   maximum, needed, target);
        return false;
    }
    if (!requested) {
        *out = default_value;
        return true;
    }
    uint64_t selected = 0;
    if (json_is_u64(requested, &selected) && selected >= minimum && selected <= maximum) {
        *out = (uint32_t)selected;
        return true;
    }
    struct slice reason = maximum < target ? TEXT(" with the installed NDK") : TEXT("");
    *error = format("Set host.android.minSdkVersion to an integer from {} to {}{}. Omit the decimal point.",
                    minimum, maximum, reason);
    return false;
}

// schema.rs:113-131
// Locate the authored JSON token even if the same text occurs elsewhere in the manifest.
struct syntax_span_option manifest_android_minimum_span(struct u8_list bytes) {
    struct slice text = text_of_bytes(bytes);
    if (!text_is_utf8(text))
        return (struct syntax_span_option){};
    struct slice value = text;
    struct slice_list keys = slice_split(MANIFEST_ANDROID_MINIMUM, TEXT("/"));
    for (uint32_t i = 1; i < keys.count; i++) {
        struct slice_slice_map object = {};
        struct slice error = {};
        if (!json_members(value, &object, &error))
            return (struct syntax_span_option){};
        struct slice *member = slice_slice_map_get(object, keys.at[i]);
        if (!member)
            return (struct syntax_span_option){};
        value = *member;
    }
    uint32_t start = (uint32_t)(value.at - text.at);
    struct slice prefix = slice_to(text, start);
    uint32_t line = 1;
    for (uint32_t i = 0; i < prefix.length; i++)
        if (prefix.at[i] == '\n')
            line++;
    uint32_t last_newline = slice_rfind(prefix, TEXT("\n"));
    uint32_t line_start = last_newline == NONE ? 0 : last_newline + 1;
    uint32_t col = start - line_start + 1;
    return (struct syntax_span_option){true, syntax_span_at(line, col, col + value.length, 0)};
}

// The field names of `web_shortcuts` whose chords are checked.
static const struct slice SHORTCUT_FIELDS[] = {TEXT("in_editors"), TEXT("repeat")};

// schema.rs:134-195
void schema_check(const struct json *value, struct issues *issues) {
    schema_validate(value, &schema_get()->root, TEXT(""), issues);
    struct json shortcuts = json_member(value, TEXT("web_shortcuts"));
    for (size_t f = 0; f < sizeof SHORTCUT_FIELDS / sizeof *SHORTCUT_FIELDS; f++) {
        struct json field_value = json_member(&shortcuts, SHORTCUT_FIELDS[f]);
        struct json_list *list = json_is_array(&field_value);
        for (uint32_t i = 0; list && i < list->count; i++) {
            struct slice chord = {};
            if (!json_is_text(&list->at[i], &chord))
                continue;
            struct slice_list_slice_pair parts = {};
            struct slice why = {};
            if (!shortcut_split_chord(chord, TEXT("Mod"), &parts, &why))
                issues_add(issues, TEXT("manifest-value"),
                           format("/web_shortcuts/{}/{}", SHORTCUT_FIELDS[f], i), why);
        }
    }
    struct json worlds = json_member(value, TEXT("worlds"));
    struct json multi = json_member(value, TEXT("multiTouchWorlds"));
    struct json_list *multi_list = json_is_array(&multi);
    for (uint32_t i = 0; multi_list && i < multi_list->count; i++) {
        struct slice name = {};
        if (json_is_text(&multi_list->at[i], &name) && !json_get(&worlds, name))
            issues_add(issues, TEXT("manifest-value"), format("/multiTouchWorlds/{}", i),
                       format("Declare `{}` in `worlds` or remove it from `multiTouchWorlds`.", name));
    }
    const struct json *app_name = schema_pointer(value, TEXT("/app/name"));
    struct slice name = {};
    if (app_name && json_is_text(app_name, &name) && slice_contains(name, TEXT("\xEF\xBB\xBF")))
        issues_add(issues, TEXT("manifest-value"), TEXT("/app/name"),
                   TEXT("Remove U+FEFF. This byte order mark is invisible, and iOS refuses the signature of "
                        "an app whose name starts with it."));
    struct slice domains = TEXT("/host/ios/associatedDomains");
    const struct json *entries = schema_pointer(value, domains);
    struct json_list *entry_list = entries ? json_is_array(entries) : nullptr;
    for (uint32_t i = 0; entry_list && i < entry_list->count; i++) {
        struct slice text = {};
        json_is_text(&entry_list->at[i], &text);
        for (uint32_t pos = 0; pos < text.length;) {
            uint32_t c = next_code_point(text, &pos);
            // XML 1.0 (section 2.2) also excludes the last two characters from a property list.
            if (is_control(c) || c == 0xFFFE || c == 0xFFFF) {
                issues_add(issues, TEXT("manifest-value"), format("{}/{}", domains, i),
                           format("Remove U+{:04X}. An associated domain cannot contain this character.", c));
                break;
            }
        }
    }
    if (schema_pointer(value, MANIFEST_ANDROID_MINIMUM)) {
        bool world = schema_pointer(value, TEXT("/worlds/world")) != nullptr;
        uint32_t minimum = 0;
        struct slice why = {};
        if (!manifest_android_minimum(value, world, (struct u32_option){}, &minimum, &why))
            issues_add(issues, TEXT("manifest-value"), MANIFEST_ANDROID_MINIMUM, why);
    }
}
