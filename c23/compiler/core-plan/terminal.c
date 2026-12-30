// engine/core-plan/src/terminal.rs
#include "core-plan.h"

static struct support_lower_option terminal_lower_style(struct style_prop_id style) {
    return (struct support_lower_option){true, {.kind = SUPPORT_LOWER_STYLE, .style = style}};
}

static struct support_lower_option terminal_lower_metadata(void) {
    return (struct support_lower_option){true, {.kind = SUPPORT_LOWER_METADATA}};
}

// terminal.rs:13-15
struct support_lower_option terminal_style(struct slice key) {
    struct slice name;
    if (!slice_strip_prefix(key, TEXT("style."), &name))
        return (struct support_lower_option){};
    return terminal_style_name(name);
}

// terminal.rs:17-26
struct support_lower_option terminal_style_name(struct slice name) {
    if (slice_is(name, "white_space"))
        return terminal_lower_style(STYLE_PROP_ID_WHITE_SPACE);
    if (slice_is(name, "text_overflow"))
        return terminal_lower_style(STYLE_PROP_ID_TEXT_OVERFLOW);
    if (slice_is(name, "text_decoration_line"))
        return terminal_lower_style(STYLE_PROP_ID_TEXT_DECORATION_LINE);
    if (slice_is(name, "opacity"))
        return terminal_lower_style(STYLE_PROP_ID_OPACITY);
    if (slice_is(name, "overflow_wrap"))
        return terminal_lower_metadata();
    return (struct support_lower_option){};
}

// terminal.rs:29-41
struct support_lower_option terminal_lookup(struct slice key) {
    struct support_lower_option style = terminal_style(key);
    if (style.some)
        return style;
    if (slice_in(key, "command.openURL", "command.scrollIntoView", "command.scrollBy",
                 "layout.image-paint-order", "layout.positioned-paint-order", "value.prop.href"))
        return terminal_lower_metadata();
    if (slice_is(key, "node.Image"))
        return (struct support_lower_option){true,
                                             {.kind = SUPPORT_LOWER_NODE, .node = LAYOUT_KIND_CONTAINER}};
    if (slice_is(key, "prop.imageSource"))
        return (struct support_lower_option){
            true,
            {.kind = SUPPORT_LOWER_PROPERTY,
             .property = {PROPERTIES_FIELD_STRING, .string = STRING_PROPERTY_IMAGE_SOURCE}}};
    return (struct support_lower_option){};
}

// terminal.rs:44-60
bool terminal_surface_fields_ok(
    const struct plan *p, const struct resources_row *r,
    struct plan_value_option (*project)(const struct plan *, uint32_t,
                                        const struct core_data_terminal_surface_sample *)) {
    if (r->args.len != 1 || r->each.len != 0 || !project)
        return false;
    struct core_data_terminal_surface_sample sample = core_data_terminal_surface_sample_default();
    return project(p, r->ty, &sample).some;
}
