// contract/cli/src/manifest/activities.rs
#include "../driver.h"

// A name read as an identifier: the member's text, or an error that names it.
static bool activity_name(struct slice_json_map object, struct slice at, struct slice key, struct slice *out,
                          struct slice *error) {
    struct json *value = slice_json_map_get(object, key);
    struct slice text = {};
    if (!value || !json_is_text(value, &text) || !entry_identifier(text)) {
        *error = format("{}.{} must be an identifier", at, key);
        return false;
    }
    *out = text;
    return true;
}

// Whether a label has text other than white space, and no control character or line separator.
static bool activity_label_ok(struct slice text) {
    if (!slice_trim(text).length)
        return false;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t c = next_code_point(text, &i);
        if (is_control(c) || c == 0x2028 || c == 0x2029)
            return false;
    }
    return true;
}

// An optional label: none when the member is absent, and an error when it is not a label.
static bool activity_label(struct slice_json_map object, struct slice at, struct slice key,
                           struct slice_option *out, struct slice *error) {
    *out = (struct slice_option){};
    struct json *value = slice_json_map_get(object, key);
    struct slice text = {};
    if (!value)
        return true;
    if (!json_is_text(value, &text) || !activity_label_ok(text)) {
        *error = format("{}.{} must be a non-empty string without control characters", at, key);
        return false;
    }
    *out = (struct slice_option){true, text};
    return true;
}

// An optional Boolean: false when the member is absent.
static bool activity_flag(struct slice_json_map object, struct slice at, struct slice key, bool *out,
                          struct slice *error) {
    *out = false;
    struct json *value = slice_json_map_get(object, key);
    bool flag = false;
    if (!value)
        return true;
    if (!json_is_bool(value, &flag)) {
        *error = format("{}.{} must be a Boolean", at, key);
        return false;
    }
    *out = flag;
    return true;
}

// activities.rs:36-74
bool manifest_live_activities(const struct manifest *self, struct activity_list *out, struct slice *error) {
    struct json *value = json_get(&self->json, TEXT("live_activities"));
    if (!value) {
        *out = (struct activity_list){};
        return true;
    }
    struct json_list *rows = json_is_array(value);
    if (!rows) {
        *error = TEXT("live_activities must be an array");
        return false;
    }
    struct widget_list widgets = {};
    if (!manifest_widgets(self, &widgets, error))
        return false;
    struct slice_set kinds = {};
    EACH (w, widgets)
        slice_set_add(&kinds, slice_ascii_lower(w->kind));
    struct activity_list list = {};
    for (uint32_t i = 0; i < rows->count; i++) {
        struct slice at = format("live_activities[{}]", i);
        struct slice_json_map *object = json_is_object(&rows->at[i]);
        if (!object) {
            *error = format("{} must be an object", at);
            return false;
        }
        EACH (entry, *object)
            if (!slice_in(entry->key, "kind", "component", "state", "preview", "title", "description", "push",
                          "frequent")) {
                *error = format("{}.{} is unknown; remove it", at, entry->key);
                return false;
            }
        struct activity a = {};
        if (!activity_name(*object, at, TEXT("kind"), &a.kind, error))
            return false;
        if (!slice_set_add(&kinds, slice_ascii_lower(a.kind))) {
            *error = format("{}.kind repeats {}; give each widget and activity a unique kind", at, a.kind);
            return false;
        }
        if (!activity_label(*object, at, TEXT("title"), &a.title, error))
            return false;
        if (!activity_label(*object, at, TEXT("description"), &a.description, error))
            return false;
        if (!activity_name(*object, at, TEXT("component"), &a.component, error))
            return false;
        if (!activity_name(*object, at, TEXT("state"), &a.state, error))
            return false;
        struct json *preview = slice_json_map_get(*object, TEXT("preview"));
        if (!preview || !json_is_object(preview)) {
            *error = format("{}.preview must be an object of state fields", at);
            return false;
        }
        a.preview = json_clone(*preview);
        if (!activity_flag(*object, at, TEXT("push"), &a.push, error))
            return false;
        if (!activity_flag(*object, at, TEXT("frequent"), &a.frequent, error))
            return false;
        PUSH(&list, a);
    }
    *out = list;
    return true;
}
