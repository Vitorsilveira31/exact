// contract/cli/src/manifest/widgets.rs
#include "../driver.h"

// A member that is a text, as `as_str` reads it; false when it is absent or another kind.
static bool widgets_text(struct slice_json_map object, struct slice key, struct slice *out) {
    struct json *value = slice_json_map_get(object, key);
    return value && json_is_text(value, out);
}

// A member that must be an identifier: its text, or an error that names it.
static bool widgets_name(struct slice_json_map object, struct slice at, struct slice key, struct slice *out,
                         struct slice *error) {
    struct slice text = {};
    if (!widgets_text(object, key, &text) || !entry_identifier(text)) {
        *error = format("{}.{} must be an identifier", at, key);
        return false;
    }
    *out = text;
    return true;
}

// An optional label: none when the member is absent, and an error when it is not a Swift label.
static bool widgets_label(struct slice_json_map object, struct slice at, struct slice key,
                          struct slice_option *out, struct slice *error) {
    struct json *value = slice_json_map_get(object, key);
    *out = (struct slice_option){};
    if (!value)
        return true;
    *out = widgets_swift_label(value);
    if (!out->some) {
        *error = format("{}.{} must be a non-empty string without control characters", at, key);
        return false;
    }
    return true;
}

// Whether `text` starts with a lowercase ASCII letter and continues with ASCII letters and digits.
static bool widgets_lower_camel(struct slice text) {
    if (!text.length || !is_ascii_lower(text.at[0]))
        return false;
    for (uint32_t i = 1; i < text.length; i++)
        if (!is_ascii_alphanumeric(text.at[i]))
            return false;
    return true;
}

// Whether a choice is an object whose only keys are `value` and `title`.
static bool widgets_choice_keys(const struct json *choice) {
    struct slice_json_map *object = json_is_object(choice);
    if (!object)
        return false;
    EACH (key, *object)
        if (!slice_in(key->key, "value", "title"))
            return false;
    return true;
}

// One `{"value", "title"}` choice of an enum row; `seen` holds the values read so far.
static bool widgets_choice(const struct json *choice, struct slice at, struct slice_set *seen,
                           struct slice_slice_pair *out, struct slice *error) {
    if (!widgets_choice_keys(choice)) {
        *error = format("{} must be {{\"value\", \"title\"}}", at);
        return false;
    }
    struct slice_json_map object = *json_is_object(choice);
    struct json *value_json = slice_json_map_get(object, TEXT("value"));
    struct slice_option value = {};
    if (value_json)
        value = widgets_swift_label(value_json);
    if (!value.some) {
        *error = format("{}.value must be a non-empty string without control characters", at);
        return false;
    }
    if (!slice_set_add(seen, value.value)) {
        *error = format("{}.value repeats {}; remove the duplicate", at, value.value);
        return false;
    }
    struct slice_option title = {};
    if (!widgets_label(object, at, TEXT("title"), &title, error))
        return false;
    if (!title.some) {
        *error = format("{}.title is required: the choice's label in the sheet", at);
        return false;
    }
    *out = (struct slice_slice_pair){value.value, title.value};
    return true;
}

// Whether some choice of the row has this value.
static bool widgets_has_value(struct slice_slice_pair_list values, struct slice value) {
    EACH (choice, values)
        if (slice_equal(choice->first, value))
            return true;
    return false;
}

// One row of a configuration's `parameters`: an enum with its name, label, choices and default.
static bool widgets_parameter(const struct json *row, struct slice at, struct slice_set *names,
                              struct widgets_parameter *out, struct slice *error) {
    struct slice_json_map *object = json_is_object(row);
    if (!object) {
        *error = format("{} must be an object", at);
        return false;
    }
    struct slice_json_map map = *object;
    EACH (key, map)
        if (!slice_in(key->key, "name", "title", "type", "values", "default")) {
            *error = format("{}.{} is unknown; remove it", at, key->key);
            return false;
        }
    struct slice type = {};
    if (!widgets_text(map, TEXT("type"), &type) || !slice_is(type, "enum")) {
        *error = format("{}.type must be `enum`: a fixed list of values", at);
        return false;
    }
    struct slice name = {};
    if (!widgets_text(map, TEXT("name"), &name) || !widgets_lower_camel(name)) {
        *error =
            format("{}.name must be a lowerCamelCase identifier, a field of the configuration shape", at);
        return false;
    }
    if (!slice_set_add(names, name)) {
        *error = format("{}.name repeats {}; give each parameter a unique name", at, name);
        return false;
    }
    struct slice_option title = {};
    if (!widgets_label(map, at, TEXT("title"), &title, error))
        return false;
    if (!title.some) {
        *error = format("{}.title is required: the row's label in the sheet", at);
        return false;
    }
    struct json *values_value = slice_json_map_get(map, TEXT("values"));
    struct json_list *choices = values_value ? json_is_array(values_value) : nullptr;
    if (!choices || !choices->count) {
        *error = format("{}.values must be a nonempty array of {{\"value\", \"title\"}}", at);
        return false;
    }
    struct slice_set seen = {};
    struct slice_slice_pair_list values = {};
    for (uint32_t j = 0; j < choices->count; j++) {
        struct slice_slice_pair pair = {};
        if (!widgets_choice(&choices->at[j], format("{}.values[{}]", at, j), &seen, &pair, error))
            return false;
        PUSH(&values, pair);
    }
    struct slice default_ = values.at[0].first;
    if (slice_json_map_has(map, TEXT("default"))) {
        struct slice chosen = {};
        if (!widgets_text(map, TEXT("default"), &chosen) || !widgets_has_value(values, chosen)) {
            *error = format("{}.default must be one of its values", at);
            return false;
        }
        default_ = chosen;
    }
    *out = (struct widgets_parameter){name, title.value, values, default_};
    return true;
}

// One entry of `widgets`: a row of the array, checked against the rules of its keys.
static bool widgets_row(const struct json *row, struct slice at, struct slice_set *kinds, struct widget *out,
                        struct slice *error) {
    struct slice_json_map *object_pointer = json_is_object(row);
    if (!object_pointer) {
        *error = format("{} must be an object", at);
        return false;
    }
    struct slice_json_map object = *object_pointer;
    EACH (key, object)
        if (!slice_in(key->key, "kind", "title", "description", "families", "watchFamilies", "component",
                      "props", "refresh", "requiresSecrets", "preview", "configuration")) {
            *error = format("{}.{} is unknown; remove it", at, key->key);
            return false;
        }
    struct slice kind = {};
    if (!widgets_name(object, at, TEXT("kind"), &kind, error))
        return false;
    if (!slice_set_add(kinds, slice_ascii_lower(kind))) {
        *error = format("{}.kind repeats {}; give each widget a unique kind", at, kind);
        return false;
    }

    struct json *families_value = slice_json_map_get(object, TEXT("families"));
    struct json_list *family_values = families_value ? json_is_array(families_value) : nullptr;
    if (!family_values || !family_values->count) {
        *error = format("{}.families must be a nonempty array", at);
        return false;
    }
    struct slice_set seen = {};
    struct slice_list families = {};
    EACH (value, *family_values) {
        struct slice family = {};
        if (!json_is_text(value, &family)
            || !slice_in(family, "systemSmall", "systemMedium", "systemLarge", "systemExtraLarge",
                         "accessoryCircular", "accessoryRectangular", "accessoryInline", "accessoryCorner")) {
            *error = format("{}.families: use a WidgetKit family name", at);
            return false;
        }
        if (!slice_set_add(&seen, family)) {
            *error = format("{}.families repeats {}; remove the duplicate", at, family);
            return false;
        }
        PUSH(&families, family);
    }

    struct slice_list watch_families = {};
    struct json *watch_value = slice_json_map_get(object, TEXT("watchFamilies"));
    if (watch_value) {
        struct json_list *watch = json_is_array(watch_value);
        if (!watch || !watch->count) {
            *error = format("{}.watchFamilies must be a nonempty array", at);
            return false;
        }
        struct slice_set watch_seen = {};
        EACH (value, *watch) {
            struct slice family = {};
            if (!json_is_text(value, &family)
                || !slice_in(family, "accessoryCircular", "accessoryRectangular", "accessoryInline",
                             "accessoryCorner")) {
                *error = format("{}.watchFamilies: use an accessory family name", at);
                return false;
            }
            if (!slice_set_add(&watch_seen, family)) {
                *error = format("{}.watchFamilies repeats {}; remove the duplicate", at, family);
                return false;
            }
            PUSH(&watch_families, family);
        }
    } else {
        EACH (family, families)
            if (slice_starts(*family, TEXT("accessory")))
                PUSH(&watch_families, *family);
    }

    struct json *preview_value = slice_json_map_get(object, TEXT("preview"));
    if (!preview_value || !json_is_object(preview_value)) {
        *error = format("{}.preview must be an object of props", at);
        return false;
    }
    struct json preview = json_clone(*preview_value);

    struct configuration_option configuration = {};
    struct json *configuration_value = slice_json_map_get(object, TEXT("configuration"));
    if (configuration_value) {
        configuration.some = true;
        if (!widgets_configuration(configuration_value, format("{}.configuration", at), &configuration.value,
                                   error))
            return false;
    }
    if (watch_families.count && configuration.some) {
        size_t count = 1;
        EACH (parameter, configuration.value.parameters) {
            size_t n = parameter->values.count;
            count = n && count > SIZE_MAX / n ? SIZE_MAX : count * n;
        }
        if (count > 64) {
            *error =
                format("{}.configuration allows at most 64 watch recommendations (the product of parameter "
                       "value counts); reduce the values or parameters",
                       at);
            return false;
        }
    }

    struct slice_option title = {}, description = {};
    if (!widgets_label(object, at, TEXT("title"), &title, error))
        return false;
    if (!widgets_label(object, at, TEXT("description"), &description, error))
        return false;
    struct slice component = {}, props = {}, refresh = {};
    if (!widgets_name(object, at, TEXT("component"), &component, error))
        return false;
    if (!widgets_name(object, at, TEXT("props"), &props, error))
        return false;
    if (!widgets_name(object, at, TEXT("refresh"), &refresh, error))
        return false;
    bool requires_secrets = false;
    struct json *secrets = slice_json_map_get(object, TEXT("requiresSecrets"));
    if (secrets && !json_is_bool(secrets, &requires_secrets)) {
        *error = format("{}.requiresSecrets must be a boolean", at);
        return false;
    }
    *out = (struct widget){
        .kind = kind,
        .title = title,
        .description = description,
        .families = families,
        .watch_families = watch_families,
        .component = component,
        .props = props,
        .refresh = refresh,
        .requires_secrets = requires_secrets,
        .preview = preview,
        .configuration = configuration,
    };
    return true;
}

// widgets.rs:85-218
bool manifest_widgets(const struct manifest *self, struct widget_list *out, struct slice *error) {
    struct json *value = json_get(&self->json, TEXT("widgets"));
    if (!value) {
        *out = (struct widget_list){};
        return true;
    }
    struct json_list *rows = json_is_array(value);
    if (!rows) {
        *error = TEXT("widgets must be an array");
        return false;
    }
    struct slice_set kinds = {};
    struct widget_list widgets = {};
    for (uint32_t i = 0; i < rows->count; i++) {
        struct widget widget = {};
        if (!widgets_row(&rows->at[i], format("widgets[{}]", i), &kinds, &widget, error))
            return false;
        PUSH(&widgets, widget);
    }
    *out = widgets;
    return true;
}

// A label is a Swift string literal in the generated widget bundle.
// widgets.rs:222-232
struct slice_option widgets_swift_label(const struct json *value) {
    struct slice text = {};
    if (!json_is_text(value, &text) || !slice_trim(text).length)
        return (struct slice_option){};
    for (uint32_t i = 0; i < text.length;) {
        uint32_t code = next_code_point(text, &i);
        if (is_control(code) || code == 0x2028 || code == 0x2029)
            return (struct slice_option){};
    }
    return (struct slice_option){true, text};
}

// widgets.rs:234-344
bool widgets_configuration(const struct json *value, struct slice at, struct configuration *out,
                           struct slice *error) {
    struct slice_json_map *object_pointer = json_is_object(value);
    if (!object_pointer) {
        *error = format("{} must be an object with `title` and `parameters`", at);
        return false;
    }
    struct slice_json_map object = *object_pointer;
    EACH (key, object)
        if (!slice_in(key->key, "title", "description", "parameters")) {
            *error = format("{}.{} is unknown; remove it", at, key->key);
            return false;
        }
    struct slice_option title = {}, description = {};
    if (!widgets_label(object, at, TEXT("title"), &title, error))
        return false;
    if (!title.some) {
        *error = format("{}.title is required: the intent's title", at);
        return false;
    }
    if (!widgets_label(object, at, TEXT("description"), &description, error))
        return false;
    struct json *rows_value = slice_json_map_get(object, TEXT("parameters"));
    struct json_list *rows = rows_value ? json_is_array(rows_value) : nullptr;
    if (!rows || !rows->count) {
        *error = format("{}.parameters must be a nonempty array", at);
        return false;
    }
    struct slice_set names = {};
    struct widgets_parameter_list parameters = {};
    for (uint32_t i = 0; i < rows->count; i++) {
        struct widgets_parameter parameter = {};
        if (!widgets_parameter(&rows->at[i], format("{}.parameters[{}]", at, i), &names, &parameter, error))
            return false;
        PUSH(&parameters, parameter);
    }
    *out = (struct configuration){title.value, description, parameters};
    return true;
}
