// engine/core-engine/src/tab_bar.rs
#include "core-engine.h"

#if EXACT_NATIVE
static struct slice_slice_slice_bool_tuple tab_bar_extract_tab_parts(uint32_t tab_node,
                                                                     const struct reader_projection *reader,
                                                                     const struct node_numbers *numbers,
                                                                     struct u32_size_map item_index,
                                                                     const struct scene_tables *tables
#if EXACT_TAB_IMAGES
                                                                     ,
                                                                     struct u32_option *image
#endif
);
static struct slice_option tab_bar_first_descendant_text(uint32_t root,
                                                         const struct reader_projection *reader,
                                                         const struct node_numbers *numbers,
                                                         struct u32_size_map item_index,
                                                         const struct scene_tables *tables);
#endif

#if EXACT_NATIVE
// Whether a list of words separated by ASCII whitespace has `word`, ignoring ASCII case.
static bool has_word(struct slice words, struct slice word) {
    EACH (w, slice_split_ascii_whitespace(words)) {
        if (slice_equal_ignore_case(*w, word))
            return true;
    }
    return false;
}

static bool is_search_word(void *context, struct slice words) {
    (void)context;
    return has_word(words, TEXT("search"));
}

static bool is_tab_accessory(void *context, struct slice word) {
    (void)context;
    return slice_is(word, "tab-accessory");
}

#if EXACT_TAB_IMAGES
static bool is_only_if_cached(void *context, struct slice word) {
    (void)context;
    return slice_equal_ignore_case(word, TEXT("only-if-cached"));
}
#endif

// The value of column `key` in a carried set, or null.
static const struct columns_value *carried_value(struct set *carried, enum generated_prop_id key) {
    return carried ? carried->get(carried->self, key) : nullptr;
}

// Whether column `key` is text whose words pass `test`.
static bool carried_words(struct set *carried, enum generated_prop_id key,
                          bool (*test)(void *context, struct slice words)) {
    const struct columns_value *value = carried_value(carried, key);
    return value && value->kind == COLUMNS_VALUE_STR
           && scene_delta_text_with_str_bool(&value->str, test, nullptr);
}

// Whether column `key` is the boolean `true`.
static bool carried_true(struct set *carried, enum generated_prop_id key) {
    const struct columns_value *value = carried_value(carried, key);
    return value && value->kind == COLUMNS_VALUE_BOOL && value->bool_;
}

// The row of a node, or nothing when the node has no slot or row.
static struct text_node_option node_row(const struct reader_projection *reader,
                                        const struct node_numbers *numbers, uint32_t node) {
    struct slot_id_option slot = node_numbers_resolve(numbers, reader, node);
    return slot.some ? reader_projection_get(reader, slot.value) : (struct text_node_option){};
}

// Whether a row is laid out with `display: none`.
static bool row_hidden(struct text_node_option row) {
    return row.some && row.value.layout.some && row.value.layout.value.display == VALUE_DISPLAY_NONE;
}

// Whether a node has a shown row whose toolbar placement is `tab-accessory`.
static bool is_accessory(const struct reader_projection *reader, const struct node_numbers *numbers,
                         uint32_t node) {
    struct text_node_option row = node_row(reader, numbers, node);
    if (!row.some || row_hidden(row))
        return false;
    struct set *carried = properties_properties_carried(&row.value.properties);
    return carried_words(carried, GENERATED_PROP_ID_TOOLBAR_PLACEMENT, is_tab_accessory);
}
#endif

#if EXACT_NATIVE
// tab_bar.rs:394-401
struct slice tab_bar_encode_tab_spec(struct slice title, struct slice symbol, struct slice badge) {
    return format("{}:{}{}:{}{}:{}", title.length, title, symbol.length, symbol, badge.length, badge);
}
#endif

#if EXACT_NATIVE
// tab_bar.rs:419-481
struct tab_spec_list_option tab_bar_collect_tabs(struct u32_list children, bool inert,
                                                 const struct reader_projection *reader,
                                                 const struct node_numbers *numbers,
                                                 struct u32_size_map item_index,
                                                 const struct scene_tables *tables
#if EXACT_TAB_IMAGES
                                                 ,
                                                 bool photos
#endif
) {
    struct tab_spec_list out = {};
    EACH (cid, children) {
        struct text_node_option row = node_row(reader, numbers, *cid);
        if (!row.some)
            return (struct tab_spec_list_option){};
        if (row_hidden(row))
            continue;
        struct slice_option role = {};
        struct core_fault fault = {};
        if (!properties_properties_owned(&row.value.properties, STRING_PROPERTY_ROLE_TOKENS, &role, &fault))
            role = (struct slice_option){};
        if (!role.some || !has_word(role.value, TEXT("tab")))
            return (struct tab_spec_list_option){};
        struct set *carried = properties_properties_carried(&row.value.properties);
        bool selected = carried_true(carried, GENERATED_PROP_ID_ACCESSIBILITY_SELECTED);
        bool disabled = carried_true(carried, GENERATED_PROP_ID_DISABLED);
        bool is_search = carried_words(carried, GENERATED_PROP_ID_REL, is_search_word);
#if EXACT_TAB_IMAGES
        struct u32_option image = {};
#endif
        struct slice_slice_slice_bool_tuple parts =
            tab_bar_extract_tab_parts(*cid, reader, numbers, item_index, tables
#if EXACT_TAB_IMAGES
                                      ,
                                      photos ? &image : nullptr
#endif
            );
        // The inert flag of the item is read only when the parent is not inert already.
        bool item_inert = inert;
        if (!item_inert) {
            size_t *index = u32_size_map_get(item_index, *cid);
            if (!index)
                return (struct tab_spec_list_option){};
            item_inert = (tables->items.at[*index].node.flags & AUTHOREDINERT) != 0;
        }
        struct tab_spec spec = {
            .node = *cid,
            .title = parts.first,
            .symbol = parts.second,
            .badge = parts.third,
            .selected = selected,
            .disabled = disabled,
            .is_search = is_search,
            .untitled = parts.fourth,
            .inert = item_inert,
#if EXACT_TAB_IMAGES
            .image = image,
#endif
        };
        PUSH(&out, spec);
    }
    return (struct tab_spec_list_option){true, out};
}

// tab_bar.rs:483-559
static struct slice_slice_slice_bool_tuple tab_bar_extract_tab_parts(uint32_t tab_node,
                                                                     const struct reader_projection *reader,
                                                                     const struct node_numbers *numbers,
                                                                     struct u32_size_map item_index,
                                                                     const struct scene_tables *tables
#if EXACT_TAB_IMAGES
                                                                     ,
                                                                     struct u32_option *image
#endif
) {
    struct slice title = {}, symbol = {}, badge = {};
    size_t *tab_index = u32_size_map_get(item_index, tab_node);
    if (tab_index) {
        EACH (cid, tables->items.at[*tab_index].children) {
            size_t *child_index = u32_size_map_get(item_index, *cid);
            if (!child_index)
                continue;
            const struct scene_item *child_item = &tables->items.at[*child_index];
            struct text_node_option crow = node_row(reader, numbers, *cid);
            if (crow.some) {
                if (row_hidden(crow))
                    continue;
                struct slice_option src = {};
                struct core_fault fault = {};
                if (!properties_properties_owned(&crow.value.properties, STRING_PROPERTY_IMAGE_SOURCE, &src,
                                                 &fault))
                    src = (struct slice_option){};
                if (src.some) {
                    if (!symbol.length) {
                        struct slice rest = {};
                        if (slice_strip_prefix(src.value, TEXT("symbol:"), &rest))
                            symbol = symbols_apple_symbol_name(rest);
                        else if (native_tables_bundled_tab_icon(src.value))
                            symbol = src.value;
#if EXACT_TAB_IMAGES
                        if (image) {
                            struct set *carried = properties_properties_carried(&crow.value.properties);
                            bool cache_only =
                                carried_words(carried, GENERATED_PROP_ID_LOADING, is_only_if_cached);
                            if (!cache_only && native_tables_remote_tab_icon(src.value)) {
                                *image = (struct u32_option){true, *cid};
                                symbol = src.value;
                            }
                        }
#endif
                    }
                    continue;
                }
            }
            struct scene_text_slice_pair *text = u64_scene_text_slice_pair_map_get(tables->sides.texts, *cid);
            if (text) {
                struct slice trimmed = slice_trim(text->second);
                if (trimmed.length && !title.length)
                    title = trimmed;
                continue;
            }
            if (child_item->children.count && !badge.length) {
                struct slice_option found =
                    tab_bar_first_descendant_text(*cid, reader, numbers, item_index, tables);
                if (found.some)
                    badge = found.value;
            }
        }
    }
    // Record whether the tab has visible text before falling back to its accessible name.
    bool untitled = !title.length;
    if (untitled) {
        struct scene_label_slice_pair *label =
            u64_scene_label_slice_pair_map_get(tables->sides.labels, tab_node);
        if (label)
            title = slice_trim(label->second);
    }
    return (struct slice_slice_slice_bool_tuple){title, symbol, badge, untitled};
}
#endif

#if EXACT_NATIVE
// tab_bar.rs:561-588
static struct slice_option tab_bar_first_descendant_text(uint32_t root,
                                                         const struct reader_projection *reader,
                                                         const struct node_numbers *numbers,
                                                         struct u32_size_map item_index,
                                                         const struct scene_tables *tables) {
    struct u32_list stack = {};
    PUSH(&stack, root);
    uint32_t *top;
    while ((top = POP(&stack))) {
        uint32_t id = *top;
        if (row_hidden(node_row(reader, numbers, id)))
            continue;
        struct scene_text_slice_pair *text = u64_scene_text_slice_pair_map_get(tables->sides.texts, id);
        if (text) {
            struct slice trimmed = slice_trim(text->second);
            if (trimmed.length)
                return (struct slice_option){true, trimmed};
        }
        size_t *index = u32_size_map_get(item_index, id);
        if (index)
            EACH_BACK (child, tables->items.at[*index].children)
                PUSH(&stack, *child);
    }
    return (struct slice_option){};
}

// tab_bar.rs:590-651
uint32_t tab_bar_find_accessory(struct u32_option tablist_parent, bool tablist_ancestor_hidden,
                                struct u32_set route_nodes, const struct reader_projection *reader,
                                const struct node_numbers *numbers, struct u32_size_map item_index,
                                const struct scene_tables *tables) {
    if (!tablist_ancestor_hidden && tablist_parent.some) {
        size_t *parent_index = u32_size_map_get(item_index, tablist_parent.value);
        if (parent_index) {
            EACH (sib, tables->items.at[*parent_index].children) {
                if (is_accessory(reader, numbers, *sib))
                    return *sib;
            }
        }
    }
    struct u32_list stack = {};
    EACH_BACK (root, tables->roots)
        PUSH(&stack, *root);
    uint32_t *top;
    while ((top = POP(&stack))) {
        uint32_t node = *top;
        if (u32_set_has(route_nodes, node) || row_hidden(node_row(reader, numbers, node)))
            continue;
        if (is_accessory(reader, numbers, node))
            return node;
        size_t *index = u32_size_map_get(item_index, node);
        if (index)
            EACH_BACK (child, tables->items.at[*index].children)
                PUSH(&stack, *child);
    }
    return 0;
}
#endif
