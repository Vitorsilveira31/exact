// The two contracts ship their own HTML. Use an ephemeral WebKit context,
// the original URL as a base for postMessage and links, and no HTTP loader.
#include <webkit2/webkit2.h>

#define PANE_BASE "http://127.0.0.1:8080"
enum { PANE_RESULT = 65536, PANE_NOTICE = 131072, PANE_LIMIT = 4 };
typedef struct {
    WebKitWebView *view;
    GtkWidget *button;
    GPtrArray *history;
    unsigned cursor;
} ArticleTab;

static struct {
    WebKitWebContext *context;
    WebKitWebView *form;
    GtkWidget *desk, *panel, *tabs, *address, *search, *back, *forward, *reload, *add, *close;
    GtkWidget *snapshot;
    ArticleTab *pages[PANE_LIMIT], *current;
    unsigned count, capture;
    int node;
    bool stopped, busy;
} panes;

static void pane_emit(int event, const char *text) {
    if (!panes.stopped && ex_event(panes.node, event, text) && !rendering) refresh();
}

static bool form_ready(void) {
    return !panes.stopped && panes.form && !webkit_web_view_is_loading(panes.form) &&
           !g_strcmp0(webkit_web_view_get_uri(panes.form), PANE_BASE "/");
}

static void form_notice(WebKitUserContentManager *manager, WebKitJavascriptResult *msg, gpointer data) {
    (void)data;
    if (!form_ready() || manager != webkit_web_view_get_user_content_manager(panes.form)) return;
    JSCValue *value = webkit_javascript_result_get_js_value(msg);
    if (!jsc_value_is_string(value)) return;
    char *text = jsc_value_to_string(value);
    if (strlen(text) <= 512) pane_emit(PANE_NOTICE, text);
    g_free(text);
}

static void form_reply(GObject *object, GAsyncResult *result, gpointer data) {
    (void)data;
    JSCValue *value = webkit_web_view_call_async_javascript_function_finish(WEBKIT_WEB_VIEW(object), result, NULL);
    panes.busy = false;
    if (form_ready()) {
        char *text = value && jsc_value_is_string(value) ? jsc_value_to_string(value) : NULL;
        pane_emit(PANE_RESULT, text ? text : "Form action failed");
        g_free(text);
    }
    g_clear_object(&value);
}

// Same isolated world, event checks and input restrictions as CheckPage.
// No script interpolation of the Contract payload or a page's reply.
static void form_action(const char *action, GVariant *args) {
    const char *selector, *text = "";
    if (!form_ready() || panes.busy || !g_variant_lookup(args, "selector", "&s", &selector) ||
        !selector[0] || selector[0] != '#' || !selector[1] || strlen(selector) > 128) return;
    g_variant_lookup(args, "text", "&s", &text);
    if (strlen(text) > 512) return;
    static const char script[] =
        "if (op !== 'read') {"
        " await new Promise(resolve=>{const {port1,port2}=new MessageChannel();"
        " port1.onmessage=()=>{port1.close();port2.close();resolve()};port2.postMessage(null)});"
        " if(navigator.userActivation.isActive) return 'Wait for user activation to end';"
        "}"
        "if(location.href !== '" PANE_BASE "/') return 'Page changed';"
        "if(!window.listening){window.listening=true;const sent=[];"
        " window.addEventListener('message', e=>{"
        " if(!e.isTrusted || e.source!==window || e.origin!==location.origin ||"
        " typeof e.data!=='string' || e.data.length>512) return;"
        " const now=performance.now();if(sent.length===8){if(now-sent[0]<1000)return;sent.shift()}"
        " sent.push(now);window.webkit.messageHandlers.labelNotice.postMessage(e.data);});}"
        "const node=document.getElementById(id);"
        "if(op==='type' && node instanceof HTMLInputElement && node.type==='text' &&"
        " !node.readOnly && node.matches(':enabled') && node.autocomplete==='off'){"
        " node.value=value;node.dispatchEvent(new Event('input',{bubbles:true}));return 'Typed'}"
        "if(op==='click' && node instanceof HTMLButtonElement && node.type==='button' &&"
        " node.matches(':enabled')){node.click();return 'Clicked'}"
        "if(op==='read' && node instanceof HTMLElement && node.getClientRects().length)"
        " return node.innerText.slice(0,4096);"
        "return 'Unsupported target';";
    GVariantBuilder vars;
    g_variant_builder_init(&vars, G_VARIANT_TYPE_VARDICT);
    g_variant_builder_add(&vars, "{sv}", "op", g_variant_new_string(action));
    g_variant_builder_add(&vars, "{sv}", "value", g_variant_new_string(text));
    g_variant_builder_add(&vars, "{sv}", "id", g_variant_new_string(selector + 1));
    GVariant *params = g_variant_ref_sink(g_variant_builder_end(&vars));
    panes.busy = true;
    webkit_web_view_call_async_javascript_function(panes.form, script, -1, params, "form-check", NULL,
                                                   NULL, form_reply, NULL);
    g_variant_unref(params);
}

static bool article_url(const char *uri) {
    return !g_strcmp0(uri, PANE_BASE "/article.html") || !g_strcmp0(uri, PANE_BASE "/shore.html");
}

static const char *article_address(ArticleTab *tab) {
    return g_ptr_array_index(tab->history, tab->cursor);
}

static void article_open(const char *uri);
static void article_load(ArticleTab *tab, const char *uri);

static gboolean pane_policy(WebKitWebView *view, WebKitPolicyDecision *decision,
                            WebKitPolicyDecisionType type, gpointer data) {
    (void)data;
    if (type == WEBKIT_POLICY_DECISION_TYPE_RESPONSE) return FALSE;
    WebKitNavigationAction *action = webkit_navigation_policy_decision_get_navigation_action(
        WEBKIT_NAVIGATION_POLICY_DECISION(decision));
    const char *uri = webkit_uri_request_get_uri(webkit_navigation_action_get_request(action));
    const char *expected = g_object_get_data(G_OBJECT(view), "loading-uri");
    // Only WebKit's navigation for our own load_html may proceed. Handle
    // links by loading fresh embedded bytes, preserving the tab history.
    if (!panes.stopped && expected && !g_strcmp0(uri, expected) &&
        type == WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION &&
        webkit_navigation_action_get_navigation_type(action) == WEBKIT_NAVIGATION_TYPE_OTHER) {
        g_object_set_data(G_OBJECT(view), "loading-uri", NULL);
        return FALSE;
    }
    bool clicked = webkit_navigation_action_get_navigation_type(action) == WEBKIT_NAVIGATION_TYPE_LINK_CLICKED;
    char *link = g_strdup(uri);
    webkit_policy_decision_ignore(decision);
    if (!panes.stopped && panes.current && view == panes.current->view && article_url(link) && clicked) {
        if (type == WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION) article_open(link);
        else article_load(panes.current, link);
    }
    g_free(link);
    return TRUE;
}

static void pane_load(WebKitWebView *view, const char *uri) {
    if (!article_url(uri) && strcmp(uri, PANE_BASE "/") && strcmp(uri, PANE_BASE "/reference.html")) return;
    const char *html = ex_page_html(uri + strlen(PANE_BASE));
    if (!*html) return;
    GString *body = g_string_new(html);
    g_string_replace(body, "<meta charset=\"utf-8\">",
        "<meta charset=\"utf-8\"><meta http-equiv=\"Content-Security-Policy\" "
        "content=\"default-src 'none';style-src 'unsafe-inline';script-src 'unsafe-inline';"
        "form-action 'none';base-uri 'none'\">", 1);
    char *style = g_strdup_printf("<style>%s</style>", ex_page_html("/notes.css"));
    g_string_replace(body, "<link rel=\"stylesheet\" href=\"notes.css\">", style, 1);
    g_free(style);
    g_object_set_data_full(G_OBJECT(view), "loading-uri", g_strdup(uri), g_free);
    webkit_web_view_load_html(view, body->str, uri);
    g_string_free(body, TRUE);
}

static void end_pane_navigation(WebKitWebView *view, WebKitLoadEvent event, gpointer data) {
    (void)data;
    if (event == WEBKIT_LOAD_COMMITTED || event == WEBKIT_LOAD_FINISHED)
        g_object_set_data(G_OBJECT(view), "loading-uri", NULL);
}

static WebKitWebView *pane_view(void) {
    if (!panes.context) panes.context = webkit_web_context_new_ephemeral();
    WebKitWebView *view = WEBKIT_WEB_VIEW(webkit_web_view_new_with_context(panes.context));
    g_signal_connect(view, "load-changed", G_CALLBACK(end_pane_navigation), NULL);
    g_signal_connect(view, "decide-policy", G_CALLBACK(pane_policy), NULL);
    gtk_widget_set_hexpand(GTK_WIDGET(view), TRUE);
    gtk_widget_set_vexpand(GTK_WIDGET(view), TRUE);
    return view;
}

static void article_bar(ArticleTab *tab) {
    if (panes.stopped || !tab) return;
    bool loading = webkit_web_view_is_loading(tab->view);
    const char *title = webkit_web_view_get_title(tab->view);
    if (!title || !*title) title = loading ? "Loading…" : "127.0.0.1";
    gtk_button_set_label(GTK_BUTTON(tab->button), title);
    if (tab != panes.current) return;
    gtk_widget_set_sensitive(panes.back, tab->cursor > 0);
    gtk_widget_set_sensitive(panes.forward, tab->cursor + 1 < tab->history->len);
    gtk_widget_set_sensitive(panes.add, panes.count < PANE_LIMIT);
    gtk_widget_set_sensitive(panes.close, panes.count > 1);
    gtk_button_set_label(GTK_BUTTON(panes.reload), loading ? "×" : "↻");
    gtk_widget_set_tooltip_text(panes.reload, loading ? "Stop" : "Reload");
    gtk_label_set_text(GTK_LABEL(panes.address), article_address(tab));
    gtk_widget_set_tooltip_text(panes.address, article_address(tab));
    pane_emit(PANE_RESULT, title);
}

static void article_changed(GObject *view, GParamSpec *param, gpointer data) {
    (void)view;
    (void)param;
    article_bar(data);
}

static void attach_article(GtkWidget *parent) {
    GtkWidget *w = GTK_WIDGET(panes.current->view);
    g_object_ref(w);
    gtk_container_remove(GTK_CONTAINER(gtk_widget_get_parent(w)), w);
    gtk_container_add(GTK_CONTAINER(parent), w);
    g_object_unref(w);
}

static void dock_article(void) {
    if (!panes.panel) return;
    attach_article(panes.desk);
    gtk_widget_destroy(panes.panel);
    panes.panel = NULL;
}

static gboolean close_panel(GtkWidget *widget, GdkEvent *event, gpointer data) {
    (void)widget;
    (void)event;
    (void)data;
    dock_article();
    pane_emit(PANE_RESULT, "Article docked");
    return TRUE;
}

static void live_article(void) {
    ++panes.capture;
    if (panes.snapshot) {
        gtk_widget_destroy(panes.snapshot);
        panes.snapshot = NULL;
        gtk_widget_show(GTK_WIDGET(panes.current->view));
    }
}

static void snapshot_ready(GObject *object, GAsyncResult *result, gpointer data) {
    cairo_surface_t *image = webkit_web_view_get_snapshot_finish(WEBKIT_WEB_VIEW(object), result, NULL);
    if (!panes.stopped && panes.capture == GPOINTER_TO_UINT(data) && panes.current &&
        panes.current->view == WEBKIT_WEB_VIEW(object)) {
        if (image) {
            dock_article();
            gtk_widget_hide(GTK_WIDGET(object));
            panes.snapshot = gtk_image_new_from_surface(image);
            set_id(panes.snapshot, "article-snapshot");
            gtk_box_pack_start(GTK_BOX(panes.desk), panes.snapshot, TRUE, TRUE, 0);
            gtk_widget_show(panes.snapshot);
            pane_emit(PANE_RESULT, "Snapshot. Compare again to return to the live article.");
        } else pane_emit(PANE_RESULT, "Snapshot unavailable");
    }
    if (image) cairo_surface_destroy(image);
}

static void article_action(const char *kind) {
    bool comparing = panes.snapshot != NULL;
    GtkWidget *w = GTK_WIDGET(panes.current->view);
    ++panes.capture;
    if (!strcmp(kind, "inspect")) {
        WebKitSettings *settings = webkit_web_view_get_settings(panes.current->view);
        bool next = !webkit_settings_get_enable_developer_extras(settings);
        webkit_settings_set_enable_developer_extras(settings, next);
        pane_emit(PANE_RESULT, next ? "Web Inspector enabled" : "Web Inspector disabled");
        return;
    }
    live_article();
    if (!strcmp(kind, "focus")) {
        gtk_widget_show(w);
        gtk_window_present(GTK_WINDOW(gtk_widget_get_toplevel(w)));
        gtk_widget_grab_focus(w);
    } else if (!strcmp(kind, "toggle")) {
        if (gtk_widget_get_visible(w)) {
            dock_article();
            gtk_widget_hide(w);
            pane_emit(PANE_RESULT, "Article hidden");
        } else {
            gtk_widget_show(w);
            pane_emit(PANE_RESULT, "Article visible");
        }
    } else if (!strcmp(kind, "float")) {
        if (panes.panel) dock_article();
        else {
            panes.panel = gtk_window_new(GTK_WINDOW_TOPLEVEL);
            gtk_window_set_title(GTK_WINDOW(panes.panel), "Reading Room");
            gtk_window_set_default_size(GTK_WINDOW(panes.panel), 400, 260);
            gtk_window_set_transient_for(GTK_WINDOW(panes.panel), GTK_WINDOW(gtk_widget_get_toplevel(w)));
            g_signal_connect(panes.panel, "delete-event", G_CALLBACK(close_panel), NULL);
            attach_article(panes.panel);
            gtk_widget_show_all(panes.panel);
        }
        pane_emit(PANE_RESULT, panes.panel ? "Article floating" : "Article docked");
    } else if (!strcmp(kind, "capture")) {
        if (comparing) pane_emit(PANE_RESULT, "Live article");
        else webkit_web_view_get_snapshot(panes.current->view, WEBKIT_SNAPSHOT_REGION_VISIBLE,
                                         WEBKIT_SNAPSHOT_OPTIONS_NONE, NULL, snapshot_ready,
                                         GUINT_TO_POINTER(panes.capture));
    }
}

static void article_select(ArticleTab *tab) {
    dock_article();
    live_article();
    panes.current = tab;
    for (unsigned i = 0; i < panes.count; ++i) {
        bool chosen = panes.pages[i] == tab;
        gtk_widget_set_visible(GTK_WIDGET(panes.pages[i]->view), chosen);
        gtk_widget_set_state_flags(panes.pages[i]->button, chosen ? GTK_STATE_FLAG_CHECKED : GTK_STATE_FLAG_NORMAL, TRUE);
    }
    gtk_widget_grab_focus(GTK_WIDGET(tab->view));
    article_bar(tab);
}

static void article_load(ArticleTab *tab, const char *uri) {
    ++panes.capture;
    if (uri) {
        if (tab->history->len) g_ptr_array_set_size(tab->history, tab->cursor + 1);
        g_ptr_array_add(tab->history, g_strdup(uri));
        tab->cursor = tab->history->len - 1;
    }
    pane_load(tab->view, article_address(tab));
}

static void switch_article(GtkButton *button, gpointer data) {
    (void)button;
    article_select(data);
}

static void article_free(gpointer data) {
    ArticleTab *tab = data;
    g_ptr_array_unref(tab->history);
    g_free(tab);
}

static void article_control(GtkButton *button, gpointer data) {
    (void)data;
    ArticleTab *tab = panes.current;
    GtkWidget *w = GTK_WIDGET(button);
    if (w == panes.add) article_open(PANE_BASE "/article.html");
    else if (w == panes.close && panes.count > 1) {
        unsigned i = 0;
        while (panes.pages[i] != tab) ++i;
        --panes.count;
        for (unsigned j = i; j < panes.count; ++j) panes.pages[j] = panes.pages[j + 1];
        article_select(panes.pages[MIN(i, panes.count - 1)]);
        g_signal_handlers_disconnect_by_data(tab->view, tab);
        g_signal_handlers_disconnect_by_data(webkit_web_view_get_find_controller(tab->view), tab);
        gtk_widget_destroy(tab->button);
        gtk_widget_destroy(GTK_WIDGET(tab->view));
    } else if (w == panes.reload && webkit_web_view_is_loading(tab->view)) webkit_web_view_stop_loading(tab->view);
    else {
        if (w == panes.back && tab->cursor > 0) --tab->cursor;
        if (w == panes.forward && tab->cursor + 1 < tab->history->len) ++tab->cursor;
        article_load(tab, NULL);
    }
}

static void article_find(GtkEntry *entry, gpointer data) {
    (void)data;
    const char *query = gtk_entry_get_text(entry);
    WebKitFindController *find = webkit_web_view_get_find_controller(panes.current->view);
    if (*query) webkit_find_controller_search(find, query, WEBKIT_FIND_OPTIONS_CASE_INSENSITIVE |
                                               WEBKIT_FIND_OPTIONS_WRAP_AROUND, 1024);
    else webkit_find_controller_search_finish(find);
}

static void article_found(WebKitFindController *find, guint count, gpointer data) {
    (void)find;
    if (data == panes.current) pane_emit(PANE_RESULT, count ? "Match found" : "No match");
}

static void article_missing(WebKitFindController *find, gpointer data) {
    article_found(find, 0, data);
}

static gboolean article_key(GtkWidget *w, GdkEventKey *event, gpointer data) {
    ArticleTab *tab = data;
    if (!(event->state & GDK_CONTROL_MASK) || tab != panes.current || !gtk_widget_get_visible(w)) return FALSE;
    guint key = event->keyval;
    GtkWidget *button = NULL;
    if (key == GDK_KEY_bracketleft) button = panes.back;
    else if (key == GDK_KEY_bracketright) button = panes.forward;
    else if (key == GDK_KEY_r) button = panes.reload;
    else if (panes.panel) return FALSE;
    else if (key == GDK_KEY_t) button = panes.add;
    else if (key == GDK_KEY_w) button = panes.close;
    else if (key == GDK_KEY_f) gtk_widget_grab_focus(panes.search);
    else if (key >= GDK_KEY_1 && key < GDK_KEY_1 + panes.count) article_select(panes.pages[key - GDK_KEY_1]);
    else if (key == GDK_KEY_equal || key == GDK_KEY_minus || key == GDK_KEY_0) {
        double level = webkit_web_view_get_zoom_level(tab->view);
        level = key == GDK_KEY_0 ? 1 : level + (key == GDK_KEY_equal ? .25 : -.25);
        webkit_web_view_set_zoom_level(tab->view, CLAMP(level, .25, 5.0));
    } else return FALSE;
    if (button && gtk_widget_get_sensitive(button)) gtk_button_clicked(GTK_BUTTON(button));
    return TRUE;
}

static void article_open(const char *uri) {
    if (panes.count == PANE_LIMIT) {
        pane_emit(PANE_RESULT, "Close a tab before opening another article");
        return;
    }
    ArticleTab *tab = g_new0(ArticleTab, 1);
    panes.pages[panes.count++] = tab;
    tab->view = pane_view();
    tab->history = g_ptr_array_new_with_free_func(g_free);
    tab->button = gtk_button_new_with_label("Loading…");
    gtk_box_pack_start(GTK_BOX(panes.tabs), tab->button, TRUE, TRUE, 0);
    gtk_widget_show(tab->button);
    gtk_box_pack_start(GTK_BOX(panes.desk), GTK_WIDGET(tab->view), TRUE, TRUE, 0);
    g_object_set_data_full(G_OBJECT(tab->view), "article", tab, article_free);
    g_signal_connect(tab->button, "clicked", G_CALLBACK(switch_article), tab);
    g_signal_connect(tab->view, "notify::title", G_CALLBACK(article_changed), tab);
    g_signal_connect(tab->view, "notify::is-loading", G_CALLBACK(article_changed), tab);
    g_signal_connect(tab->view, "key-press-event", G_CALLBACK(article_key), tab);
    WebKitFindController *find = webkit_web_view_get_find_controller(tab->view);
    g_signal_connect(find, "found-text", G_CALLBACK(article_found), tab);
    g_signal_connect(find, "failed-to-find-text", G_CALLBACK(article_missing), tab);
    article_load(tab, uri);
    // Defer the first status emission until the complete GTK tree exists.
    if (panes.count == 1) panes.current = tab;
    else article_select(tab);
}

static GtkWidget *article_button(GtkWidget *row, const char *id, const char *glyph) {
    GtkWidget *w = gtk_button_new_with_label(glyph);
    set_id(w, id);
    gtk_widget_set_tooltip_text(w, id);
    atk_object_set_name(gtk_widget_get_accessible(w), id);
    gtk_box_pack_start(GTK_BOX(row), w, FALSE, FALSE, 0);
    g_signal_connect(w, "clicked", G_CALLBACK(article_control), NULL);
    return w;
}

static GtkWidget *reading_desk(const char *src) {
    panes.desk = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    panes.tabs = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 1);
    gtk_box_set_homogeneous(GTK_BOX(panes.tabs), TRUE);
    gtk_box_pack_start(GTK_BOX(panes.desk), top, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(top), panes.tabs, TRUE, TRUE, 0);
    panes.add = article_button(top, "New tab", "+");
    panes.close = article_button(top, "Close tab", "×");
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_box_pack_start(GTK_BOX(panes.desk), row, FALSE, FALSE, 0);
    panes.back = article_button(row, "Back", "‹");
    panes.forward = article_button(row, "Forward", "›");
    panes.reload = article_button(row, "Reload", "↻");
    panes.address = gtk_label_new("");
    gtk_label_set_ellipsize(GTK_LABEL(panes.address), PANGO_ELLIPSIZE_MIDDLE);
    gtk_box_pack_start(GTK_BOX(row), panes.address, TRUE, TRUE, 0);
    panes.search = gtk_search_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(panes.search), 10);
    gtk_entry_set_placeholder_text(GTK_ENTRY(panes.search), "Find");
    set_id(panes.search, "Find");
    g_signal_connect(panes.search, "activate", G_CALLBACK(article_find), NULL);
    gtk_box_pack_start(GTK_BOX(row), panes.search, FALSE, FALSE, 0);
    article_open(src);
    return panes.desk;
}

static void pane_layout(GtkWidget *row, GtkAllocation *a, gpointer data) {
    (void)row;
    int first = GPOINTER_TO_INT(data);
    int x = a->x;
    for (int i = first; i <= first + 1; ++i) {
        if (i >= ex_count() || !widgets[i] || !gtk_widget_get_visible(widgets[i])) return;
        int width = lround(a->width * g_ascii_strtod(property(i, "width"), NULL) / 100);
        GtkAllocation rect = {x, a->y, MAX(1, width), a->height};
        gtk_widget_size_allocate(widgets[i], &rect);
        x += width + ex_gap(ex_parent(first));
    }
}

static void pane_destroying(GtkWidget *root, gpointer data) {
    (void)root;
    (void)data;
    panes.stopped = true;
}

static GtkWidget *pane_widget(int i) {
    const char *tag = ex_tag(i);
    bool reference = !strcmp(tag, "reference-page");
    bool article = !strcmp(tag, "article-pane");
    if (!reference && !article && strcmp(tag, "check-page")) return NULL;
    const char *src = property(i, "src");
    if (reference) {
        GtkWidget *main = gtk_widget_get_toplevel(widgets[0]);
        g_signal_connect(main, "destroy", G_CALLBACK(pane_destroying), NULL);
        gtk_window_set_default_size(GTK_WINDOW(main), 960, 580);
        g_signal_connect_after(widgets[ex_parent(i)], "size-allocate", G_CALLBACK(pane_layout), GINT_TO_POINTER(i));
    } else panes.node = i;
    if (article) return reading_desk(src);
    WebKitWebView *view = pane_view();
    if (!reference) {
        panes.form = view;
        WebKitUserContentManager *manager = webkit_web_view_get_user_content_manager(view);
        g_signal_connect(manager, "script-message-received::labelNotice", G_CALLBACK(form_notice), NULL);
        webkit_user_content_manager_register_script_message_handler_in_world(manager, "labelNotice", "form-check");
    }
    pane_load(view, src);
    return GTK_WIDGET(view);
}

static void pane_actions(void) {
    while (*ex_effect_kind()) {
        char *action = g_strdup(ex_effect_kind());
        GVariant *args = g_variant_parse(G_VARIANT_TYPE("a{ss}"), ex_effect_args(), NULL, NULL, NULL);
        ex_effect_pop();
        const char *target;
        if (args && g_variant_lookup(args, "target", "&s", &target)) {
            if (panes.form && !strcmp(target, "form")) form_action(action, args);
            else if (panes.current && !strcmp(target, "article")) article_action(action);
        }
        g_clear_pointer(&args, g_variant_unref);
        g_free(action);
    }
}

static void stop_panes(void) {
    panes.stopped = true;
    if (panes.panel) gtk_widget_destroy(panes.panel);
    g_clear_object(&panes.context);
}
