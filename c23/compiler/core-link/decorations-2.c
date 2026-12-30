// engine/core-link/src/decorations.rs
#include "core-link.h"

// decorations.rs:9-14
bool decorations_check_decorations(const struct plan *plan, enum admission_host host, struct slice *error) {
    struct slice fields = {};
    if (core_plan_field_decorations(plan) && !decorations_field(plan, host, &fields, error))
        return false;
    return true;
}

#if STYLE_DECORATION_TABLES
static bool decorations_table_decode(void *context, struct style_table *out, struct slice *error) {
    return style_table_decode(*(const struct slice *)context, out, error);
}

// Whether a mode of the theme changes the token `name`.
static bool decorations_varies(const struct plan *plan, struct slice name) {
    EACH (row, plan->theme)
        if (row->slices.len != 0 && slice_equal(plan_str(plan, row->name), name))
            return true;
    return false;
}
#endif

// decorations.rs:73-85
bool decorations_decode(const struct plan *plan, struct slice kind, struct slice table,
                        struct style_table *out, struct slice *error) {
#if STYLE_DECORATION_TABLES
    struct style_table_slice_result_slice_list_pair decoded =
        theme_recorded_style_table_slice_result(decorations_table_decode, &table);
    EACH (name, decoded.second)
        if (decorations_varies(plan, *name)) {
            *error =
                format("A mode changes `{}`, and a native `{}` keeps one colour. Use a token without `when` "
                       "lines.",
                       *name, kind);
            return false;
        }
    if (!decoded.first.ok) {
        *error = format("{}s: {}", kind, decoded.first.error);
        return false;
    }
    *out = decoded.first.value;
    return true;
#else
    (void)plan;
    struct json root;
    if (!json_parse(table, &root, error)) {
        *error = format("{}s: {}", kind, *error);
        return false;
    }
    if (root.kind != JSON_OBJECT || root.object.count) {
        *error = format("Enable decoration styles to read the {} table.", kind);
        return false;
    }
    *out = (struct style_table){};
    return true;
#endif
}

// The binding of a node that sets one property.
static struct bindings_row_option decorations_prop(const struct plan *plan, const struct nodes_row *node,
                                                   enum generated_prop_id id) {
    struct bindings_row_list bindings = sites_node_bindings(plan, node);
    EACH (b, bindings)
        if (bindings_row_is_prop(*b, id))
            return (struct bindings_row_option){true, *b};
    return (struct bindings_row_option){};
}

// The decoration tables of the fields, in name order.
static bool decorations_field_tables(const struct plan *plan, enum admission_host host,
                                     struct slice_set *tables, struct slice *error) {
    EACH (node, plan->nodes) {
        if (!decorations_prop(plan, node, GENERATED_PROP_ID_DECORATIONS).some)
            continue;
        if (!decorations_prop(plan, node, GENERATED_PROP_ID_VALUE).some
            || !sites_handles(plan, node, EVENT_KIND_INPUT)) {
            *error = TEXT("Use `decorations` on a field with `value` and an `input` handler.");
            return false;
        }
        struct slice_option tag = {};
        struct bindings_row_option semantic = decorations_prop(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG);
        if (semantic.some)
            tag = bindings_row_direct_text(semantic.value, plan);
        bool area = tag.some && slice_is(tag.value, "textarea");
        if (host == ADMISSION_HOST_UI_KIT && !area) {
            *error = TEXT(
                "iOS paints `decorations` in a plain `textarea`, not in an `input`. Use a `textarea` or omit "
                "`decorations`.");
            return false;
        }
        struct slice_option table_name = {};
        struct bindings_row_option styles = decorations_prop(plan, node, GENERATED_PROP_ID_DECORATION_STYLES);
        if (styles.some)
            table_name = bindings_row_direct_text(styles.value, plan);
        if (!table_name.some) {
            *error = TEXT("Recompile the field to include its decorations table.");
            return false;
        }
        slice_set_add(tables, table_name.value);
    }
    return true;
}

// The rows of every decoration of the tables, as the text of a match.
static bool decorations_field_rows(const struct plan *plan, struct slice_set tables, struct slice *out,
                                   struct slice *error) {
    struct builder rows = {};
    EACH (table, tables) {
        struct style_table styles = {};
        if (!decorations_decode(plan, TEXT("decoration"), *table, &styles, error))
            return false;
        EACH (entry, styles.value) {
            struct u32_x5 paint = {};
            if (!decorations_paint(plan, entry->key, &entry->value, &paint, error))
                return false;
            put_format(&rows, "({:?}, {:?}) => Some([{}, {}, {}, {}, {}]),\n", *table, entry->key, paint.at[0],
                       paint.at[1], paint.at[2], paint.at[3], paint.at[4]);
        }
    }
    *out = format("decoration: |_, table, name| match (table, name) {{ {} _ => None }}, ", built(&rows));
    return true;
}

// decorations.rs:88-121
bool decorations_field(const struct plan *plan, enum admission_host host, struct slice *out,
                       struct slice *error) {
    struct slice_set tables = {};
    if (!decorations_field_tables(plan, host, &tables, error))
        return false;
    struct declaration_scope profiles = style_bind_profiles(plan);
    struct theme_scope theme = theme_batch_bind(plan);
    bool ok = decorations_field_rows(plan, tables, out, error);
    theme_scope_drop(&theme);
    declaration_scope_drop(&profiles);
    return ok;
}
