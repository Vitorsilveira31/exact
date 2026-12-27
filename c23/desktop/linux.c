#include "exact.h"
#include <gtk/gtk.h>
#include <string.h>

static GtkWidget **widgets;
static gboolean rendering;

static void set_id(GtkWidget *w, const char *id) {
    if (!w) return;
    const char *previous = gtk_buildable_get_name(GTK_BUILDABLE(w));
    if (strcmp(previous ? previous : "", id))
        gtk_buildable_set_name(GTK_BUILDABLE(w), id);
}

static void refresh(void) {
    rendering = TRUE;
    for (int i = 0; i < ex_count(); ++i) {
        GtkWidget *w = widgets[i];
        const char *label = ex_label(i);
        const char *text = ex_text(i);
        set_id(w, ex_id(i));
        switch (ex_kind(i)) {
        case EX_INPUT: {
            GtkEntry *entry = GTK_ENTRY(w);
            // Updating an unchanged entry also resets its caret and composition.
            if (strcmp(gtk_entry_get_text(entry), text))
                gtk_entry_set_text(entry, text);
            gtk_entry_set_placeholder_text(entry, ex_placeholder(i));
            break;
        }
        case EX_TEXT:
            gtk_label_set_text(GTK_LABEL(w), text);
            break;
        case EX_BUTTON:
            if (g_strcmp0(gtk_button_get_label(GTK_BUTTON(w)), text))
                gtk_button_set_label(GTK_BUTTON(w), text);
            set_id(gtk_bin_get_child(GTK_BIN(w)), ex_label_id(i));
            break;
        case EX_TOGGLE:
            if (ex_switch(i))
                gtk_switch_set_active(GTK_SWITCH(w), ex_checked(i));
            else
                gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(w), ex_checked(i));
            break;
        }
        // Hidden and reused rows must lose the previous item's accessible name.
        AtkObject *accessible = gtk_widget_get_accessible(w);
        const char *fallback = ex_kind(i) == EX_INPUT ? ex_placeholder(i) : text;
        const char *name = *label ? label : fallback;
        const char *previous = atk_object_get_name(accessible);
        if (strcmp(previous ? previous : "", name))
            atk_object_set_name(accessible, name);
        gtk_widget_set_sensitive(w, !ex_disabled(i));
        gtk_widget_set_visible(w, ex_visible(i));
    }
    rendering = FALSE;
}

static void activated(GtkWidget *w, gpointer data) {
    if (rendering) return;
    int i = GPOINTER_TO_INT(data);
    if (ex_kind(i) == EX_INPUT)
        ex_input(i, gtk_entry_get_text(GTK_ENTRY(w)));
    else
        ex_press(i);
    // Also restore the last value if the runtime rejected the edit.
    refresh();
}

static void switch_changed(GtkWidget *w, GParamSpec *property, gpointer data) {
    (void)property;
    activated(w, data);
}

// Neutral column of kernel/tables/schema.json, as painted by
// host/painted/src/paint/look.rs and styled in host/web/neutral.css.
// GTK measures the content box. A 1px border brings 34px up to 36px.
static void neutral_look(GtkWidget *window) {
    GtkStyleContext *context = gtk_widget_get_style_context(window);
    GdkRGBA bg;
    bool dark = gtk_style_context_lookup_color(context, "theme_bg_color", &bg)
                && bg.red + bg.green + bg.blue < 1.5;
    const char *colors = dark ?
        "@define-color page #121212; @define-color ink #fff; @define-color accent #68a5fe;"
        "@define-color surface #1e1e1e; @define-color gray #929292; @define-color edge alpha(#fff,.16);"
        "@define-color field #1e1e1e; @define-color tertiary alpha(#fff,.09);" :
        "@define-color page #fff; @define-color ink #000; @define-color accent #0b66d6;"
        "@define-color surface #f5f5f5; @define-color gray #707070; @define-color edge alpha(#000,.12);"
        "@define-color field #fff; @define-color tertiary alpha(#000,.07);";
    const char *rules =
        ".exact, .exact viewport { background-color: @page; color: @ink; font-size: 16px; }"
        ".exact button, .exact entry { min-height: 34px; min-width: 2px; padding: 0 16px;"
        "  border: 1px solid alpha(@ink,.45); border-radius: 8px; background: transparent;"
        "  box-shadow: none; text-shadow: none; color: @ink; font-size: 16px; }"
        ".exact button { font-weight: 500; }"
        ".exact button.bordered:hover { background: alpha(@ink,.04); }"
        ".exact button.bordered:active { background: @tertiary; }"
        ".exact button.filled { background: @accent; color: @page; border-color: transparent; }"
        ".exact button.plain, .exact button.tinted { color: @accent; border-color: transparent; }"
        ".exact button.tinted { background: alpha(@accent,.12); }"
        ".exact button.tinted:hover { background: alpha(@accent,.19); }"
        ".exact button.tinted:active { background: alpha(@accent,.26); }"
        ".exact button.filled:active, .exact button.plain:active { opacity: .75; }"
        ".exact button:disabled { color: @gray; }"
        ".exact button.bordered:disabled { border-color: @edge; }"
        ".exact button.filled:disabled, .exact button.tinted:disabled { background: @tertiary; }"
        ".exact entry { padding: 0 12px; background: @field; }"
        ".exact entry:focus { border-color: @accent; }"
        ".exact entry:disabled { color: @gray; background: @surface; border-color: @edge; }"
        ".exact checkbutton { padding: 0; }"
        ".exact checkbutton check { margin: 0; min-width: 18px; min-height: 18px; padding: 0;"
        "  border: 1px solid alpha(@ink,.45); border-radius: 4px; background: @field;"
        "  box-shadow: none; }"
        ".exact checkbutton check:checked { background: @accent; border-color: transparent; color: @page; }";
    GtkCssProvider *sheet = gtk_css_provider_new();
    char *css = g_strconcat(colors, rules, NULL);
    gtk_css_provider_load_from_data(sheet, css, -1, NULL);
    gtk_style_context_add_class(context, "exact");
    gtk_style_context_add_provider_for_screen(gtk_widget_get_screen(window),
        GTK_STYLE_PROVIDER(sheet), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(sheet);
    g_free(css);
}

static GtkWidget *make_widget(int i) {
    GtkWidget *w;
    const char *signal = NULL;
    switch (ex_kind(i)) {
    case EX_ROW:
    case EX_COLUMN: {
        GtkOrientation axis = ex_kind(i) == EX_ROW ? GTK_ORIENTATION_HORIZONTAL
                                                    : GTK_ORIENTATION_VERTICAL;
        w = gtk_box_new(axis, ex_gap(i));
        gtk_container_set_border_width(GTK_CONTAINER(w), ex_padding(i));
        break;
    }
    case EX_BUTTON:
        w = gtk_button_new();
        gtk_style_context_add_class(gtk_widget_get_style_context(w), ex_button_style(i));
        signal = "clicked";
        break;
    case EX_TOGGLE:
        if (ex_switch(i)) {
            w = gtk_switch_new();
            gtk_widget_set_halign(w, GTK_ALIGN_START);
            g_signal_connect(w, "notify::active", G_CALLBACK(switch_changed), GINT_TO_POINTER(i));
        } else {
            w = gtk_check_button_new();
            signal = "toggled";
        }
        break;
    case EX_INPUT:
        w = gtk_entry_new();
        gtk_entry_set_width_chars(GTK_ENTRY(w), 8);
        if (ex_width(i)) {
            gtk_widget_set_size_request(w, ex_width(i), -1);
            gtk_widget_set_halign(w, GTK_ALIGN_START);
        }
        signal = "changed";
        break;
    case EX_TEXT: {
        w = gtk_label_new(NULL);
        gtk_label_set_line_wrap(GTK_LABEL(w), TRUE);
        gtk_label_set_line_wrap_mode(GTK_LABEL(w), PANGO_WRAP_WORD_CHAR);
        gtk_label_set_xalign(GTK_LABEL(w), 0);
        gtk_label_set_yalign(GTK_LABEL(w), 0);
        PangoAttrList *attrs = pango_attr_list_new();
        pango_attr_list_insert(attrs, pango_attr_font_features_new("tnum"));
        if (ex_heading(i)) {
            atk_object_set_role(gtk_widget_get_accessible(w), ATK_ROLE_HEADING);
            pango_attr_list_insert(attrs, pango_attr_weight_new(PANGO_WEIGHT_BOLD));
            pango_attr_list_insert(attrs, pango_attr_scale_new(
                ex_heading(i) == 1 ? PANGO_SCALE_XX_LARGE : PANGO_SCALE_LARGE));
        }
        gtk_label_set_attributes(GTK_LABEL(w), attrs);
        pango_attr_list_unref(attrs);
        break;
    }
    default:
        g_error("Unknown node kind %d", ex_kind(i));
    }
    int parent = ex_parent(i);
    if (parent >= 0 && ex_start(parent)) {
        if (ex_kind(parent) == EX_ROW)
            gtk_widget_set_valign(w, GTK_ALIGN_START);
        else
            gtk_widget_set_halign(w, GTK_ALIGN_START);
    }
    if (signal)
        g_signal_connect(w, signal, G_CALLBACK(activated), GINT_TO_POINTER(i));
    return w;
}

int main(int argc, char **argv) {
    gtk_init(&argc, &argv);
    ex_init();
    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    neutral_look(window);
    gtk_window_set_title(GTK_WINDOW(window), "Exact");
    gtk_window_set_default_size(GTK_WINDOW(window), 480, 560);
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(window), scroll);
    widgets = g_new(GtkWidget *, ex_count());
    for (int i = 0; i < ex_count(); ++i) {
        int parent = ex_parent(i);
        widgets[i] = make_widget(i);
        if (parent < 0)
            gtk_container_add(GTK_CONTAINER(scroll), widgets[i]);
        else
            gtk_box_pack_start(GTK_BOX(widgets[parent]), widgets[i], ex_flex(i) > 0, TRUE, 0);
    }
    gtk_widget_show_all(scroll);
    refresh();
    gtk_widget_show(window);
    int status = 0;
#ifdef EX_GTK_TEST
    extern int test_window(GtkWidget *, const char *);
    status = test_window(window, argc == 2 ? argv[1] : "");
#else
    gtk_main();
#endif
    g_free(widgets);
    return status;
}
