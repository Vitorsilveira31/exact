// The logical strip spans millions of pixels. Keep the native GtkLayout
// the size of its viewport, and place visible children at local coordinates.
// This avoids oversized X11 windows while preserving GTK text and controls.
static GtkWidget *make_widget(int i);
static GtkWidget *layout_widget(int i, GtkWidget *w);

static bool record_viewport(int i) {
#ifdef EX_TEXT_FRAGMENTS
    if (ex_text_fragments(i)) return false;
#endif
    return ex_list_end(i) != 0;
}

#ifdef EX_TEXT_FRAGMENTS
// A bound row can contribute any number of adjacent labels. Let the
// enclosing column measure each one, including wrapped and empty text,
// instead of treating a row as a single fixed-height list item.
static void update_fragments(GtkWidget *column, int i) {
    GtkWidget *body = g_object_get_data(G_OBJECT(column), "content-column");
    GtkBox *box = GTK_BOX(body ? body : column);
    GList *siblings = gtk_container_get_children(GTK_CONTAINER(box));
    for (GList *p = siblings, *next; p; p = next) {
        next = p->next;
        if (!g_object_get_data(G_OBJECT(p->data), "fragment-label")) continue;
        gtk_widget_destroy(p->data);
        siblings = g_list_delete_link(siblings, p);
    }
    int layer = top_layer();
    int count = ex_visible(i) ? ex_list_count(i) : 0;
    for (int row = 0; row < count; ++row) {
        if (!ex_list_bind(i, row)) continue;
        for (int j = i + 1; j < ex_list_end(i); ++j) {
            if (!ex_visible(j) || ex_parent(j) != i || ex_kind(j) != EX_TEXT) continue;
            GtkWidget *w = make_widget(j);
            GtkWidget *item = layout_widget(j, w);
            g_object_set_data(G_OBJECT(item), "fragment-label", GINT_TO_POINTER(1));
            gtk_box_pack_start(box, item, ex_flex(j) > 0 || ex_absolute(j), TRUE, 0);
            set_id(w, *ex_id(j) ? ex_id(j) : ex_dom_id(j));
            if (ex_token_count() || ex_style_count(j) || *ex_color(j)) apply_theme(w, j);
            gtk_label_set_text(GTK_LABEL(w), ex_text(j));
            modern_update(w, j);
            const char *name = *ex_label(j) ? ex_label(j) : gtk_label_get_text(GTK_LABEL(w));
            if (modern_hidden(j, layer)) name = "";
            atk_object_set_name(gtk_widget_get_accessible(w), name);
            gtk_widget_set_sensitive(w, !ex_disabled(j));
            gtk_widget_show_all(item);
        }
    }
    if (count) ex_list_bind(i, -1);
    // Siblings after the template stay mounted across row replacements.
    for (GList *p = siblings; p; p = p->next) gtk_box_reorder_child(box, p->data, -1);
    g_list_free(siblings);
}
#endif

#if defined(EX_CHAT_HISTORY_HOST) || defined(EX_PLAYER_HOST) || defined(EX_FIELDBOOK_HOST) || defined(EX_FILES_HOST) || defined(EX_SHEET_HOST) || defined(EX_SHOP_HOST)
#define EX_MEASURED_ROWS 1
#endif

typedef struct {
    GtkWidget *port;
    GtkGesture *drag;
    int node, parent_list, parent_row;
    int width, height, first, end, extent, count;
    bool horizontal, lazy, active;
    double offset, drag_origin;
    char *command;
    GHashTable *items;
#ifdef EX_ORIGIN
    int origin_version;
#endif
#ifdef EX_MEASURED_ROWS
    int *prefix, version, measured_width, requested, block, shift;
#endif
    guint pending;
#ifdef EX_MODERN_HOST
    bool within_end;
    guint reach;
#endif
} RecordList;

static GtkWidget *record_port(int i, int parent, int row);
static void initialize_list(RecordList *list);
static void position_items(RecordList *list);
static gboolean reposition(gpointer data);

static void free_record_list(gpointer data) {
    RecordList *list = data;
    if (list->pending) g_source_remove(list->pending);
#ifdef EX_MODERN_HOST
    if (list->reach) g_source_remove(list->reach);
#endif
#ifdef EX_MEASURED_ROWS
    g_free(list->prefix);
#endif
    g_clear_object(&list->drag);
    g_hash_table_unref(list->items);
    g_free(list->command);
    g_free(list);
}

static void style_record(GtkWidget *w, int i) {
    set_id(w, ex_id(i));
    if (ex_style_count(i) || *ex_color(i)) apply_theme(w, i);
    if (GTK_IS_LABEL(w)) {
        gtk_label_set_text(GTK_LABEL(w), ex_text(i));
        gtk_label_set_line_wrap(GTK_LABEL(w), FALSE);
        gtk_label_set_yalign(GTK_LABEL(w), .5);
    }
}

#if defined(EX_SHARED_HOST) || defined(EX_SURFACES_HOST) || defined(EX_LOCAL_CHAT_HOST)
// A bound row belongs to a recycled template. Restore the row's index
// immediately before delivering its action, then release the template.
static void press_record(GtkButton *button, gpointer data) {
    int i = GPOINTER_TO_INT(data);
    int row = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "row"));
    if (!ex_list_bind(i, row)) return;
    bool changed = ex_press(i + 1);
    ex_list_bind(i, -1);
    if (changed) refresh();
}

#ifdef EX_SHARED_HOST
static GtkWidget *shared_row(int i, int row);
#elif defined(EX_LOCAL_CHAT_HOST)
static GtkWidget *row_controls(int i, int row) {
    int root = i + 1;
    GtkWidget *button = gtk_button_new();
    style_record(button, root);
    gtk_widget_set_sensitive(button, !ex_disabled(root));
    atk_object_set_name(gtk_widget_get_accessible(button), ex_label(root));
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, ex_gap(root + 1));
    gtk_container_add(GTK_CONTAINER(button), box);
    for (int j = root + 1; j < ex_list_end(i); ++j) {
        if (!ex_visible(j) || ex_kind(j) != EX_TEXT) continue;
        GtkWidget *label = gtk_label_new(NULL);
        style_record(label, j);
        modern_label(label, j);
        gtk_label_set_xalign(GTK_LABEL(label), 0);
        if (ex_flex(j)) gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
        gtk_box_pack_start(GTK_BOX(box), label, ex_flex(j) > 0, TRUE, 0);
    }
    g_object_set_data(G_OBJECT(button), "row", GINT_TO_POINTER(row));
    g_signal_connect(button, "clicked", G_CALLBACK(press_record), GINT_TO_POINTER(i));
    return button;
}
#else
static GtkWidget *row_controls(int i, int row) {
    int root = i + 1;
    if (!ex_disabled(root)) {
        GtkWidget *button = gtk_button_new();
        set_id(button, ex_id(root));
        gtk_style_context_add_class(gtk_widget_get_style_context(button), "record");
        for (int j = root + 1; j < ex_list_end(i); ++j) {
            if (ex_parent(j) != root || !ex_visible(j) || ex_kind(j) != EX_TEXT) continue;
            GtkWidget *label = gtk_label_new(ex_text(j));
            gtk_label_set_xalign(GTK_LABEL(label), 0);
            gtk_container_add(GTK_CONTAINER(button), label);
            atk_object_set_name(gtk_widget_get_accessible(button), ex_text(j));
            break;
        }
        g_object_set_data(G_OBJECT(button), "row", GINT_TO_POINTER(row));
        g_signal_connect(button, "clicked", G_CALLBACK(press_record), GINT_TO_POINTER(i));
        return button;
    }
    // Groups contain an ordinary scroller and its own nested hierarchy.
    GtkWidget **elements = g_new0(GtkWidget *, ex_list_end(i) - root);
    for (int j = root; j < ex_list_end(i); ++j) {
        if (!ex_visible(j)) continue;
        GtkWidget *w = elements[j - root] = make_widget(j);
        style_record(w, j);
        if (j == root) continue;
        GtkWidget *item = layout_widget(j, w);
        GtkWidget *parent = elements[ex_parent(j) - root];
        gtk_box_pack_start(GTK_BOX(parent), item, ex_flex(j) > 0, TRUE, 0);
    }
    GtkWidget *item = elements[0];
    g_free(elements);
    return item;
}
#endif

#endif

#ifdef EX_MEASURED_ROWS
#include "gtk-conversation-list.h"
#endif

#ifdef EX_ORIGIN
static void activated(GtkWidget *w, gpointer data);

// Match desktop/text.rs::runs and draw_caption. The full value determines
// the hit box and accessible name. Only the painted caption collapses spaces.
static gboolean projected_caption(GtkWidget *label, cairo_t *cr, gpointer data) {
    (void)data;
    const char *title = g_object_get_data(G_OBJECT(label), "projected-title");
    if (!title) return FALSE;
    PangoLayout *layout = pango_layout_copy(gtk_label_get_layout(GTK_LABEL(label)));
    pango_layout_set_text(layout, title, -1);
    int width = gtk_widget_get_allocated_width(label), height = gtk_widget_get_allocated_height(label);
    pango_layout_set_width(layout, width * PANGO_SCALE);
    PangoRectangle logical;
    pango_layout_get_pixel_extents(layout, NULL, &logical);
    gtk_render_layout(gtk_widget_get_style_context(label), cr,
                      floor((width - logical.width) / 2.) - logical.x,
                      floor((height - logical.height) / 2.) - logical.y, layout);
    g_object_unref(layout);
    return TRUE;
}

// The generated template is shared by all rows. Only the clicked button
// knows its node, and its index can change after any collection write.
static void press_projected(GtkWidget *button, gpointer data) {
    int row = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "record-index"));
    if (rendering || !gtk_widget_is_sensitive(button) || !gtk_widget_get_mapped(button)) return;
    if (!ex_list_bind(EX_ORIGIN_LIST, row)) return;
    // A pointer press on a plain row does not leave a keyboard outline.
    if (gtk_get_current_event_device() && gtk_widget_has_focus(button) &&
        gdk_device_get_source(gtk_get_current_event_device()) != GDK_SOURCE_KEYBOARD &&
        !strcmp(property(GPOINTER_TO_INT(data), "appearance"), "none")) {
        GtkWidget *window = gtk_widget_get_toplevel(button);
        if (GTK_IS_WINDOW(window)) gtk_window_set_focus_visible(GTK_WINDOW(window), FALSE);
    }
    bool changed = ex_press(GPOINTER_TO_INT(data));
    ex_list_bind(EX_ORIGIN_LIST, -1);
    if (changed) refresh();
}

// Keep both the native control and its accessible object across changes to
// a record. Rich buttons have a content box, just as in the static tree.
static GtkWidget *projected_record(int list, int row, GtkWidget *item) {
    int root = list + 1, end = ex_list_end(list), layer = top_layer();
    GtkWidget **nodes = item ? g_object_get_data(G_OBJECT(item), "record-nodes")
                             : g_new0(GtkWidget *, end - root);
    for (int i = root; i < end; ++i) {
        GtkWidget *w = nodes[i - root];
        if (!w) {
            nodes[i - root] = w = make_widget(i);
            if (i == root) {
                item = w;
                g_object_set_data_full(G_OBJECT(w), "record-nodes", nodes, g_free);
                g_object_set_data_full(G_OBJECT(w), "record-key", g_strdup(ex_list_key(list, row)), g_free);
                atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_LIST_ITEM);
            } else {
                int parent = ex_parent(i);
                GtkWidget *box = nodes[parent - root];
                if (ex_rich_button(parent)) box = gtk_bin_get_child(GTK_BIN(box));
                gtk_box_pack_start(GTK_BOX(box), layout_widget(i, w), ex_flex(i) > 0, TRUE, 0);
            }
            if (ex_kind(i) == EX_BUTTON) {
                g_signal_handlers_disconnect_by_func(w, G_CALLBACK(activated), GINT_TO_POINTER(i));
                g_signal_connect(w, "clicked", G_CALLBACK(press_projected), GINT_TO_POINTER(i));
                if (!ex_rich_button(i) && !strcmp(property(i, "appearance"), "none") &&
                    !ex_padding_x(i) && !ex_padding(i)) {
                    gtk_widget_set_margin_start(w, 16);
                    gtk_widget_set_margin_end(w, 16);
                }
            }
        }
        set_id(w, *ex_id(i) ? ex_id(i) : ex_dom_id(i));
        if (ex_token_count() || ex_style_count(i) || *ex_color(i)) apply_theme(w, i);
        if (ex_kind(i) == EX_TEXT) gtk_label_set_text(GTK_LABEL(w), ex_text(i));
        if (ex_kind(i) == EX_BUTTON) {
            g_object_set_data(G_OBJECT(w), "record-index", GINT_TO_POINTER(row));
            if (!ex_rich_button(i)) {
                update_button(w, i, ex_text(i));
                // A plain pressable keeps its natural width up to the row edge.
                GtkWidget *label = gtk_bin_get_child(GTK_BIN(w));
                if (GTK_IS_LABEL(label) && !strcmp(property(i, "appearance"), "none")) {
                    if (!g_object_get_data(G_OBJECT(label), "projected-caption")) {
                        gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
                        g_signal_connect(label, "draw", G_CALLBACK(projected_caption), NULL);
                        g_object_set_data(G_OBJECT(label), "projected-caption", GINT_TO_POINTER(1));
                    }
                    const char *space = property(i, "white-space");
                    char *title = NULL;
                    if (strcmp(space, "pre") && strcmp(space, "pre-wrap")) {
                        title = normal_whitespace(ex_text(i), !strcmp(space, "pre-line"));
                        if (!strcmp(title, ex_text(i))) g_clear_pointer(&title, g_free);
                    }
                    g_object_set_data_full(G_OBJECT(label), "projected-title", title, g_free);
                }
            }
        }
        modern_update(w, i);
        char *caption = ex_rich_button(i) && !*ex_label(i) ? button_name(i) : NULL;
        const char *name = *ex_label(i) ? ex_label(i) : caption ? caption : ex_text(i);
        if (modern_hidden(i, layer) || !ex_visible(i)) name = "";
        AtkObject *accessible = gtk_widget_get_accessible(w);
        if (g_strcmp0(atk_object_get_name(accessible), name)) atk_object_set_name(accessible, name);
        g_free(caption);
        gtk_widget_set_sensitive(w, !ex_disabled(i));
        gtk_widget_set_no_show_all(w, !ex_visible(i));
        gtk_widget_set_visible(w, ex_visible(i));
    }
    return item;
}
#endif

// The host copies every value it needs before binding a different row.
// An inner list keeps the index of its owning post to rebind on scroll.
static GtkWidget *make_record(RecordList *list, int row) {
    int i = list->node, root = i + 1;
    if (!ex_list_bind(i, row)) return NULL;
#ifdef EX_ORIGIN
    if (i == EX_ORIGIN_LIST) {
        GtkWidget *item = projected_record(i, row, NULL);
        g_hash_table_insert(list->items, GINT_TO_POINTER(row), g_object_ref_sink(item));
        return item;
    }
#endif
#ifdef EX_MEASURED_ROWS
    if (ex_list_end(i)) {
        GtkWidget *item = conversation_record(i, row);
        if (item) {
            g_object_ref_sink(item);
            g_hash_table_insert(list->items, GINT_TO_POINTER(row), item);
            conversation_measure(list, item, row, list->width);
        }
        return item;
    }
#endif
#if defined(EX_SURFACES_HOST) || defined(EX_SHARED_HOST) || defined(EX_LOCAL_CHAT_HOST)
    if (ex_pressable(root)) {
#ifdef EX_SHARED_HOST
        GtkWidget *item = shared_row(i, row);
#else
        GtkWidget *item = row_controls(i, row);
#endif
        g_object_ref_sink(item);
        g_hash_table_insert(list->items, GINT_TO_POINTER(row), item);
        return item;
    }
#endif
    GtkWidget *item = make_widget(root);
    style_record(item, root);
    atk_object_set_role(gtk_widget_get_accessible(item), ATK_ROLE_LIST_ITEM);
    bool bottom = !strcmp(property(root, "justify-content"), "flex-end");
    for (int j = root + 1; j < ex_list_end(i); ++j) {
        if (ex_parent(j) != root || !ex_visible(j)) continue;
        GtkWidget *child;
        if (ex_list_end(j)) {
            child = record_port(j, i, row);
        } else child = make_widget(j);
        style_record(child, j);
        layout_widget(j, child);
        if (bottom) gtk_box_pack_end(GTK_BOX(item), child, FALSE, TRUE, 0);
        else gtk_box_pack_start(GTK_BOX(item), child, FALSE, TRUE, 0);
    }
    g_object_ref_sink(item);
    g_hash_table_insert(list->items, GINT_TO_POINTER(row), item);
    return item;
}

static void initialize_list(RecordList *list) {
    int i = list->node;
    list->active = true;
    list->horizontal = !strcmp(property(i, "overflow-x"), "scroll");
    list->lazy = !strcmp(property(i, "virtualized"), "true");
#if defined(EX_FIELDBOOK_HOST) || defined(EX_SHOP_HOST)
    list->lazy = true;
#endif
    list->count = ex_list_count(i);
    list->extent = ex_list_offset(i, list->count);
#ifdef EX_ORIGIN
    if (i == EX_ORIGIN_LIST) list->origin_version = ex_list_version(i);
#endif
    if (!list->lazy) {
        for (int row = 0; row < list->count; ++row) make_record(list, row);
        ex_list_bind(i, -1);
    }
}

static int record_top(RecordList *list, int row) {
#ifdef EX_MEASURED_ROWS
    if (list->prefix) return list->prefix[row];
#endif
    return ex_list_offset(list->node, row);
}

static int first_at(RecordList *list, int pixel) {
    int lo = 0, hi = list->count;
    while (lo < hi) {
        int m = lo + (hi - lo) / 2;
        if (record_top(list, m + 1) <= pixel) lo = m + 1;
        else hi = m;
    }
    return lo;
}

static int viewport_pixels(RecordList *list) {
    return list->horizontal ? list->width : list->height;
}

static void detach_item(RecordList *list, int row) {
    GtkWidget *item = g_hash_table_lookup(list->items, GINT_TO_POINTER(row));
    if (!item) return;
    if (gtk_widget_get_parent(item)) gtk_container_remove(GTK_CONTAINER(list->port), item);
    if (list->lazy) g_hash_table_remove(list->items, GINT_TO_POINTER(row));
}

#ifdef EX_ORIGIN
// Reindex only mounted rows. The same key may now have a new position,
// title or testId even when the number of rows did not change.
static void reorder_records(RecordList *list, int first, int end) {
    GHashTable *old = g_hash_table_new_full(g_str_hash, g_str_equal, NULL, g_object_unref);
    GHashTableIter iter;
    gpointer item;
    g_hash_table_iter_init(&iter, list->items);
    while (g_hash_table_iter_next(&iter, NULL, &item)) {
        g_hash_table_iter_steal(&iter);
        g_hash_table_insert(old, g_object_get_data(G_OBJECT(item), "record-key"), item);
    }
    int limit = list->lazy ? end : list->count;
    for (int row = list->lazy ? first : 0; row < limit; ++row) {
        const char *key = ex_list_key(list->node, row);
        item = g_hash_table_lookup(old, key);
        if (!item) {
            if (!list->lazy) make_record(list, row);
            continue;
        }
        if (!ex_list_bind(list->node, row)) continue;
        g_hash_table_steal(old, g_object_get_data(G_OBJECT(item), "record-key"));
        projected_record(list->node, row, item);
        g_hash_table_insert(list->items, GINT_TO_POINTER(row), item);
        if ((row < first || row >= end) && gtk_widget_get_parent(item))
            gtk_container_remove(GTK_CONTAINER(list->port), item);
    }
    g_hash_table_iter_init(&iter, old);
    while (g_hash_table_iter_next(&iter, NULL, &item))
        if (gtk_widget_get_parent(item)) gtk_container_remove(GTK_CONTAINER(list->port), item);
    g_hash_table_unref(old);
    list->origin_version = ex_list_version(list->node);
}
#endif

#ifdef EX_MODERN_HOST
static gboolean report_edge(gpointer data) {
    RecordList *list = data;
    list->reach = 0;
#ifdef EX_SHOP_HOST
    if (list->within_end && list->active && ex_shop_more(list->node)) refresh();
#else
    if (list->within_end && ex_event(list->node, EX_REACHEND, "")) refresh();
#endif
    return G_SOURCE_REMOVE;
}

static void check_edge(RecordList *list, int viewport) {
#ifndef EX_SHOP_HOST
    if (!(ex_event_mask(list->node) & EX_REACHEND)) return;
#endif
    const char *margin = property(list->node, "reach-margin");
    const char *end = strrchr(margin, ' ');
    end = end ? end + 1 : margin;
    double remaining = number(end, 0) * (g_str_has_suffix(end, "%") ? viewport / 100. : 1);
    bool near = list->offset + viewport + remaining >= list->extent;
    if (near && !list->within_end && !list->reach) list->reach = g_idle_add(report_edge, list);
    list->within_end = near;
}
#endif

static void position_items(RecordList *list) {
    int length = viewport_pixels(list);
    if (list->width <= 1 || list->height <= 1) return;
    int i = list->node;
    if (list->parent_list >= 0) {
        if (!ex_list_bind(list->parent_list, list->parent_row)) return;
        // Mount a nested viewport when its post enters the parent.
        // Its eager mode still builds every item in that viewport.
        if (!list->active) initialize_list(list);
        length = viewport_pixels(list);
    }
    if (!list->active || !list->count) return;
#ifdef EX_MEASURED_ROWS
    if (!list->prefix || list->measured_width != list->width) conversation_reset(list);
    conversation_target(list);
    int old_extent = list->extent;
#endif
    list->offset = CLAMP(list->offset, 0, MAX(0, list->extent - length));
    int start = (int)list->offset;
    int first = first_at(list, start);
    int end = MIN(list->count, first_at(list, start + length - 1) + 1);
#ifdef EX_ORIGIN
    if (i == EX_ORIGIN_LIST && list->origin_version != ex_list_version(i))
        reorder_records(list, first, end);
#endif
    for (int j = list->first; j < list->end; ++j)
        if (j < first || j >= end) detach_item(list, j);
    list->first = first;
    list->end = end;
    for (int j = first; j < end; ++j) {
        GtkWidget *item = g_hash_table_lookup(list->items, GINT_TO_POINTER(j));
        if (!item) item = make_record(list, j);
        if (!item) continue;
        int at = record_top(list, j), size = record_top(list, j + 1) - at;
        int x = list->horizontal ? at - start : 0;
        int y = list->horizontal ? ex_padding_top(i) : at - start;
        int width = list->horizontal ? size - pixels(property(i + 1, "margin-right")) : list->width;
        int height = list->horizontal ? ex_height(i + 1) : size;
        gtk_widget_set_size_request(item, width, height);
        if (gtk_widget_get_parent(item))
            gtk_layout_move(GTK_LAYOUT(list->port), item, x, y);
        else {
            gtk_layout_put(GTK_LAYOUT(list->port), item, x, y);
            gtk_widget_show_all(item);
        }
    }
    ex_list_bind(i, -1);
    if (list->parent_list >= 0) ex_list_bind(list->parent_list, -1);
#ifdef EX_MODERN_HOST
    check_edge(list, length);
#ifdef EX_MEASURED_ROWS
    if (old_extent != list->extent) {
        if (!list->pending) list->pending = g_timeout_add(1, reposition, list);
    } else list->requested = 0;
#endif
#endif
    gtk_widget_queue_draw(list->port);
}

static gboolean reposition(gpointer data) {
    RecordList *list = data;
    list->pending = 0;
    position_items(list);
    return G_SOURCE_REMOVE;
}

static void size_list(GtkWidget *w, GtkAllocation *size, gpointer data) {
    (void)w;
    RecordList *list = data;
    if (list->width == size->width && list->height == size->height) return;
    list->width = size->width;
    list->height = size->height;
    // Add and remove children outside the container's allocation traversal.
#ifdef EX_MEASURED_ROWS
    if (!list->pending) list->pending = g_timeout_add(1, reposition, list);
#else
    if (!list->pending) list->pending = g_idle_add(reposition, list);
#endif
}

static void update_list(GtkWidget *w, int i) {
#ifdef EX_TEXT_FRAGMENTS
    if (ex_text_fragments(i)) {
        update_fragments(w, i);
        return;
    }
#endif
    RecordList *list = g_object_get_data(G_OBJECT(w), "records");
    if (!ex_visible(i)) {
        if (list->active) {
            for (int j = list->first; j < list->end; ++j) detach_item(list, j);
            g_hash_table_remove_all(list->items);
            g_clear_pointer(&list->command, g_free);
            list->active = false;
            list->first = list->end = 0;
#if !defined(EX_SHARED_HOST) && !defined(EX_SHOP_HOST)
            list->offset = 0;
#endif
        }
        return;
    }
#ifdef EX_MEASURED_ROWS
    if (!list->active || list->version != ex_list_version(i) || list->count != ex_list_count(i)) {
        if (!list->active) initialize_list(list);
        conversation_reset(list);
        position_items(list);
    }
#else
    if (!list->active) initialize_list(list);
#endif
#ifdef EX_MODERN_HOST
    bool changed = ex_list_count(i) != list->count;
#ifdef EX_ORIGIN
    if (i == EX_ORIGIN_LIST) {
        if (list->origin_version != ex_list_version(i)) changed = true;
        // A row can also depend on state outside its record. For example,
        // a new draft enables Rename without touching the collection.
        if (!changed) {
            for (int row = list->first; row < list->end; ++row) {
                GtkWidget *item = g_hash_table_lookup(list->items, GINT_TO_POINTER(row));
                if (item && ex_list_bind(i, row)) projected_record(i, row, item);
            }
            ex_list_bind(i, -1);
        }
    }
#endif
    if (changed) {
        list->count = ex_list_count(i);
        list->extent = ex_list_offset(i, list->count);
        list->within_end = false;
#ifdef EX_ORIGIN
        if (i == EX_ORIGIN_LIST && !list->count) reorder_records(list, 0, 0);
#endif
        position_items(list);
    }
#endif
    const char *command = property(i, list->horizontal ? "scrollLeft" : "scrollTop");
    if (g_strcmp0(command, list->command)) {
        g_free(list->command);
        list->command = g_strdup(command);
        list->offset = number(command, list->offset);
        position_items(list);
    }
}

static bool scroll_list_to(RecordList *list, double target) {
    double old = list->offset;
    list->offset = CLAMP(target, 0, MAX(0, list->extent - viewport_pixels(list)));
    if (old == list->offset) return false;
    position_items(list);
    return true;
}

static gboolean wheel_list(GtkWidget *w, GdkEventScroll *event, gpointer data) {
    (void)w;
    RecordList *list = data;
    double dx = 0, dy = 0;
    if (!gdk_event_get_scroll_deltas((GdkEvent *)event, &dx, &dy)) {
        dx = (event->direction == GDK_SCROLL_RIGHT) - (event->direction == GDK_SCROLL_LEFT);
        dy = (event->direction == GDK_SCROLL_DOWN) - (event->direction == GDK_SCROLL_UP);
    }
    if (list->horizontal && !dx && (list->parent_list < 0 || (event->state & GDK_SHIFT_MASK))) dx = dy;
    return scroll_list_to(list, list->offset + (list->horizontal ? dx : dy) * 80.);
}

static gboolean key_list(GtkWidget *w, GdkEventKey *event, gpointer data) {
    (void)w;
    RecordList *list = data;
    double pos = list->offset;
    switch (event->keyval) {
    case GDK_KEY_Home: pos = 0; break;
    case GDK_KEY_End: pos = list->extent; break;
    case GDK_KEY_Page_Down: pos += viewport_pixels(list); break;
    case GDK_KEY_Page_Up: pos -= viewport_pixels(list); break;
    case GDK_KEY_Left:
    case GDK_KEY_Up: pos -= 80; break;
    case GDK_KEY_Right:
    case GDK_KEY_Down: pos += 80; break;
    default: return FALSE;
    }
    scroll_list_to(list, pos);
    return TRUE;
}

static void start_drag(GtkGestureDrag *gesture, double x, double y, gpointer data) {
    (void)gesture;
    (void)x;
    (void)y;
    RecordList *list = data;
    list->drag_origin = list->offset;
}

static void drag_records(GtkGestureDrag *drag, double dx, double dy, gpointer data) {
    RecordList *list = data;
    GtkGesture *gesture = GTK_GESTURE(drag);
    if (fabs(dx) < 3 && fabs(dy) < 3) return;
    if ((fabs(dx) > fabs(dy)) != list->horizontal) {
        gtk_gesture_set_state(gesture, GTK_EVENT_SEQUENCE_DENIED);
        return;
    }
    if (scroll_list_to(list, list->drag_origin - (list->horizontal ? dx : dy)))
        gtk_gesture_set_state(gesture, GTK_EVENT_SEQUENCE_CLAIMED);
}

static GtkWidget *record_port(int i, int parent, int row) {
    RecordList *list = g_new0(RecordList, 1);
    GtkWidget *w = gtk_layout_new(NULL, NULL);
    list->port = w;
    list->node = i;
    list->parent_list = parent;
    list->parent_row = row;
    list->items = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL, g_object_unref);
    g_object_set_data_full(G_OBJECT(w), "records", list, free_record_list);
    gtk_widget_set_can_focus(w, TRUE);
    atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_LIST);
    gtk_widget_add_events(w, GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
    g_signal_connect_after(w, "size-allocate", G_CALLBACK(size_list), list);
    g_signal_connect(w, "scroll-event", G_CALLBACK(wheel_list), list);
    g_signal_connect(w, "key-press-event", G_CALLBACK(key_list), list);
    list->drag = gtk_gesture_drag_new(w);
    g_signal_connect(list->drag, "drag-begin", G_CALLBACK(start_drag), list);
    g_signal_connect(list->drag, "drag-update", G_CALLBACK(drag_records), list);
    return w;
}

#ifdef EX_GTK_TEST
#ifdef EX_TEXT_FRAGMENTS
void test_refresh_lists(void) {
    refresh();
}
#endif

int mounted_records(GtkWidget *w) {
    RecordList *list = w ? g_object_get_data(G_OBJECT(w), "records") : NULL;
    return list ? (int)g_hash_table_size(list->items) : -1;
}
#endif
