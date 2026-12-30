// contract/cli/src/manifest/watch.rs
#include "../driver.h"

// watch.rs:41-50: the `.contract` file's stem is a non-empty run of letters, digits, `_` and `-`.
static bool watch_source_stem(struct slice stem) {
    if (!stem.length)
        return false;
    for (uint32_t i = 0; i < stem.length; i++) {
        uint8_t c = (uint8_t)stem.at[i];
        if (!(is_ascii_alphanumeric(c) || c == '_' || c == '-'))
            return false;
    }
    return true;
}

// watch.rs:51-72: `{"state": [...]}` with each state once; a leading `_` is not part of the word.
static bool watch_sync(const struct json *sync, struct slice_list *out) {
    const struct slice_json_map *object = json_is_object(sync);
    if (!object || object->count != 1)
        return false;
    struct json state = json_member(sync, TEXT("state"));
    struct json_list *names = json_is_array(&state);
    if (!names || !names->count)
        return false;
    struct slice_list list = {};
    struct slice_set seen = {};
    EACH (name, *names) {
        struct slice text = {};
        if (!json_is_text(name, &text))
            return false;
        struct slice word = text;
        while (word.length && word.at[0] == '_')
            word = slice_from(word, 1);
        if (!entry_identifier(word) || !slice_set_add(&seen, text))
            return false;
        PUSH(&list, text);
    }
    *out = list;
    return true;
}

// watch.rs:24-87
bool manifest_watch(const struct manifest *self, struct watch_entry_option *out, struct slice *error) {
    struct json *value = json_get(&self->json, TEXT("watch"));
    if (!value) {
        *out = (struct watch_entry_option){};
        return true;
    }
    struct slice_json_map *object = json_is_object(value);
    if (!object) {
        *error = TEXT("watch must be an object");
        return false;
    }
    EACH (member, *object) {
        if (!slice_in(member->key, "source", "component", "sync")) {
            *error = format("watch.{} is unknown; remove it", member->key);
            return false;
        }
    }
    struct slice component = {};
    struct json component_value = json_member(value, TEXT("component"));
    if (!json_is_text(&component_value, &component) || !entry_identifier(component)) {
        *error = TEXT("watch.component must be an identifier");
        return false;
    }
    struct slice source = {};
    struct json source_value = json_member(value, TEXT("source"));
    struct slice stem = {};
    if (!json_is_text(&source_value, &source) || !slice_strip_suffix(source, TEXT(".contract"), &stem)
        || !watch_source_stem(stem)) {
        *error =
            TEXT("watch.source must name a `.contract` file beside app.contract, such as `watch.contract`");
        return false;
    }
    struct slice_list sync = {};
    struct json *sync_value = json_get(value, TEXT("sync"));
    if (sync_value && !watch_sync(sync_value, &sync)) {
        *error = TEXT("watch.sync must list each state once, such as `{\"state\": [\"routine\"]}`");
        return false;
    }
    struct widget_list widgets = {};
    struct activity_list activities = {};
    if (!manifest_widgets(self, &widgets, error) || !manifest_live_activities(self, &activities, error))
        return false;
    bool taken = false;
    EACH (widget, widgets)
        taken |= slice_equal_ignore_case(widget->kind, WATCH_KIND);
    EACH (activity, activities)
        taken |= slice_equal_ignore_case(activity->kind, WATCH_KIND);
    if (taken) {
        *error =
            format("a widget or activity has the kind `{}`, which names the watch entry's plan; rename it",
                   WATCH_KIND);
        return false;
    }
    *out = (struct watch_entry_option){true, {source, component, sync}};
    return true;
}
