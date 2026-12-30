// contract/cli/src/module_targets.rs
#include "driver.h"

static const struct slice MODULE_TARGETS_1[] = {
    TEXT("ios"), TEXT("macos"), TEXT("tvos"), TEXT("android"), TEXT("web"), TEXT("linux"), TEXT("windows"),
};
const struct slice_list MODULE_TARGETS = {(void *)MODULE_TARGETS_1, 7, 0};

// module_targets.rs:107-109
struct syntax_span_option module_targets_import(const struct sources_sources *sources, struct slice name) {
    EACH (import, sources->imports) {
        if (slice_equal(import->name, name))
            return (struct syntax_span_option){true, import->span};
    }
    return (struct syntax_span_option){};
}

// module_targets.rs:397-404
struct package_step package_step_source(struct slice specifier) {
    return (struct package_step){.specifier = specifier, .view = false, .from_app = false, .within = {}};
}

// module_targets.rs:406-411
struct package_step package_step_view(struct slice specifier) {
    struct package_step step = package_step_source(specifier);
    step.view = true;
    return step;
}

// module_targets.rs:413-419
struct package_step package_step_data(struct slice specifier, struct slice within) {
    struct package_step step = package_step_source(specifier);
    step.from_app = true;
    step.within = within;
    return step;
}

// module_targets.rs:594-596
struct slice_option module_targets_operation_owner(struct slice substitute) {
    struct json value = {};
    struct slice error;
    if (!json_parse(substitute, &value, &error))
        return (struct slice_option){};
    return module_targets_owner_of(&value);
}

// module_targets.rs:598-600
struct slice_option module_targets_owner_of(const struct json *substitute) {
    struct json owner = json_member(substitute, TEXT("owner"));
    struct slice text;
    if (!json_is_text(&owner, &text))
        return (struct slice_option){};
    return (struct slice_option){true, text};
}

// module_targets.rs:698-703
struct slice module_targets_portable_path(struct slice path) {
    struct path_component_list components = path_components(path);
    struct slice_list parts = {};
    EACH (component, components)
        PUSH(&parts, component->text);
    return slice_join(parts, TEXT("/"));
}

static bool same_component(const struct path_component *a, const struct path_component *b) {
    if (a->kind != b->kind)
        return false;
    return a->kind == PATH_PREFIX ? path_same(a->text, b->text) : slice_equal(a->text, b->text);
}

// module_targets.rs:705-722
struct slice_option module_targets_relative_source_root(struct slice app, struct slice source) {
    struct path_component_list a = path_components(app);
    struct path_component_list b = path_components(source);
    uint32_t shared = 0;
    while (shared < a.count && shared < b.count && same_component(&a.at[shared], &b.at[shared]))
        shared++;
    if (shared == 0)
        return (struct slice_option){};
    for (uint32_t i = shared; i < b.count; i++)
        if (b.at[i].kind != PATH_NORMAL)
            return (struct slice_option){};
    struct path_component_list parts = {};
    struct path_component parent = {PATH_PARENT, TEXT("..")};
    for (uint32_t i = shared; i < a.count; i++)
        PUSH(&parts, parent);
    for (uint32_t i = shared; i < b.count; i++)
        PUSH(&parts, b.at[i]);
    return (struct slice_option){true, path_of(parts)};
}

// module_targets.rs:1298-1328
struct slice_selected_declaration_pair_option module_targets_source_interface(
    const struct sources_sources *sources, size_t index) {
    const struct resolve_origin *origin = &sources->origins.at[index];
    if (origin->kind != RESOLVE_ORIGIN_PACKAGE)
        return (struct slice_selected_declaration_pair_option){};
    struct slice file = sources->paths.at[index];
    struct slice_option file_name = path_file_name(file);
    if (!file_name.some || !slice_is(file_name.value, "exact.json"))
        return (struct slice_selected_declaration_pair_option){};
    struct json json = {};
    struct slice error;
    if (!json_parse(sources->texts.at[index], &json, &error))
        return (struct slice_selected_declaration_pair_option){};
    struct json kind = json_member(&json, TEXT("kind"));
    struct slice kind_text;
    if (!json_is_text(&kind, &kind_text) || !slice_is(kind_text, "interface"))
        return (struct slice_selected_declaration_pair_option){};
    struct endorsed_list *found = size_endorsed_list_map_get(sources->endorsed, index);
    struct endorsed_list endorsed = found ? endorsed_list_clone(*found) : (struct endorsed_list){};
    struct selected_declaration selected = {
        .name = origin->package.name,
        .file = file,
        .root = origin->package.root,
        .version = origin->package.version,
        .json = json,
        .digest = sources->digests.at[index],
        .owner = {},
        .endorsed = endorsed,
    };
    return (struct slice_selected_declaration_pair_option){true, {origin->package.name, selected}};
}
