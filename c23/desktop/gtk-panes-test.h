#include <webkit2/webkit2.h>

static WebKitWebView *article_view(void) {
    GtkWidget *desk = find(window, "article");
    if (!desk) return NULL;
    GList *pages = gtk_container_get_children(GTK_CONTAINER(desk));
    WebKitWebView *view = NULL;
    for (GList *p = pages; p; p = p->next)
        if (WEBKIT_IS_WEB_VIEW(p->data) && gtk_widget_get_visible(p->data)) view = p->data;
    g_list_free(pages);
    return view;
}

static bool await_page(WebKitWebView *view, const char *title) {
    for (int n = 0; n < 400; ++n) {
        if (!view) view = article_view();
        if (view && !webkit_web_view_is_loading(view) && !g_strcmp0(webkit_web_view_get_title(view), title))
            return true;
        modern_idle(20);
    }
    g_printerr("Expected %s, got %s\n", title, view ? webkit_web_view_get_title(view) : "(hidden)");
    ++failures;
    return false;
}

static bool await_result(const char *message) {
    for (int n = 0; n < 100; ++n) {
        if (named_widget(window, message)) return true;
        modern_idle(20);
    }
    g_printerr("No GTK result '%s'\n", message);
    ++failures;
    return false;
}

static char *page_value;
static bool page_answered;
static void inspect_page(GObject *object, GAsyncResult *result, gpointer data) {
    (void)data;
    JSCValue *value = webkit_web_view_evaluate_javascript_finish(WEBKIT_WEB_VIEW(object), result, NULL);
    page_value = value ? jsc_value_to_string(value) : NULL;
    g_clear_object(&value);
    page_answered = true;
}

static void check_page_value(WebKitWebView *view, const char *expression, const char *expected) {
    if (!view) { CHECK(false); return; }
    page_answered = false;
    webkit_web_view_evaluate_javascript(view, expression, -1, NULL, NULL, NULL, inspect_page, NULL);
    for (int n = 0; n < 100 && !page_answered; ++n) modern_idle(20);
    if (!page_answered || g_strcmp0(page_value, expected)) {
        g_printerr("Page expected '%s', got '%s'\n", expected, page_value ? page_value : "(empty)");
        ++failures;
    }
    g_clear_pointer(&page_value, g_free);
}

static void check_local_form(void) {
    WebKitWebView *left = WEBKIT_WEB_VIEW(find(window, "reference"));
    WebKitWebView *form = WEBKIT_WEB_VIEW(find(window, "form"));
    if (!await_page(left, "Plant labels") || !await_page(form, "Plant labels")) return;
    CHECK(webkit_web_context_is_ephemeral(webkit_web_view_get_context(form)));
    CHECK(gtk_widget_get_allocated_width(GTK_WIDGET(form)) == gtk_widget_get_allocated_width(GTK_WIDGET(left)));
    click_name("Read result");
    if (!await_result("No label yet")) return;
    click_name("Type Maple");
    if (!await_result("Typed")) return;
    check_page_value(form, "document.getElementById('name').value", "Maple");
    click_name("Preview");
    if (!await_result("Clicked") || !await_result("Label updated")) return;
    click_name("Read result");
    await_result("Plant · Maple");
    check_page_value(left, "document.getElementById('name').value", "");
    check_page_value(left, "document.getElementById('result').innerText", "No label yet");
}

static void check_reading_room(void) {
    WebKitWebView *ref = WEBKIT_WEB_VIEW(find(window, "reference"));
    WebKitWebView *first = article_view();
    if (!await_page(ref, "Tide table") || !await_page(first, "Salt marsh")) return;
    CHECK(gtk_widget_get_allocated_width(GTK_WIDGET(first)) > 1.6 * gtk_widget_get_allocated_width(GTK_WIDGET(ref)));
    check_page_value(first, "getComputedStyle(document.body).backgroundColor", "rgb(237, 246, 240)");
    click_name("Focus article");
    CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == GTK_WIDGET(first));
    key(GTK_WIDGET(first), GDK_KEY_equal, GDK_CONTROL_MASK);
    CHECK(webkit_web_view_get_zoom_level(first) == 1.25);
    key(GTK_WIDGET(first), GDK_KEY_0, GDK_CONTROL_MASK);
    CHECK(webkit_web_view_get_zoom_level(first) == 1);
    click_name("Toggle inspection");
    CHECK(webkit_settings_get_enable_developer_extras(webkit_web_view_get_settings(first)));
    click_name("Toggle inspection");
    CHECK(!webkit_settings_get_enable_developer_extras(webkit_web_view_get_settings(first)));
    click_name("Float or dock");
    CHECK(gtk_widget_get_toplevel(GTK_WIDGET(first)) != window && named_widget(window, "Article floating"));
    click_name("Float or dock");
    CHECK(article_view() == first && named_widget(window, "Article docked"));
    click_name("Show or hide");
    CHECK(!article_view() && named_widget(window, "Article hidden"));
    click_name("Show or hide");
    CHECK(article_view() == first && named_widget(window, "Article visible"));
    modern_idle(200);
    click_name("Compare snapshot");
    if (!await_result("Snapshot. Compare again")) return;
    CHECK(GTK_IS_IMAGE(find(window, "article-snapshot")) && !article_view());
    click_name("Compare snapshot");
    CHECK(article_view() == first && named_widget(window, "Live article"));
    edit("Find", "driftwood", true);
    await_result("Match found");
    edit("Find", "xyz-", true);
    await_result("No match");
    tap("New tab");
    if (!await_page(article_view(), "Salt marsh")) return;
    CHECK(article_view() != first);
    tap("Close tab");
    CHECK(article_view() == first);
    check_page_value(first, "document.querySelector('a').click(); 'open'", "open");
    for (int n = 0; n < 100 && article_view() == first; ++n) modern_idle(20);
    WebKitWebView *shore = article_view();
    if (!await_page(shore, "Rocky shore")) return;
    CHECK(shore != first);
    check_page_value(shore, "document.querySelector('a').click(); 'visit'", "visit");
    if (!await_page(shore, "Salt marsh")) return;
    tap("Back");
    if (!await_page(shore, "Rocky shore")) return;
    tap("Forward");
    if (!await_page(shore, "Salt marsh")) return;
    tap("Close tab");
    CHECK(article_view() == first);
    CHECK(!gtk_widget_is_sensitive(find(window, "Close tab")));
    CHECK(!g_strcmp0(webkit_web_view_get_title(ref), "Tide table"));
}
