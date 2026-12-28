// The native showcase consumes the bundled SDUI demonstration data. The
// local scratchpad and its counter live outside the remote screen slots.
#include <stdarg.h>
#define EX_JSON_READER
#define nav_hex g_ascii_xdigit_value
#define equal(a,b) (!strcmp(a,b))
#include "../json.h"
#undef equal
#undef nav_hex
#undef EX_JSON_READER

static struct {
    GtkWidget *meta, *headline, *summary, *status, *toggle, *fallback, *details, *counter;
    GtkWidget *loan[3], *scale[3], *money[2], *chart, *point;
    GtkWidget *quiz, *done, *question, *answer[2], *emit, *restart, *log;
    const Json *drawing;
    int year, mount_revision;
    unsigned clicks;
} showcase;

static bool demo_surface(int i) {
    return !strcmp(ex_tag(i), "remote-surface") ||
           (!strcmp(ex_tag(i), "widget-surface") && strcmp(ex_dom_id(i), "pendulum"));
}

static void demo_class(GtkWidget *w, const char *name) {
    if (name) gtk_style_context_add_class(gtk_widget_get_style_context(w), name);
}

static void demo_theme(void) {
    static bool ready;
    if (ready) return;
    ready = true;
    const char *colors = system_dark ?
        "@define-color d_card #111827; @define-color d_bg #0b1120; @define-color d_fg #f1f5f9;"
        "@define-color d_line #1f2937; @define-color d_accent #8bb8ff; @define-color d_muted #94a3b8;"
        "@define-color d_soft #172554; @define-color d_ok #a7f3d0; @define-color d_success #064e3b;" :
        "@define-color d_card #fff; @define-color d_bg #f8fafc; @define-color d_fg #0f172a;"
        "@define-color d_line #e2e8f0; @define-color d_accent #2563eb; @define-color d_muted #475569;"
        "@define-color d_soft #eff6ff; @define-color d_ok #065f46; @define-color d_success #ecfdf5;";
    char *rules = g_strconcat(colors,
        ".exact .demo { background:@d_bg; color:@d_fg; border-radius:12px; border:1px solid @d_line; }"
        ".exact .demo .card { background:@d_card; border:1px solid @d_line; border-radius:10px; }"
        ".exact .feed { font-size:10pt; }",
        system_dark ? ".exact .feed { color:white; }" : ".exact .feed { color:@theme_fg_color; }",
        ".exact .feed button { color:@theme_fg_color; font-size:10pt; font-weight:normal;"
        " background:none; padding:0 17px; border:none; border-radius:5px; min-height:34px;"
        " box-shadow:0 1px transparent; transition:none; }"
        ".exact .feed button:hover { background:@theme_bg_color; }"
        ".exact .feed button:active { background:shade(@theme_bg_color,.9); }"
        ".exact .demo .strong { font-size:15px; font-weight:600; }"
        ".exact .demo .metric { font-size:24px; font-weight:700; border-radius:6px; padding:8px; }"
        ".exact .demo .muted { color:@d_muted; font-size:13px; }"
        ".exact .demo .accent { color:@d_accent; background:@d_soft; padding:6px; border-radius:6px; }"
        ".exact .demo .meta { font-family:monospace; font-size:12px; }"
        ".exact .demo button { color:@d_fg; border:1px solid @d_line; font-weight:600; font-size:14px;"
        " background:@d_card; padding:4px 12px; }"
        ".exact .demo button.primary { color:white; background:#2563eb; border:none; }"
        ".exact .demo button:hover { background:@d_soft; color:@d_accent; }"
        ".exact .demo .good { color:@d_ok; background:@d_success; padding:10px; border-radius:8px; }", NULL);
    GtkCssProvider *css = gtk_css_provider_new();
    gtk_css_provider_load_from_data(css, rules, -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(css),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 4);
    g_object_unref(css);
    g_free(rules);
}

static GtkWidget *demo_add(GtkWidget *box, GtkWidget *w, const char *id, const char *style) {
    if (id) set_id(w, id);
    demo_class(w, style);
    if (box) gtk_box_pack_start(GTK_BOX(box), w, FALSE, TRUE, 0);
    return w;
}

static GtkWidget *demo_stack(GtkWidget *parent, const char *id, const char *style, int padding, int gap) {
    GtkWidget *w = gtk_box_new(GTK_ORIENTATION_VERTICAL, gap);
    gtk_container_set_border_width(GTK_CONTAINER(w), padding);
    return demo_add(parent, w, id, style);
}

static GtkWidget *demo_label(GtkWidget *box, const char *id, const char *label, const char *style) {
    GtkWidget *w = gtk_label_new(label);
    gtk_label_set_line_wrap(GTK_LABEL(w), TRUE);
    gtk_label_set_line_wrap_mode(GTK_LABEL(w), PANGO_WRAP_WORD_CHAR);
    gtk_label_set_xalign(GTK_LABEL(w), 0);
    return demo_add(box, w, id, style);
}

static void demo_printf(GtkWidget *w, const char *format, ...) {
    va_list args;
    va_start(args, format);
    char *text = g_strdup_vprintf(format, args);
    va_end(args);
    if (GTK_IS_BUTTON(w)) gtk_button_set_label(GTK_BUTTON(w), text);
    else gtk_label_set_text(GTK_LABEL(w), text);
    g_free(text);
}

static void demo_press(GtkButton *button, gpointer data) {
    int action = GPOINTER_TO_INT(data);
    if (!action) demo_printf(gtk_bin_get_child(GTK_BIN(button)), "Scratchpad  ·  %u local taps", ++showcase.clicks);
    else if (ex_demo_action(action)) refresh();
}

static GtkWidget *demo_button(GtkWidget *box, const char *id, const char *label, int action) {
    GtkWidget *w = gtk_button_new_with_label(label);
    g_signal_connect(w, "clicked", G_CALLBACK(demo_press), GINT_TO_POINTER(action));
    return demo_add(box, w, id, action == 7 ? "primary" : NULL);
}

static GtkWidget *demo_meta(GtkWidget *box, const char *id) {
    GtkWidget *meta = demo_label(box, id, "", "meta");
    demo_class(meta, "accent");
    gtk_widget_set_halign(meta, GTK_ALIGN_START);
    return meta;
}

static gboolean paint_text_layout(GtkWidget *, cairo_t *, gpointer);

// Attaching a pane replaces each child's Pango context.
static void demo_caption_metrics(GtkWidget *w, GtkWidget *previous, gpointer data) {
    (void)previous; (void)data;
    label_metrics(w);
}

static void demo_caption(GtkWidget *w) {
    g_signal_connect(w, "hierarchy-changed", G_CALLBACK(demo_caption_metrics), NULL);
    g_signal_connect(w, "draw", G_CALLBACK(paint_text_layout), NULL);
}

// The Linux Region projects cards, islands and even rows as columns.
// Keep a single local control for the island and update it in place.
static GtkWidget *demo_feed_button(GtkWidget *box, const char *id, const char *label, int action) {
    GtkWidget *button = demo_button(box, id, label, action);
    GtkWidget *caption = gtk_bin_get_child(GTK_BIN(button));
    gtk_label_set_line_wrap(GTK_LABEL(caption), TRUE);
    gtk_label_set_xalign(GTK_LABEL(caption), 0);
    demo_caption(caption);
    demo_class(button, "adwaita-panel");
    g_signal_connect(button, "draw", G_CALLBACK(native_button_face), NULL);
    return button;
}

static gboolean demo_details(GtkAccelGroup *group, GObject *owner, guint key, GdkModifierType mask, gpointer data) {
    (void)group; (void)owner; (void)key; (void)mask; (void)data;
    if (!gtk_widget_get_mapped(gtk_widget_get_parent(showcase.details))) return FALSE;
    gtk_widget_set_visible(showcase.details, !gtk_widget_get_visible(showcase.details));
    return TRUE;
}

static GtkWidget *demo_feed(void) {
    GtkWidget *content = demo_stack(NULL, "x3rs-content", "feed", 0, 10);
    gtk_widget_set_margin_start(content, 12);
    gtk_widget_set_margin_end(content, 12);
    gtk_widget_set_margin_top(content, 6);
    gtk_widget_set_margin_bottom(content, 6);
    showcase.headline = demo_label(content, "headline", "", NULL);
    showcase.summary = demo_label(content, "summary", "", NULL);
    GtkWidget *island = demo_stack(content, "scratch", NULL, 0, 10);
    showcase.counter = demo_feed_button(island, "island-counter-btn", "Scratchpad  ·  0 local taps", 0);
    showcase.status = demo_label(island, "island_status", "", NULL);
    demo_feed_button(content, "bump_counter", "Server Action (+1)", 1);
    demo_feed_button(content, "refresh_feed", "Refresh X3RS Screen", 2);
    showcase.toggle = demo_feed_button(content, "toggle_unknown", "", 3);
    showcase.fallback = demo_label(content, "experimental", "", NULL);
    demo_caption(showcase.headline);
    demo_caption(showcase.summary);
    demo_caption(showcase.status);
    demo_caption(showcase.fallback);

    // Ctrl+D opts into the local draft editor and frame diagnostics.
    showcase.details = demo_stack(island, NULL, "demo", 8, 8);
    showcase.meta = demo_meta(showcase.details, "x3rs-meta");
    GtkWidget *draft = demo_add(showcase.details, gtk_entry_new(), "island-draft", NULL);
    gtk_entry_set_placeholder_text(GTK_ENTRY(draft), "Type local notes — survives server refresh...");
    atk_object_set_name(gtk_widget_get_accessible(draft), "Client island local scratchpad");
    gtk_widget_show_all(showcase.details);
    gtk_widget_hide(showcase.details);
    gtk_widget_set_no_show_all(showcase.details, TRUE);
    return content;
}

static void demo_feed_update(void) {
    // Local taps belong to the mounted island. Server actions redraw it
    // in place, while a section load mounts a fresh island.
    int revision = (int)ex_demo_value(9);
    if (revision != showcase.mount_revision) {
        showcase.mount_revision = revision;
        showcase.clicks = 0;
        gtk_label_set_text(GTK_LABEL(gtk_bin_get_child(GTK_BIN(showcase.counter))), "Scratchpad  ·  0 local taps");
    }
    const char *summary = ex_demo_text(1);
    char section[32] = "overview";
    sscanf(summary, "Section: %31s", section);
    demo_printf(showcase.meta, "X3RS binary frame: %d bytes | section=%s | version=v%.0f",
                ex_demo_size(0), section, ex_demo_value(7));
    gtk_label_set_text(GTK_LABEL(showcase.headline), ex_demo_text(0));
    gtk_label_set_text(GTK_LABEL(showcase.summary), summary);
    gtk_label_set_text(GTK_LABEL(showcase.status), ex_demo_text(2));
    gtk_label_set_text(GTK_LABEL(gtk_bin_get_child(GTK_BIN(showcase.toggle))), ex_demo_text(3));
    gtk_label_set_text(GTK_LABEL(showcase.fallback), ex_demo_text(4));
    gtk_widget_set_visible(showcase.fallback, *ex_demo_text(4) != 0);
}

static void demo_quiz(GtkWidget *box) {
    GtkWidget *meta = demo_meta(box, "quiz-meta");
    demo_printf(meta, "X3WD binary frame: %d bytes | pure State Cell transitions", ex_demo_size(2));
    GtkWidget *body = demo_stack(box, "quiz-body", NULL, 0, 10);
    showcase.quiz = demo_label(body, "status", "", "muted");
    showcase.question = demo_label(body, "qtext", "", "strong");
    showcase.answer[0] = demo_button(body, "btn_a", "", 4);
    showcase.answer[1] = demo_button(body, "btn_b", "", 5);
    showcase.done = demo_label(body, "done_txt", "", "good");
    showcase.emit = demo_button(body, "btn_emit", "Emit Score WidgetEvent", 7);
    showcase.restart = demo_button(body, "btn_reset", "Restart Quiz", 6);
    showcase.log = demo_label(box, "quiz-event-log", "", "good");
    demo_class(showcase.log, "meta");
}

static void demo_quiz_update(void) {
    bool done = ex_demo_value(5) == 3;
    gtk_widget_set_visible(showcase.done, done);
    gtk_widget_set_visible(showcase.emit, done);
    gtk_widget_set_visible(showcase.restart, done);
    gtk_widget_set_visible(showcase.quiz, !done);
    gtk_widget_set_visible(showcase.question, !done);
    for (int i = 0; i < 2; ++i) {
        gtk_widget_set_visible(showcase.answer[i], !done);
        if (!done) demo_printf(showcase.answer[i], "%c: %s", 'A' + i, ex_demo_text(6 + i));
    }
    gtk_label_set_text(GTK_LABEL(done ? showcase.done : showcase.quiz), ex_demo_text(8));
    gtk_label_set_text(GTK_LABEL(showcase.question), ex_demo_text(5));
    gtk_label_set_text(GTK_LABEL(showcase.log), ex_demo_text(9));
}

// Match the showcase's amort series, which plots loan * (1 - y/years)
// for years 1..term. Payment and interest come from the C state cells.
static void demo_usd(GtkWidget *label, const char *prefix, double value) {
    unsigned cents = (unsigned)llround(value * 100);
    unsigned dollars = cents / 100;
    GString *s = g_string_new(prefix);
    g_string_append_c(s, '$');
    if (dollars >= 1000000) g_string_append_printf(s, "%u,%03u,", dollars / 1000000, dollars / 1000 % 1000);
    else if (dollars >= 1000) g_string_append_printf(s, "%u,", dollars / 1000);
    g_string_append_printf(s, "%0*u.%02u", dollars >= 1000 ? 3 : 1, dollars % 1000, cents % 100);
    gtk_label_set_text(GTK_LABEL(label), s->str);
    g_string_free(s, TRUE);
}

static void demo_chart_point(void) {
    double years = ex_demo_value(2);
    showcase.year = CLAMP(showcase.year, 1, (int)years);
    char prefix[32];
    g_snprintf(prefix, sizeof prefix, "Year %d  ·  ", showcase.year);
    demo_usd(showcase.point, prefix, ex_demo_value(0) * (1 - showcase.year / years));
    gtk_widget_queue_draw(showcase.chart);
}

static gboolean demo_chart_draw(GtkWidget *w, cairo_t *cr, gpointer data) {
    (void)data;
    double width = MAX(1, gtk_widget_get_allocated_width(w) - 32);
    double height = MAX(1, gtk_widget_get_allocated_height(w) - 24);
    double t = (showcase.year - 1) / (ex_demo_value(2) - 1);
    cairo_translate(cr, 16, 12);
    cairo_set_line_width(cr, 1);
    cairo_set_source_rgba(cr, .4, .5, .6, .22);
    for (int i = 0; i <= 4; ++i) {
        cairo_move_to(cr, 0, height * i / 4);
        cairo_line_to(cr, width, height * i / 4);
    }
    cairo_stroke(cr);
    cairo_move_to(cr, 0, 0);
    cairo_line_to(cr, width, height);
    cairo_line_to(cr, 0, height);
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, .15, .39, .92, .21);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, .15, .39, .92);
    cairo_set_line_width(cr, 2.5);
    cairo_move_to(cr, 0, 0);
    cairo_line_to(cr, width, height);
    cairo_stroke(cr);
    cairo_set_line_width(cr, 1);
    cairo_move_to(cr, t * width, 0);
    cairo_line_to(cr, t * width, height);
    cairo_stroke(cr);
    cairo_arc(cr, t * width, t * height, 4.5, 0, 2 * G_PI);
    cairo_fill(cr);
    return TRUE;
}

static gboolean demo_scrub(GtkWidget *w, GdkEvent *event, gpointer data) {
    (void)data;
    double x;
    if (!gdk_event_get_coords(event, &x, NULL)) return FALSE;
    double t = CLAMP((x - 16) / MAX(1, gtk_widget_get_allocated_width(w) - 32), 0., 1.);
    showcase.year = 1 + (int)lround(t * (ex_demo_value(2) - 1));
    demo_chart_point();
    return TRUE;
}

static void demo_mortgage_update(void) {
    demo_printf(showcase.loan[0], "Loan amount: $%.0f", ex_demo_value(0));
    char rate[G_ASCII_DTOSTR_BUF_SIZE];
    g_ascii_formatd(rate, sizeof rate, "%.4g", ex_demo_value(1));
    demo_printf(showcase.loan[1], "Interest rate: %s%% APR", rate);
    demo_printf(showcase.loan[2], "Loan term: %.0f years", ex_demo_value(2));
    for (int i = 0; i < 3; ++i) gtk_range_set_value(GTK_RANGE(showcase.scale[i]), ex_demo_value(i));
    demo_usd(showcase.money[0], "", ex_demo_value(3));
    demo_usd(showcase.money[1], "", ex_demo_value(4));
    demo_chart_point();
}

static void demo_adjust(GtkRange *scale, gpointer data) {
    if (!rendering && ex_demo_slider(GPOINTER_TO_INT(data), gtk_range_get_value(scale)))
        demo_mortgage_update();
}

static void demo_mortgage(GtkWidget *box) {
    GtkWidget *meta = demo_meta(box, "mortgage-meta");
    demo_printf(meta, "X3WD binary frame: %d bytes | HTTP fetches: 0 (bundled)", ex_demo_size(1));
    GtkWidget *body = demo_stack(box, "mortgage-body", NULL, 0, 6);
    static const struct {
        const char *label, *id, *name;
        double min, max, step;
    } controls[] = {
        {"l_loan", "s_loan", "Loan amount", 50000, 1000000, 10000},
        {"l_apr", "s_apr", "Interest rate", 3, 10, .25},
        {"l_years", "s_years", "Loan term", 10, 30, 5},
    };
    for (int i = 0; i < 3; ++i) {
        showcase.loan[i] = demo_label(body, controls[i].label, "", "strong");
        GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL,
            controls[i].min, controls[i].max, controls[i].step);
        showcase.scale[i] = demo_add(body, scale, controls[i].id, NULL);
        gtk_scale_set_draw_value(GTK_SCALE(scale), FALSE);
        atk_object_set_name(gtk_widget_get_accessible(scale), controls[i].name);
        g_signal_connect(scale, "value-changed", G_CALLBACK(demo_adjust), GINT_TO_POINTER(i));
    }
    demo_label(body, "l_pmt", "Monthly payment", "muted");
    showcase.money[0] = demo_label(body, "k_pmt", "", "metric");
    demo_class(showcase.money[0], "accent");
    demo_label(body, "l_int", "Total interest", "muted");
    showcase.money[1] = demo_label(body, "k_int", "", "metric");
    demo_class(showcase.money[1], "card");
    GtkWidget *area = demo_stack(body, NULL, "card", 8, 4);
    showcase.point = demo_label(area, "chart-value", "", "muted");
    GtkWidget *w = showcase.chart = demo_add(area, gtk_drawing_area_new(), "c_amort", NULL);
    gtk_widget_set_size_request(w, -1, 145);
    atk_object_set_name(gtk_widget_get_accessible(w), "Amortization by year");
    gtk_widget_add_events(w, GDK_BUTTON_PRESS_MASK | GDK_POINTER_MOTION_MASK);
    g_signal_connect(w, "draw", G_CALLBACK(demo_chart_draw), NULL);
    g_signal_connect(w, "motion-notify-event", G_CALLBACK(demo_scrub), NULL);
    g_signal_connect(w, "button-press-event", G_CALLBACK(demo_scrub), NULL);
}

static double demo_number(const Json *v, const char *k) {
    return json_num(json_member(v, k));
}

static const char *demo_string(const Json *v, const char *k) {
    return json_text(json_member(v, k));
}

static void demo_math(GtkWidget *parent, const Json *v, bool script) {
    if (!v) return;
    const char *type = demo_string(v, "t");
    if (!strcmp(type, "row")) {
        GtkWidget *row = demo_add(parent, gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4), NULL, NULL);
        gtk_widget_set_halign(row, GTK_ALIGN_CENTER);
        const Json *items = json_member(v, "items");
        for (const Json *child = items ? items->first : NULL; child; child = child->next)
            demo_math(row, child, false);
    } else if (!strcmp(type, "frac")) {
        GtkWidget *frac = demo_stack(parent, NULL, NULL, 0, 2);
        demo_math(frac, json_member(v, "num"), false);
        demo_add(frac, gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), NULL, NULL);
        demo_math(frac, json_member(v, "den"), false);
    } else if (!strcmp(type, "sup")) {
        demo_math(parent, json_member(v, "base"), false);
        demo_math(parent, json_member(v, "sup"), true);
    } else {
        GtkWidget *symbol = demo_label(parent, NULL, demo_string(v, "v"), NULL);
        PangoAttrList *attrs = pango_attr_list_new();
        pango_attr_list_insert(attrs, pango_attr_family_new("serif"));
        pango_attr_list_insert(attrs, pango_attr_size_new_absolute((script ? 15 : 22) * PANGO_SCALE));
        if (script) pango_attr_list_insert(attrs, pango_attr_rise_new(9 * PANGO_SCALE));
        if (!strcmp(type, "mi")) pango_attr_list_insert(attrs, pango_attr_style_new(PANGO_STYLE_ITALIC));
        gtk_label_set_attributes(GTK_LABEL(symbol), attrs);
        pango_attr_list_unref(attrs);
    }
}

static gboolean demo_diagram(GtkWidget *w, cairo_t *cr, gpointer data) {
    (void)data;
    const Json *drawing = showcase.drawing;
    double width = demo_number(drawing, "width"), height = demo_number(drawing, "height");
    if (width <= 0 || height <= 0) return FALSE;
    double x = gtk_widget_get_allocated_width(w), y = gtk_widget_get_allocated_height(w);
    double scale = MIN(x / width, y / height);
    cairo_translate(cr, (x - width * scale) * .5, (y - height * scale) * .5);
    cairo_scale(cr, scale, scale);
    cairo_set_line_width(cr, 1.5);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    const Json *nodes = json_member(drawing, "nodes"), *edges = json_member(drawing, "edges");
    const Json *labels = json_member(drawing, "labels");
    cairo_set_source_rgb(cr, .145, .388, .922);
    for (int i = 0; i < 128; ++i) {
        const Json *edge = json_item(edges, i);
        if (!edge) break;
        double a, b, c, d;
        if (sscanf(demo_string(edge, "d"), "M %lf %lf L %lf %lf", &a, &b, &c, &d) == 4) {
            cairo_move_to(cr, a, b);
            cairo_line_to(cr, c, d);
            cairo_stroke(cr);
        }
    }
    for (int i = 0; i < 64; ++i) {
        const Json *node = json_item(nodes, i);
        if (!node) break;
        double l = demo_number(node, "x"), t = demo_number(node, "y");
        double b = t + demo_number(node, "h"), right = l + demo_number(node, "w");
        double radius = demo_number(node, "r");
        cairo_new_sub_path(cr);
        cairo_arc(cr, right - radius, t + radius, radius, -G_PI_2, 0);
        cairo_arc(cr, right - radius, b - radius, radius, 0, G_PI_2);
        cairo_arc(cr, l + radius, b - radius, radius, G_PI_2, G_PI);
        cairo_arc(cr, l + radius, t + radius, radius, G_PI, 3 * G_PI_2);
        cairo_close_path(cr);
        cairo_set_source_rgb(cr, 239.0 / 255, 246.0 / 255, 1);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, .145, .388, .922);
        cairo_stroke(cr);
        const char *text = demo_string(json_item(labels, i), "text");
        cairo_set_font_size(cr, 12);
        cairo_text_extents_t size;
        cairo_text_extents(cr, text, &size);
        cairo_set_source_rgb(cr, .06, .09, .165);
        cairo_move_to(cr, (l + right - size.width) * .5 - size.x_bearing,
                      (t + b - size.height) * .5 - size.y_bearing);
        cairo_show_text(cr, text);
    }
    return TRUE;
}

static void demo_visuals(GtkWidget *box) {
    static Document doc;
    const Json *root = json_read(&doc, (const char *)ex_demo_data(3), ex_demo_size(3));
    showcase.drawing = json_member(root, "diagram");
    if (!showcase.drawing) return;
    GtkWidget *meta = demo_meta(box, "math-diagram-meta");
    demo_printf(meta, "Math AST wire: %.0f B | Native rule vector: %.0f B | Diagram vector: %.0f B",
                demo_number(root, "mathWireBytes"), demo_number(root, "mathRuleVectorBytes"),
                demo_number(showcase.drawing, "nativeVectorBytes"));
    GtkWidget *math = demo_stack(box, "math-rendered", "card", 14, 0);
    demo_math(math, json_member(root, "mathAst"), false);
    atk_object_set_name(gtk_widget_get_accessible(math), demo_string(root, "tex"));
    GtkWidget *diagram = demo_add(box, gtk_drawing_area_new(), "diagram-rendered", NULL);
    gtk_widget_set_size_request(diagram, -1, 185);
    g_signal_connect(diagram, "draw", G_CALLBACK(demo_diagram), NULL);
    const Json *labels = json_member(showcase.drawing, "labels");
    GString *legend = g_string_new("");
    for (const Json *label = labels ? labels->first : NULL; label; label = label->next) {
        if (legend->len) g_string_append(legend, "   ·   ");
        g_string_append(legend, demo_string(label, "text"));
    }
    demo_label(box, "diagram-labels", legend->str, "muted");
    g_string_free(legend, TRUE);
}

static GtkWidget *demo_widget(int i) {
    demo_theme();
    const char *id = ex_dom_id(i);
    if (!strcmp(id, "showcase-feed")) return demo_feed();
    GtkWidget *box = demo_stack(NULL, NULL, "demo", 16, 12);
    if (!strcmp(id, "mortgage")) demo_mortgage(box);
    if (!strcmp(id, "quiz")) demo_quiz(box);
    if (!strcmp(id, "visuals")) demo_visuals(box);
    return box;
}

static int measured_height(GtkWidget *, int);
static gboolean apply_document_height(gpointer);

// Measure wrapped Contract text with the host's hinted line boxes, keeping
// the 1.5em minimum for single lines. The feed itself uses native GTK text.
static void demo_measure(GtkWidget *label, GtkAllocation *a, gpointer data) {
    int minimum = GPOINTER_TO_INT(data), old;
    if (a->width < 1 || a->width > G_MAXINT / PANGO_SCALE) return;
    int lines = measured_height(label, a->width);
    int height = MAX(minimum, lines);
    gtk_widget_get_size_request(label, NULL, &old);
    if (!g_object_get_data(G_OBJECT(label), "line-request")) {
        if (old == height) return;
        g_idle_add_full(G_PRIORITY_HIGH_IDLE, apply_document_height, g_object_ref(label), g_object_unref);
    }
    g_object_set_data(G_OBJECT(label), "line-request", GINT_TO_POINTER(height));
}

// A wrapped navigation row keeps the authored gaps on each line. GTK
// otherwise stretches the columns to fill the entire width of the row.
static void demo_links(GtkWidget *row, GtkAllocation *a, gpointer data) {
    int gap = GPOINTER_TO_INT(data), x = 0, y = -1;
    bool rtl = gtk_widget_get_direction(row) == GTK_TEXT_DIR_RTL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(row));
    for (GList *p = children; p; p = p->next) {
        if (!gtk_widget_get_visible(p->data)) continue;
        GtkAllocation child;
        gtk_widget_get_allocation(p->data, &child);
        if (child.y != y) { y = child.y; x = 0; }
        int natural;
        gtk_widget_get_preferred_width(p->data, NULL, &natural);
        child.width = MIN(child.width, natural);
        child.x = rtl ? a->width - x - child.width : x;
        gtk_widget_size_allocate(p->data, &child);
        x += child.width + gap;
    }
    g_list_free(children);
}

static void demo_update(GtkWidget *w, int i) {
    // The scrolled page supplies the opaque backdrop for label underlines
    // and rounded faces. A block scroll has no implicit flex spacing.
    if (GTK_IS_BOX(w) && !strcmp(ex_tag(i), "scroll") && !*property(i, "display")) {
        if (!*property(i, "background-color")) demo_class(w, "page");
        gtk_box_set_spacing(GTK_BOX(w), 0);
    }
    if (GTK_IS_FLOW_BOX(w) && !strcmp(ex_tag(i + 1), "link") &&
        !g_signal_handler_find(w, G_SIGNAL_MATCH_FUNC, 0, 0, NULL, G_CALLBACK(demo_links), NULL))
        g_signal_connect_after(w, "size-allocate", G_CALLBACK(demo_links), GINT_TO_POINTER(ex_gap(i)));
    if (GTK_IS_LABEL(w) && ex_heading(i) != 1 && !ex_font_size(i) && !ex_height(i) && !*property(i, "line-height") &&
        !g_signal_handler_find(w, G_SIGNAL_MATCH_FUNC, 0, 0, NULL, G_CALLBACK(demo_measure), NULL)) {
        int font = ex_heading(i) ? 21 : 16;
        g_object_set_data(G_OBJECT(w), "record-glyphs", GINT_TO_POINTER(1));
        gtk_label_set_yalign(GTK_LABEL(w), .5);
        g_signal_connect(w, "size-allocate", G_CALLBACK(demo_measure), GINT_TO_POINTER((font * 3 + 1) / 2));
    }
    if (!demo_surface(i)) return;
    const char *id = ex_dom_id(i);
    if (!strcmp(id, "showcase-feed")) {
        if (!g_object_get_data(G_OBJECT(w), "details-shortcut")) {
            GtkAccelGroup *keys = gtk_accel_group_new();
            gtk_accel_group_connect(keys, GDK_KEY_d, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE,
                                    g_cclosure_new(G_CALLBACK(demo_details), NULL, NULL));
            gtk_window_add_accel_group(GTK_WINDOW(gtk_widget_get_toplevel(w)), keys);
            g_object_set_data_full(G_OBJECT(w), "details-shortcut", keys, g_object_unref);
        }
        demo_feed_update();
    }
    if (!strcmp(id, "mortgage")) demo_mortgage_update();
    if (!strcmp(id, "quiz")) demo_quiz_update();
}
