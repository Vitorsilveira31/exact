// web/src/decorations.rs, LLP 1114.007
#include "decorations.h"
#include "action-body.h"
#include "emit-expr.h"
#include "live-styles.h"
#include "../core-link/theme-batch.h"

struct web_decorations {
    struct slice_u32_map tables;
    struct builder paints;
};

struct layers {
    struct web_page *page;
    struct slice_set *rules;
    struct builder *paints;
};

static void layer(struct layers *layers, char key, struct slice declaration) {
    struct u8_x32 digest = sha256(declaration);
    struct slice name = hex_text(digest.at, 4);
    struct slice rule = format("::highlight(exact-{}){{{}}}", name, declaration);
    if (slice_set_add(layers->rules, rule))
        put(&layers->page->look_css, rule);
    put_byte(layers->paints, key);
    put_format(layers->paints, ":'{}',", name);
}

static void color_layer(struct layers *layers, char key, struct slice property, struct color_value value) {
    struct builder css = {};
    put(&css, property);
    web_paint_color(layers->page, &css, value);
    layer(layers, key, built(&css));
}

static bool paints(struct layers *layers, struct slice table, struct slice *error) {
    struct style_table styles = {};
    if (!style_table_decode(table, &styles, error)) {
        *error = format("decorations: {}", *error);
        return false;
    }
    EACH (entry, styles.value) {
        struct slice name = entry->key;
        const struct style_props *style = &entry->value;
        const struct ordinary_rows *rows = style_props_deref(style);
        if (text_shadow_shadow(&rows->text_shadow)) {
            *error = format("A field cannot draw the `text-shadow` of its `decorations`. "
                            "Remove it from `decoration {}`.", name);
            return false;
        }
        TRY(web_emit_value(plan_value_str(name), layers->paints, error));
        put(layers->paints, TEXT(":{"));
        bool ink = style_mask_has(style->mask, GENERATED_STYLE_ID_TEXT_COLOR);
        if (ink)
            color_layer(layers, 'c', TEXT("color:"), rows->text_color);
        if (style_mask_has(style->mask, GENERATED_STYLE_ID_BACKGROUND_COLOR)) {
            if (!rows->background_color.some && !ink) {
                *error = format("`background-color=\"currentcolor\"` needs an explicit `color` on `decoration {}`. "
                                "Use a literal colour or a `light-dark` pair.", name);
                return false;
            }
            color_layer(layers, 'b', TEXT("background-color:"),
                        rows->background_color.some ? rows->background_color.value : rows->text_color);
        }
        if (rows->text_decoration_line & TEXT_DECORATION_LINE_UNDERLINE)
            layer(layers, 'u', TEXT("text-decoration-line:underline"));
        if (rows->text_decoration_line & TEXT_DECORATION_LINE_LINE_THROUGH)
            layer(layers, 's', TEXT("text-decoration-line:line-through"));
        put(layers->paints, TEXT("},"));
    }
    return true;
}

static struct slice field_table(const struct plan *plan, const struct nodes_row *row) {
    struct slice_option table = sites_literal_text(plan, row, GENERATED_PROP_ID_DECORATION_STYLES);
    return table.some ? table.value : TEXT("{}");
}

bool web_decoration_rules(struct web_projection *context, const struct nodes_row *row,
                          struct slice_set *rules, struct slice *error) {
    const struct plan *plan = context->plan;
    bool value = false;
    EACH (binding, sites_node_bindings(plan, row))
        value |= bindings_row_is_prop(*binding, GENERATED_PROP_ID_VALUE);
    if (!value || !sites_handles(plan, row, EVENT_KIND_INPUT)) {
        *error = TEXT("Use `decorations` on a field with `value` and an `input` handler.");
        return false;
    }
    if (!context->page.decorations)
        context->page.decorations = allocate(sizeof *context->page.decorations);
    struct web_decorations *d = context->page.decorations;
    struct slice table = field_table(plan, row);
    if (slice_u32_map_get(d->tables, table))
        return true;
    uint32_t index = d->tables.count;
    slice_u32_map_put(&d->tables, table, index);
    put_format(&d->paints, "const $paints{}={{", index);
    struct layers layers = {&context->page, rules, &d->paints};
    struct declaration_scope profiles = style_bind_profiles(plan);
    struct theme_scope theme = theme_batch_bind(plan);
    struct roles *saved = BOUND;
    BOUND = &context->roles;
    bool ok = paints(&layers, table, error);
    BOUND = saved;
    theme_scope_drop(&theme);
    declaration_scope_drop(&profiles);
    put(&d->paints, TEXT("};"));
    return ok;
}

// cli/src/ops/check_admit.rs and engine/core-link/src/android_admission.rs
bool check_field_decorations(struct plan *plan, struct slice target, struct slice *error) {
    if (!core_plan_field_decorations(plan))
        return true;
    if (slice_is(target, "android"))
        return decorations_check_decorations(plan, ADMISSION_HOST_ANDROID_CANVAS, error);
    if (slice_is(target, "ios"))
        return decorations_check_decorations(plan, ADMISSION_HOST_UI_KIT, error);
    if (slice_in(target, "macos", "linux", "windows")) {
        *error = TEXT("Omit `decorations` to keep the plain editable text on this host. The web and Android "
                      "paint them in a `textarea` and an `input`, and a standalone iOS app in a `textarea`.");
        return false;
    }
    if (slice_is(target, "web")) {
        struct web_projection context = {.plan = plan};
        struct slice_set rules = {};
        EACH (row, plan->nodes)
            EACH (binding, sites_node_bindings(plan, row))
                if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_DECORATIONS))
                    TRY(web_decoration_rules(&context, row, &rules, error));
    }
    return true;
}

bool web_decoration_binding(struct web_projection *context, const struct nodes_row *row, uint32_t node,
                            const struct bindings_row *binding, struct slice *error) {
    struct web_actions *live = context->actions;
    struct web_decorations *d = context->page.decorations;
    const uint32_t *index = d ? slice_u32_map_get(d->tables, field_table(context->plan, row)) : nullptr;
    if (!index) {
        *error = TEXT("Missing decoration rules for a text field");
        return false;
    }
    web_action_depends(context, binding->expr, true);
    put_format(&live->values, "const $ranges{}=", node);
    if (live->guard.length)
        put_format(&live->values, "{}?", live->guard);
    TRY(web_emit_expr(context, binding->expr, &live->values, error));
    put(&live->values, live->guard.length ? TEXT(":null;") : TEXT(";"));
    // A replacement during the turn moves ranges relative to the newly published text.
    if (live->guard.length)
        put_format(&live->updates, "if({})", live->guard);
    put_format(&live->updates, "syncDecorations(n{},{{decorations:$ranges{},paints:$paints{}}});",
               node, node, *index);
    return true;
}

void web_decoration_runtime(const struct web_page *page, struct builder *out) {
    if (!page->decorations)
        return;
    static const char script[] = {
#embed "../../../web/src/decorations.js"
    };
    put(out, built(&page->decorations->paints));
    put(out, (struct slice){script, sizeof script});
}
