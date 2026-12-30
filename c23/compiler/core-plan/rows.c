// engine/core-plan/src/rows.rs
#include "core-plan.h"

static bool core_plan_links_controls_support(const struct core_plan_links *self, struct slice_slice_pair arg1,
                                             enum admission_host host);

// rows.rs:8-62
static bool core_plan_links_controls_support(const struct core_plan_links *self, struct slice_slice_pair arg1,
                                             enum admission_host host) {
    struct slice kind = arg1.first, name = arg1.second;
    // Host controls cannot replace a missing style link or presenter.
    if (slice_is(kind, "style")) {
        // Tests read these from a style snapshot, where no host draws them.
        if (slice_in(name, "text_shadow", "filter"))
#if EXACT_CORE_PRODUCT
            return false;
#else
            return self->native && self->native->style_snapshot;
#endif
        if (slice_in(name, "value-unlinked", "outline_style", "rotate", "rotate_axis", "user_select",
                     "writing_mode"))
            return false;
        return true;
    }
    if (slice_is(kind, "prop"))
        return !slice_is(name, "native-tables-unlinked");
    if (slice_is(kind, "value")) {
        // Tests read these from a style snapshot, where no host draws them.
        if (slice_in(name, "style.outline_style", "style.transform"))
            return self->native && self->native->style_snapshot && !self->product.some
                   && host == ADMISSION_HOST_PORTABLE && !native_tables_uikit_scene(host, self->style_column);
        // The arms that only some builds have stand under their own conditions.
#if !EXACT_CORE_PRODUCT || (EXACT_VECTOR_CLIPS && EXACT_VECTOR_GRADIENTS)
        if (slice_in(name, "style.clip_path", "style.svg_mask", "style.stop_color", "style.stop_opacity",
                     "style.scroll_behavior", "style.visibility", "style.filter", "style.text_shadow",
                     "style.shadow_clip", "style.shadow_pair", "style.layout_transition",
                     "style.press_haptic", "style.rotate", "style.rotate_axis", "style.transform_origin",
                     "style.user_select"))
            return false;
#else
#if !EXACT_CORE_PRODUCT || EXACT_VECTOR_CLIPS
        if (slice_in(name, "style.clip_path", "style.svg_mask"))
            return false;
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VECTOR_GRADIENTS
        if (slice_in(name, "style.stop_color", "style.stop_opacity"))
            return false;
#endif
        if (slice_in(name, "style.scroll_behavior", "style.visibility", "style.filter", "style.text_shadow",
                     "style.shadow_clip", "style.shadow_pair", "style.layout_transition",
                     "style.press_haptic", "style.rotate", "style.rotate_axis", "style.transform_origin",
                     "style.user_select"))
            return false;
#endif
        // An open tag can select a description whose margins the host cannot supply.
        if (slice_in(name, "prop.semanticTag", "prop.semanticTag.dl", "prop.semanticTag.dd"))
            return (UINT32_MAX & PROPERTY_WORDS) == 0;
        return slice_starts(name, TEXT("style.")) || slice_starts(name, TEXT("prop."));
    }
    if (slice_is(kind, "handlers"))
        return slice_starts(name, TEXT("event."));
    if (slice_is(kind, "completion"))
        return slice_starts(name, TEXT("timers."));
    return slice_in(kind, "style-binding", "node", "nodes", "timers", "list", "resources", "table", "theme");
}

// rows.rs:64-109
bool core_plan_links_supports(const struct core_plan_links *self, struct slice key,
                              struct support_lower_option (*lookup)(void *context, struct slice),
                              void *context, bool routed, struct admission_host_option controls) {
    struct slice name;
    if (slice_strip_prefix(key, TEXT("opcode."), &name))
        return self->opcodes(name);
    if (lookup(context, key).some || slice_list_has(MUTATION_WORK, key)
        || (routed && slice_equal(key, TEXT("command.openWindow"))))
        return true;
    struct slice_slice_pair row;
    if (!slice_split_once(key, TEXT("."), &row.first, &row.second))
        return false;
    if (!slice_equal(key, VISIBILITY_KEY) && controls.some
        && core_plan_links_controls_support(self, row, controls.value))
        return true;
    const struct source_links *data = self->data;
    if (!data)
        return false;
    bool facts = data->host_facts != nullptr;
    bool resource_or_completion = slice_in(row.first, "resource", "completion");
    bool send_or_completion = slice_in(row.first, "send", "completion");
    struct slice word = row.second;
    if (resource_or_completion && slice_is(word, "exactViewport"))
        return data->viewport != nullptr;
    if (resource_or_completion && slice_in(word, "exactGeometry", "exactNativeChain"))
        return data->geometry != nullptr;
    if (resource_or_completion && slice_is(word, "exactSurface"))
        return facts || data->terminal_surface != nullptr;
    if (resource_or_completion
        && slice_in(word, "exactTime", "exactDelivery", "exactActivities", "exactPage"))
        return facts;
    if (send_or_completion && slice_in(word, "startActivity", "updateActivity", "endActivity"))
        return facts;
    if ((resource_or_completion && slice_is(word, "exactAccount"))
        || (send_or_completion && slice_in(word, "exactSignIn", "exactSignOut")))
        return data->accounts || data->public_account;
    return false;
}

// rows.rs:115-130
struct sources sources_new(const struct plan *p) {
    struct slice_slice_map kinds = {};
    EACH (f, p->fetches)
        slice_slice_map_put(&kinds, plan_str(p, p->sources.at[f->source].name), TEXT("fetches"));
    EACH (m, p->modules) {
        // App providers use the ordinary request/reply carrier. Their
        // package row still excludes them from the JavaScript directory.
        if (!m->live && slice_starts(plan_str(p, m->package), TEXT("local/")))
            continue;
        struct slice kind = m->live ? TEXT("modules.live") : TEXT("modules");
        slice_slice_map_put(&kinds, plan_str(p, p->sources.at[m->source].name), kind);
    }
    return (struct sources){kinds};
}

// rows.rs:132-138
struct slice sources_kind(const struct sources *self, struct slice source) {
    if (sources_host_owned_source(source))
        return source;
    struct slice *kind = slice_slice_map_get(self->value, source);
    return kind ? *kind : TEXT("sources");
}
