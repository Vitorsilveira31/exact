// web/src/native_caption.rs
#include "styles-caption.h"
#include "../core-regions/core-regions.h"

static const struct bindings_row *style(const struct plan *plan, const struct nodes_row *node,
                                        enum generated_style_id id) {
    EACH (binding, sites_node_bindings(plan, node))
        if (bindings_row_is_style(*binding, id))
            return binding;
    return nullptr;
}

static struct slice keyword(const struct plan *plan, const struct nodes_row *node, enum generated_style_id id) {
    const struct bindings_row *binding = style(plan, node, id);
    return binding ? native_tables_literal_string(plan, binding->expr).value : (struct slice){};
}

static bool sized(const struct plan *plan, const struct nodes_row *node) {
    const enum generated_style_id sizes[] = {
        GENERATED_STYLE_ID_WIDTH, GENERATED_STYLE_ID_MIN_WIDTH, GENERATED_STYLE_ID_HEIGHT,
        GENERATED_STYLE_ID_MIN_HEIGHT, GENERATED_STYLE_ID_ASPECT_RATIO, GENERATED_STYLE_ID_FLEX_GROW,
        GENERATED_STYLE_ID_FLEX_BASIS
    };
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; i++)
        if (style(plan, node, sizes[i]))
            return true;
    return ((style(plan, node, GENERATED_STYLE_ID_LEFT) || style(plan, node, GENERATED_STYLE_ID_INSET_INLINE_START))
            && (style(plan, node, GENERATED_STYLE_ID_RIGHT) || style(plan, node, GENERATED_STYLE_ID_INSET_INLINE_END)))
           || (style(plan, node, GENERATED_STYLE_ID_TOP) && style(plan, node, GENERATED_STYLE_ID_BOTTOM));
}

static bool stretches(const struct web_projection *context, uint32_t id, const struct nodes_row *button) {
    const struct plan *plan = context->plan;
    const struct nodes_row *parent = &plan->nodes.at[id];
    if (!style(plan, parent, GENERATED_STYLE_ID_DISPLAY))
        return false;
    struct slice display = keyword(plan, parent, GENERATED_STYLE_ID_DISPLAY);
    if (!display.length || slice_in(display, "grid", "inline-grid"))
        return true;
    if (!slice_in(display, "flex", "inline-flex"))
        return false;
    struct slice self = keyword(plan, button, GENERATED_STYLE_ID_ALIGN_SELF);
    struct slice items = keyword(plan, parent, GENERATED_STYLE_ID_ALIGN_ITEMS);
    bool stretch = slice_is(self, "stretch") || (!self.length && style(plan, button, GENERATED_STYLE_ID_ALIGN_SELF));
    if (!stretch && (!slice_in(self, "", "auto", "normal") || !slice_in(items, "", "auto", "normal", "stretch")))
        return false;
    struct slice direction = keyword(plan, parent, GENERATED_STYLE_ID_FLEX_DIRECTION);
    if (slice_in(direction, "column", "column-reverse")
        || (!direction.length && style(plan, parent, GENERATED_STYLE_ID_FLEX_DIRECTION)))
        return true;
    // A row can stretch a button to the height of a taller neighbour.
    struct schedule_group group = {.kind = SCHEDULE_GROUP_NODE, .node = id};
    EACH (entry, topology_children(context->tree, group)) {
        struct schedule_site site = packed_site_unpack(*entry);
        if (site.kind != SCHEDULE_SITE_NODE)
            return true;
        uint8_t kind = plan->nodes.at[site.node].node_type;
        if (kind != GENERATED_NODE_TYPE_TEXT && kind != GENERATED_NODE_TYPE_TEXT_INPUT
            && kind != GENERATED_NODE_TYPE_CONTROL)
            return true;
    }
    return false;
}

struct room {
    bool roomy, blocked;
    struct u32_list arms;
};

static void around(const struct web_projection *context, const struct nodes_row *button, struct room *room,
                   struct u32_option parent, struct u32_option arm) {
    if (parent.some) {
        struct slice display = keyword(context->plan, &context->plan->nodes.at[parent.value], GENERATED_STYLE_ID_DISPLAY);
        room->blocked &= slice_ends(display, TEXT("flex")) || slice_ends(display, TEXT("grid"));
        room->roomy |= stretches(context, parent.value, button);
    } else if (arm.some) {
        PUSH(&room->arms, arm.value);
    } else {
        room->blocked = false;
        room->roomy = true;
    }
}

struct slice web_caption_side(struct web_caption caption) {
    if (caption.kind == WEB_CAPTION_ROW)
        return TEXT("justify-content");
    if (caption.kind == WEB_CAPTION_COLUMN)
        return TEXT("align-items");
    return (struct slice){};
}

static struct slice across(struct web_caption caption, struct slice value) {
    if (!slice_in(value, "left", "right", "start", "end", "center"))
        return (struct slice){};
    if (caption.kind == WEB_CAPTION_COLUMN && slice_in(value, "left", "right"))
        return slice_is(value, "left") ? TEXT("start") : TEXT("end");
    return value;
}

struct web_caption web_button_caption(const struct web_projection *context, const struct nodes_row *node) {
    const struct plan *plan = context->plan;
    if (node->node_type != GENERATED_NODE_TYPE_CONTROL
        || !slice_is(sites_literal_text(plan, node, GENERATED_PROP_ID_TYPE).value, "button"))
        return (struct web_caption){};
    uint32_t id = (uint32_t)(node - plan->nodes.at);
    struct schedule_group group = {.kind = SCHEDULE_GROUP_NODE, .node = id};
    size_t texts = 0;
    bool symbol = false;
    EACH (entry, topology_children(context->tree, group)) {
        struct schedule_site site = packed_site_unpack(*entry);
        if (site.kind != SCHEDULE_SITE_NODE || plan->nodes.at[site.node].node_type != GENERATED_NODE_TYPE_TEXT)
            symbol = true;
        else
            texts++;
    }
    struct slice direction = keyword(plan, node, GENERATED_STYLE_ID_FLEX_DIRECTION);
    bool column = style(plan, node, GENERATED_STYLE_ID_FLEX_DIRECTION) && !slice_is(direction, "row");
    struct room room = {.roomy = sized(plan, node) || (column && symbol), .blocked = true};
    around(context, node, &room, node->parent, node->arm);
    // A shared component may place the same button in several different boxes.
    struct u32_set seen = {};
    while (room.arms.count) {
        uint32_t arm = room.arms.at[--room.arms.count];
        if (!u32_set_add(&seen, arm))
            continue;
        const struct regions_row *region = &plan->regions.at[plan_arm(plan, arm)->region];
        if (region->parent.some || region->arm.some) {
            around(context, node, &room, region->parent, region->arm);
            continue;
        }
        bool found = false;
        EACH (use, plan->component_uses) {
            if (plan_component_def(plan, use->def)->arm == arm) {
                found = true;
                around(context, node, &room, use->parent, use->arm);
            }
        }
        if (!found)
            around(context, node, &room, (struct u32_option){}, (struct u32_option){});
    }
    if (!room.roomy)
        return (struct web_caption){};
    if (texts == 1 && !symbol) {
        bool native = room.blocked && slice_is(keyword(plan, node, GENERATED_STYLE_ID_DISPLAY), "flex");
        return (struct web_caption){.kind = native ? WEB_CAPTION_NATIVE : WEB_CAPTION_TEXT};
    }
    struct web_caption caption = {.kind = column ? WEB_CAPTION_COLUMN : WEB_CAPTION_ROW};
    if (column && !direction.length)
        caption.kind = WEB_CAPTION_TURNING;
    caption.aligned = across(caption, keyword(plan, node, GENERATED_STYLE_ID_TEXT_ALIGN)).length != 0;
    return caption;
}

struct slice web_caption_place(struct web_caption caption, enum generated_style_id id, struct slice text,
                               struct builder *extra) {
    if (caption.kind == WEB_CAPTION_NONE)
        return text;
    if (caption.kind == WEB_CAPTION_NATIVE || caption.kind == WEB_CAPTION_TEXT) {
        bool flex = id == GENERATED_STYLE_ID_DISPLAY && slice_is(text, "flex");
        if (caption.kind == WEB_CAPTION_NATIVE
            && (flex || (id == GENERATED_STYLE_ID_BOX_SIZING && slice_is(text, "border-box"))
                || (id == GENERATED_STYLE_ID_APPEARANCE && slice_is(text, "auto"))))
            return (struct slice){};
        return flex ? TEXT("block") : text;
    }
    if (id == GENERATED_STYLE_ID_DISPLAY) {
        if (!caption.aligned || caption.kind != WEB_CAPTION_ROW)
            put(extra, TEXT("justify-content:center;"));
        if (!caption.aligned || caption.kind != WEB_CAPTION_COLUMN)
            put(extra, TEXT("align-items:center;"));
    } else if (id == GENERATED_STYLE_ID_TEXT_ALIGN) {
        struct slice side = web_caption_side(caption), value = across(caption, text);
        if (side.length && value.length)
            put_format(extra, "{}:{};", side, value);
    }
    return text;
}
