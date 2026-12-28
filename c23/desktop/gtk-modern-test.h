#ifdef EX_HTTP_HOST
extern void drain_photos(void);
GdkPixbuf *test_photo(const char *url) {
    if (g_str_has_suffix(url, "/fail")) return NULL;
    if (g_str_has_suffix(url, "/slow")) g_usleep(100000);
    GdkPixbuf *p = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, 40, 20);
    gdk_pixbuf_fill(p, 0x0000ffff);
    GdkPixbuf *stripe = gdk_pixbuf_new_subpixbuf(p, 10, 0, 20, 20);
    gdk_pixbuf_fill(stripe, 0xff0000ff);
    g_object_unref(stripe);
    return p;
}
#endif

static GtkWidget *named_widget(GtkWidget *w, const char *value) {
    if (!gtk_widget_get_visible(w)) return NULL;
    if (GTK_IS_LABEL(w) && strstr(gtk_label_get_text(GTK_LABEL(w)), value)) return w;
    if (GTK_IS_ENTRY(w) && !g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(w)), value)) return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *result = NULL;
    for (GList *p = children; p && !result; p = p->next) result = named_widget(p->data, value);
    g_list_free(children);
    return result;
}

static GtkWidget *named_button(const char *name) {
    GtkWidget *label = named_widget(window, name);
    GtkWidget *button = label ? gtk_widget_get_ancestor(label, GTK_TYPE_BUTTON) : NULL;
    if (!button) {
        g_printerr("Missing button %s\n", name);
        ++failures;
    }
    return button;
}

static void click_name(const char *name) {
    GtkWidget *button = named_button(name);
    if (button) gtk_button_clicked(GTK_BUTTON(button));
}

static void modern_idle(int ms) {
    bool done = false;
    g_timeout_add(ms, expire, &done);
    while (!done) g_main_context_iteration(NULL, TRUE);
    gtk_container_check_resize(GTK_CONTAINER(window));
}

static void check_alerts(void) {
    tap("open");
    CHECK(find(window, "alert") && named_widget(window, "Remove item?"));
    tap("keep");
    text("state", "keep|1");
    tap("open");
    tap("remove");
    text("state", "remove|2");
    tap("widen");
    click_name("Disable action");
    tap("open");
    CHECK(!gtk_widget_get_sensitive(find(window, "remove")));
    CHECK(named_widget(window, "Another action"));
    tap("cancel");
    tap("open-guarded");
    CHECK(find(window, "guarded"));
    key(window, GDK_KEY_Escape, 0);
    text("cancels", "cancels:1");
    CHECK(find(window, "guarded"));
    click_name("Done guarded");
    tap("open-sheet");
    modern_idle(50);
    GtkWidget *sheet = find(window, "sheet");
    CHECK(sheet && gtk_widget_get_allocated_height(sheet) == 240);
    click_name("Resize");
    modern_idle(50);
    CHECK(sheet && gtk_widget_get_allocated_height(sheet) == 288);
    tap("close-sheet");
    text("state", "remove|5");
}

static void check_appearance(void) {
    GtkWidget *faded = find(window, "faded");
    CHECK(gtk_widget_get_opacity(faded) == 0);
    tap("transparent-hit");
    text("count", "1");
    tap("restored");
    text("count", "2");
    GtkWidget *blocked = find(window, "inherited-none");
    GdkEventButton press = {.type=GDK_BUTTON_PRESS, .button=GDK_BUTTON_PRIMARY};
    gboolean handled = FALSE;
    g_signal_emit_by_name(blocked, "button-press-event", &press, &handled);
    CHECK(handled && !(gtk_widget_get_state_flags(blocked) & GTK_STATE_FLAG_ACTIVE));
    GtkWidget *disabled = find(window, "styled-disabled");
    CHECK(!gtk_widget_get_sensitive(disabled));
    CHECK(gtk_widget_get_opacity(disabled) > .39 && gtk_widget_get_opacity(disabled) < .41);
    tap("toggle-disabled");
    CHECK(gtk_widget_get_sensitive(disabled));
    tap("styled-disabled");
    text("count", "3");
    GtkWidget *peak = named_widget(window, "Peaks");
    GtkWidget *list = gtk_widget_get_ancestor(peak, GTK_TYPE_SCROLLED_WINDOW);
    GtkAdjustment *y = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(list));
    gtk_adjustment_set_value(y, 60);
    GtkWidget *pin = gtk_widget_get_ancestor(list, GTK_TYPE_OVERLAY);
    CHECK(pin && gtk_widget_get_visible(child_at(pin, 1)));
    GtkWidget *snap = find(window, "snap");
    GtkScrolledWindow *scroll = GTK_SCROLLED_WINDOW(gtk_widget_get_ancestor(snap, GTK_TYPE_SCROLLED_WINDOW));
    GtkAdjustment *x = gtk_scrolled_window_get_hadjustment(scroll);
    gtk_adjustment_set_value(x, 178);
    modern_idle(180);
    CHECK(gtk_adjustment_get_value(x) == 200);
    tap("advance");
    CHECK(gtk_widget_get_opacity(faded) > .49 && gtk_widget_get_opacity(faded) < .51);
    CHECK(pin && !gtk_widget_get_visible(child_at(pin, 1)));
    gtk_adjustment_set_value(x, 171);
    modern_idle(200);
    CHECK(gtk_adjustment_get_value(x) == 182);
    GtkWidget *label = named_widget(window, "Valleys");
    GtkWidget *hover = gtk_widget_get_ancestor(label, GTK_TYPE_EVENT_BOX);
    CHECK(hover);
    if (hover) {
        GdkEventCrossing event = {.type = GDK_ENTER_NOTIFY};
        g_signal_emit_by_name(hover, "enter-notify-event", &event, &handled);
        CHECK(!named_widget(window, "Water"));
        event.type = GDK_LEAVE_NOTIFY;
        g_signal_emit_by_name(hover, "leave-notify-event", &event, &handled);
        CHECK(named_widget(window, "Water"));
    }
    tap("advance");
    CHECK(gtk_widget_get_opacity(faded) == 1);
}

static void check_fields(void) {
    GtkEntry *name = GTK_ENTRY(find(window, "name"));
    GtkEntry *draft = GTK_ENTRY(named_widget(window, "Draft"));
    CHECK(name && draft);
    if (!name || !draft) return;
    CHECK(!strcmp(gtk_entry_get_placeholder_text(name), "Your name"));
    CHECK(gtk_entry_get_input_hints(name) == (GTK_INPUT_HINT_UPPERCASE_WORDS | GTK_INPUT_HINT_WORD_COMPLETION));
    g_signal_emit_by_name(name, "activate");
    CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == find(window, "tinted"));
    gtk_entry_set_text(draft, "draft");
    tap("advance");
    CHECK(!strcmp(gtk_entry_get_placeholder_text(name), "Full name"));
    CHECK(gtk_entry_get_input_purpose(name) == GTK_INPUT_PURPOSE_EMAIL);
    CHECK(gtk_entry_get_input_hints(name) == GTK_INPUT_HINT_NO_SPELLCHECK);
    CHECK(gtk_entry_get_icon_name(draft, GTK_ENTRY_ICON_PRIMARY));
    CHECK(!strcmp(gtk_entry_get_text(draft), "draft"));
    tap("advance");
    CHECK(!*gtk_entry_get_placeholder_text(name));
    CHECK(!gtk_entry_get_icon_name(draft, GTK_ENTRY_ICON_PRIMARY));
    CHECK(gtk_entry_get_input_hints(name) == (GTK_INPUT_HINT_UPPERCASE_SENTENCES | GTK_INPUT_HINT_WORD_COMPLETION));
    CHECK(!strcmp(gtk_entry_get_placeholder_text(GTK_ENTRY(find(window, "tinted"))), "Hint"));
}

static void check_apple_text(void) {
    GtkLabel *title = GTK_LABEL(find(window, "title"));
    CHECK(gtk_label_get_lines(title) == 2 && gtk_label_get_ellipsize(title) == PANGO_ELLIPSIZE_END);
    CHECK(pango_layout_is_ellipsized(gtk_label_get_layout(title)));
    CHECK(gtk_widget_get_allocated_height(find(window, "no-definition")) ==
          gtk_widget_get_allocated_height(find(window, "long-definition")));
    // Two inherited line heights reserve space even on an empty label.
    CHECK(gtk_widget_get_allocated_height(find(window, "no-definition")) >= 48);
    CHECK(gtk_widget_get_allocated_height(find(window, "caption")) >= 24);
    CHECK(gtk_widget_get_allocated_width(find(window, "first")) +
          gtk_widget_get_allocated_width(find(window, "second")) + 8 == 280);
    text("normal", "Natural spacing");
    text("pre-wrap", "  Preserved   spacing  ");
    CHECK(!gtk_label_get_line_wrap(GTK_LABEL(find(window, "nowrap"))));
    CHECK(gtk_widget_get_opacity(find(window, "opacity")) < .51);
    CHECK(!gtk_widget_get_sensitive(find(window, "disabled")));
    // A selectable label keeps native selection painting and offsets.
    GtkWidget *underlined = find(window, "underline");
    GtkLabel *label = GTK_LABEL(underlined);
    gtk_label_set_selectable(label, TRUE);
    gtk_label_select_region(label, 1, 5);
    gtk_container_check_resize(GTK_CONTAINER(window));
    (void)pixel(underlined, 10, 10);
    int start, end;
    CHECK(gtk_label_get_selection_bounds(label, &start, &end) && start == 1 && end == 5);
}

static void check_apple_vectors(void) {
    GtkWidget *search = find(window, "search");
    CHECK(GTK_IS_IMAGE(search));
    CHECK(pixel(search, 22, 8) == 0x0000ff);
    CHECK(pixel(find(window, "plus"), 12, 12) == 0x123456 || pixel(find(window, "plus"), 12, 12) == 0xabcdef);
    CHECK(pixel(find(window, "filled"), 24, 24) == 0x346789 || pixel(find(window, "filled"), 24, 24) == 0xfedcba);
    tap("icon-button");
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(pixel(search, 22, 8) == 0xff0000);
    text("status", "Pressed");
    tap("disable");
    GtkWidget *button = find(window, "disabled-button");
    CHECK(!gtk_widget_get_sensitive(button));
    CHECK(gtk_widget_get_opacity(button) > .44 && gtk_widget_get_opacity(button) < .46);
    tap("disable");
    CHECK(gtk_widget_get_sensitive(button) && gtk_widget_get_opacity(button) == 1);
    tap("unrelated");
    text("ticks", "1");
    text("status", "Pressed");
    CHECK(find(window, "row-icon-7"));
}

static void tab_button(const char *name, bool selected) {
    GtkWidget *w = named_button(name);
    if (!w) return;
    GtkStyleContext *style = gtk_widget_get_style_context(w);
    CHECK(gtk_style_context_has_class(style, "native"));
    CHECK(gtk_style_context_has_class(style, "suggested-action") == selected);
    CHECK(gtk_widget_get_allocated_height(w) == 44);
}

static void check_product_tabs(void) {
    GtkWidget *body = find(window, "panel");
    CHECK(body && named_widget(body, "A waxed canvas tote."));
    tab_button("Details", true);
    tab_button("Reviews", false);
    key(named_button("Details"), GDK_KEY_Right, 0);
    tab_button("Details", false);
    tab_button("Reviews", true);
    CHECK(named_widget(body, "4.8 from 210 reviews."));
    click_name("Stock");
    CHECK(named_widget(body, "12 in stock."));
    click_name("Reviews");
    CHECK(named_widget(body, "4.8 from 210 reviews."));
    tab_button("All", true);
    click_name("Open");
    tab_button("All", false);
    tab_button("Open", true);
    CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(named_button("Open"))));
    tab_button("Sort by price", false);
    click_name("Sort by price");
    tab_button("Sort by price", true);
    CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(named_button("Sort by price"))));
    click_name("Reload");
    GtkWidget *row = gtk_widget_get_parent(body);
    GtkWidget *spinner = child_at(child_at(row, 2), 0);
    gboolean active = FALSE;
    CHECK(GTK_IS_SPINNER(spinner));
    g_object_get(spinner, "active", &active, NULL);
    CHECK(active);
    GtkWidget *progress = child_at(child_at(row, 2), 1);
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(pixel(progress, 10, 1) != pixel(progress, 200, 1));
    CHECK(GTK_IS_PROGRESS_BAR(progress) && gtk_progress_bar_get_fraction(GTK_PROGRESS_BAR(progress)) == .4);
    click_name("Upload more");
    CHECK(GTK_IS_PROGRESS_BAR(progress) && gtk_progress_bar_get_fraction(GTK_PROGRESS_BAR(progress)) == .8);
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(pixel(progress, 252, 1) == pixel(progress, 10, 1));
    CHECK(pixel(progress, 253, 1) != pixel(progress, 10, 1));
    click_name("Hide promo");
    GtkWidget *promo = named_widget(window,"Free shipping this week");
    CHECK(atk_object_get_role(gtk_widget_get_accessible(promo)) == ATK_ROLE_REDUNDANT_OBJECT);
    CHECK(!*atk_object_get_name(gtk_widget_get_accessible(promo)));
    click_name("Delete item");
    CHECK(named_widget(window, "This cannot be undone."));
    click_name("Cancel");
    CHECK(!named_widget(window, "This cannot be undone."));
}

// Compare a partially visible text run with native Pango drawn directly
// into a surface the size of the viewport, without GtkViewport's cache.
static void check_clipped_text(GtkWidget *label) {
    GtkWidget *port = gtk_widget_get_ancestor(label, GTK_TYPE_VIEWPORT);
    if (!port) { CHECK(false); return; }
    GtkAdjustment *scroll = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(port));
    double start = gtk_adjustment_get_value(scroll);
    GtkAllocation box;
    int x, y, dx, dy;
    gtk_widget_get_allocation(label, &box);
    gtk_label_get_layout_offsets(GTK_LABEL(label), &dx, &dy);
    PangoLayout *layout = gtk_label_get_layout(GTK_LABEL(label));
    PangoRectangle ink;
    pango_layout_get_pixel_extents(layout, &ink, NULL);
    CHECK(gtk_widget_translate_coordinates(label, port, 0, 0, &x, &y));
    int end = gtk_widget_get_allocated_height(port);
    int visible = dy - box.y + ink.y + 3;
    gtk_adjustment_set_value(scroll, start + y + visible - end);
    CHECK(gtk_widget_translate_coordinates(label, port, 0, 0, &x, &y) && end - y == visible);
    int scale = gtk_widget_get_scale_factor(label);
    cairo_surface_t *direct = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, box.width * scale, visible * scale);
    cairo_surface_t *widget = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, box.width * scale, box.height * scale);
    cairo_surface_set_device_scale(direct, scale, scale);
    cairo_surface_set_device_scale(widget, scale, scale);
    cairo_t *cr = cairo_create(direct);
    gtk_render_layout(gtk_widget_get_style_context(label), cr, dx - box.x, dy - box.y, layout);
    cairo_destroy(cr);
    cr = cairo_create(widget);
    gtk_widget_draw(label, cr);
    cairo_destroy(cr);
    cairo_surface_flush(direct);
    cairo_surface_flush(widget);
    CHECK(!memcmp(cairo_image_surface_get_data(direct), cairo_image_surface_get_data(widget),
                  (size_t)cairo_image_surface_get_stride(direct) * visible * scale));
    cairo_surface_destroy(direct);
    cairo_surface_destroy(widget);
    gtk_adjustment_set_value(scroll, start);
}

// Compare a rewrapped paragraph with Pango painted in the two bands
// meeting at the end of the scrollbar's changed thumb. Use a separate
// surface for the reference so every row of pixels is checked.
static void check_wrapped_text(GtkWidget *label, int boundary) {
    GtkAllocation box;
    int x, y;
    gtk_widget_get_allocation(label, &box);
    gtk_label_get_layout_offsets(GTK_LABEL(label), &x, &y);
    int scale = gtk_widget_get_scale_factor(label);
    cairo_surface_t *frames[2];
    for (int i = 0; i < 2; ++i) {
        frames[i] = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, box.width * scale, box.height * scale);
        cairo_surface_set_device_scale(frames[i], scale, scale);
        cairo_t *cr = cairo_create(frames[i]);
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_paint(cr);
        if (i) gtk_widget_draw(label, cr);
        else {
            int edges[] = {0, boundary, box.height};
            for (int j = 0; j < 2; ++j) {
                cairo_save(cr);
                cairo_rectangle(cr, 0, edges[j], box.width, edges[j + 1] - edges[j]);
                cairo_clip(cr);
                gtk_render_layout(gtk_widget_get_style_context(label), cr, x - box.x, y - box.y,
                                  gtk_label_get_layout(GTK_LABEL(label)));
                cairo_restore(cr);
            }
        }
        cairo_destroy(cr);
        cairo_surface_flush(frames[i]);
    }
    CHECK(!memcmp(cairo_image_surface_get_data(frames[0]), cairo_image_surface_get_data(frames[1]),
                  (size_t)cairo_image_surface_get_stride(frames[0]) * box.height * scale));
    for (int i = 0; i < 2; ++i) cairo_surface_destroy(frames[i]);
}

static void check_tier2(void) {
    GtkWidget *paragraph = named_widget(window, "Inline runs: bold, serif italic");
    CHECK(paragraph && gtk_label_get_selectable(GTK_LABEL(paragraph)));
    if (!paragraph) return;
    GtkWidget *column = gtk_widget_get_parent(paragraph);
    GtkWidget *title = named_widget(window, "Balanced headlines");
    GtkWidget *port = gtk_widget_get_ancestor(paragraph, GTK_TYPE_VIEWPORT);
    CHECK(title && port);
    if (!title || !port) return;
    int old_width, old_height;
    gtk_window_get_size(GTK_WINDOW(window), &old_width, &old_height);
    gtk_window_resize(GTK_WINDOW(window), 390, 810);
    modern_idle(240);
    GtkAdjustment *scroll = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(port));
    double page = gtk_adjustment_get_page_size(scroll);
    int thumb = (int)(page * page / gtk_adjustment_get_upper(scroll)) - 2;
    const char *buttons[] = {"190 pt", "270 pt", "330 pt"};
    for (size_t i = 0; i < G_N_ELEMENTS(buttons); ++i) {
        click_name(buttons[i]);
        modern_idle(50);
        if (i == 0) {
            int left, top;
            CHECK(gtk_widget_translate_coordinates(title, port, 0, 0, &left, &top));
            CHECK(thumb > top && thumb < top + gtk_widget_get_allocated_height(title));
            bool full = !g_strcmp0(g_getenv("GSK_DEBUG"), "full-redraw");
            check_wrapped_text(title, full ? 0 : thumb - top);
            gtk_window_resize(GTK_WINDOW(window), old_width, old_height);
            modern_idle(160);
            check_clipped_text(paragraph);
        }
        if (gtk_widget_get_allocated_width(column) != atoi(buttons[i])) {
            ++failures;
            g_printerr("Column %s got %d px\n", buttons[i], gtk_widget_get_allocated_width(column));
        }
    }
    CHECK(named_widget(window, "330 pt · Long-press"));
    GtkWidget *rtl = named_widget(window, "يدعم");
    CHECK(rtl && gtk_widget_get_direction(rtl) == GTK_TEXT_DIR_RTL);
}

static void check_meter(void) {
    GtkWidget *meter = find(window, "meter");
    CHECK(meter && gtk_widget_get_allocated_height(meter) == 48);
    if (!meter) return;
    int width = gtk_widget_get_allocated_width(meter);
    int x, y;
    CHECK(gtk_widget_translate_coordinates(meter, window, 0, 0, &x, &y));
    CHECK(x == 24 && y == gtk_widget_get_allocated_height(window) / 2 - 81);
    CHECK(pixel(meter, width * .35, 24) == 0x28b45a && pixel(meter, width * .45, 24) == 0xcccccc);
    tap("low");
    text("level", "Level 0.25");
    GdkEventButton press = {.type=GDK_BUTTON_PRESS, .button=1};
    gboolean handled = FALSE;
    g_signal_emit_by_name(meter, "button-press-event", &press, &handled);
    CHECK(handled);
    text("taps", "Taps 1");
    GtkGesture *zoom = g_object_get_data(G_OBJECT(meter), "zoom");
    CHECK(zoom);
    if (!zoom) return;
    g_signal_emit_by_name(zoom, "begin", NULL);
    g_signal_emit_by_name(zoom, "scale-changed", 1.5);
    g_signal_emit_by_name(zoom, "scale-changed", 2.25);
    g_signal_emit_by_name(zoom, "scale-changed", 3.375);
    text("zoom", "Zoom 3.4");
    CHECK(!strcmp(atk_object_get_description(gtk_widget_get_accessible(meter)), "25 percent"));
    tap("high");
    gtk_container_check_resize(GTK_CONTAINER(window));
    CHECK(pixel(meter, width - 5, 24) == 0x28b45a);
    g_signal_emit_by_name(zoom, "scale-changed", .01);
    text("zoom", "Zoom 1");
}

#if defined(EX_HTTP_HOST) && defined(EX_LIST_HOST)
extern guint active_timeout(int i);
static gint answered, searched, second_page, unexpected;
static gint64 search_origin;

long test_page(const char *url, curl_write_callback write_chunk, void *target) {
    if (g_str_has_prefix(url, "https://list.example/search/")) {
        if (strcmp(url, "https://list.example/search/blue") ||
            g_get_monotonic_time() - search_origin < 295000) g_atomic_int_inc(&unexpected);
        g_atomic_int_inc(&searched);
        char empty[] = "{\"rows\":[]}";
        return write_chunk(empty, 1, strlen(empty), target) == strlen(empty) ? 200 : 0;
    }
    int start = 0;
    if (!strcmp(url, "https://list.example/rows/1")) {
        gint64 deadline = g_get_monotonic_time() + 10000000;
        while (!g_atomic_int_get(&answered) && g_get_monotonic_time() < deadline) g_usleep(10000);
    } else if (!strcmp(url, "https://list.example/rows/2")) {
        start = 30;
        g_atomic_int_inc(&second_page);
    } else {
        g_atomic_int_inc(&unexpected);
        return 404;
    }
    GString *out = g_string_new(start ? "{\"last\":true,\"rows\":[" : "{\"last\":false,\"rows\":[");
    for (int i = start; i < start + 30; ++i)
        g_string_append_printf(out, "%s{\"id\":\"%d\",\"title\":\"Tile %d\"}", i == start ? "" : ",", i, i);
    g_string_append(out, "]}");
    bool ok = write_chunk(out->str, 1, out->len, target) == out->len;
    g_string_free(out, TRUE);
    return ok ? 200 : 0;
}

static void check_apple_list(void) {
    int width, height;
    gtk_window_get_default_size(GTK_WINDOW(window), &width, &height);
    CHECK(width == 540 && height == 480);
    GtkWidget *search = find(window, "search");
    CHECK(GTK_IS_ENTRY(search) && gtk_window_get_focus(GTK_WINDOW(window)) != search);
    if (search) {
        gtk_widget_grab_focus(search);
        CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == search);
    }
    GtkWidget *rows = find(window, "rows");
    CHECK(GTK_IS_LAYOUT(rows));
    if (!GTK_IS_LAYOUT(rows)) return;
    text("state", "0|2|false|0");
    edit("search", "bl", FALSE);
    guint original = active_timeout(0);
    search_origin = g_get_monotonic_time();
    edit("search", "blue", FALSE);
    CHECK(original && active_timeout(0) && original != active_timeout(0));
    CHECK(g_atomic_int_get(&searched) == 0);
    for (int n = 0; !g_atomic_int_get(&searched) && n < 100; ++n) modern_idle(20);
    CHECK(g_atomic_int_get(&searched) == 1);
    edit("search", "cancel", FALSE);
    tap("close-search");
    CHECK(!find(window, "search") && !active_timeout(0));
    g_atomic_int_set(&answered, 1);
    drain_requests();
    modern_idle(50);
    text("row-0", "Tile 0");
    CHECK(!find(window, "row-29"));
    key(rows, GDK_KEY_End, 0);
    // Reach-end is an idle callback. A busy main loop can still have
    // no HTTP work to drain when the second End would otherwise fire.
    for (int n = 0; !g_atomic_int_get(&second_page) && n < 100; ++n) modern_idle(20);
    drain_requests();
    text("state", "60|3|true|1");
    key(rows, GDK_KEY_End, 0);
    modern_idle(350);
    drain_requests();
    text("row-59", "Tile 59");
    CHECK(!find(window, "row-0"));
    CHECK(g_atomic_int_get(&second_page) == 1);
    CHECK(g_atomic_int_get(&searched) == 1 && g_atomic_int_get(&unexpected) == 0);
}
#endif

static void check_modern_navigation(void) {
    GtkWidget *header = gtk_window_get_titlebar(GTK_WINDOW(window));
    CHECK(GTK_IS_HEADER_BAR(header));
    CHECK(!g_strcmp0(gtk_window_get_title(GTK_WINDOW(window)), "Hello"));
    GtkWidget *back = NULL;
    if (header) {
        GList *buttons = gtk_container_get_children(GTK_CONTAINER(header));
        for (GList *it = buttons; it; it = it->next)
            if (GTK_IS_BUTTON(it->data) && !g_strcmp0(gtk_button_get_label(it->data), "Back"))
                back = it->data;
        g_list_free(buttons);
    }
    CHECK(GTK_IS_BUTTON(back) && !gtk_widget_get_visible(back));
    GtkWidget *details = find(window, "detail"), *external = find(window, "external");
    CHECK(GTK_IS_LINK_BUTTON(details) && GTK_IS_LINK_BUTTON(external));
    CHECK(!strcmp(gtk_link_button_get_uri(GTK_LINK_BUTTON(external)), "https://example.com"));
    CHECK(named_widget(window, "Home"));
    int x = 0, y = 0;
    CHECK(gtk_widget_translate_coordinates(details, window, 0, 0, &x, &y));
    tap("detail");
    text("detail-moves", "1 move");
    CHECK(!named_widget(window, "Home") && named_widget(window, "Detail screen"));
    GtkWidget *ready = find(window, "detail-ready");
    CHECK(ready);
    if (ready) {
        GtkWidget *bar = gtk_widget_get_parent(ready);
        CHECK(!find(bar, "back"));
        CHECK(gtk_orientable_get_orientation(GTK_ORIENTABLE(bar)) == GTK_ORIENTATION_VERTICAL);
        int width, height;
        gtk_widget_get_size_request(ready, &width, &height);
        CHECK(width == 34 && height == width && gtk_widget_get_halign(ready) == GTK_ALIGN_START);
    }
    CHECK(back && gtk_widget_get_visible(back));
    if (back) gtk_button_clicked(GTK_BUTTON(back));
    else tap("back");
    CHECK(back && !gtk_widget_get_visible(back));
    CHECK(named_widget(window, "Home") && !named_widget(window, "Detail screen"));
    tap("chrome");
    tap("cover");
    tap("pad");
    tap("chrome");
    modern_idle(80);
    CHECK(!named_widget(window, "Home"));
    int after;
    CHECK(gtk_widget_translate_coordinates(details, window, 0, 0, &x, &after) && after < y);
    tap("reset");
    tap("detail");
    text("detail-moves", "2 moves");
    key(window, GDK_KEY_Left, GDK_MOD1_MASK);
    modern_idle(70);
    GtkWidget *body = find(window, "home-body");
    GtkScrolledWindow *scroll = GTK_SCROLLED_WINDOW(gtk_widget_get_ancestor(body, GTK_TYPE_SCROLLED_WINDOW));
    GtkAdjustment *a = gtk_scrolled_window_get_vadjustment(scroll);
    gtk_adjustment_set_value(a, 240);
    modern_idle(40);
    CHECK(gtk_widget_translate_coordinates(details, window, 0, 0, &x, &after) && after < 0);
    GtkWidget *home = named_widget(window, "Home");
    CHECK(gtk_widget_translate_coordinates(home, window, 0, 0, &x, &after) && after >= 0);
    gtk_adjustment_set_value(a, 0);
    tap("sheet");
    modern_idle(70);
    GtkWidget *reload = find(window, "sheet-reload");
    CHECK(reload && !strcmp(ex_detents(), "medium large"));
    if (!reload) return;
    GtkWidget *frame = gtk_widget_get_ancestor(gtk_widget_get_parent(find(window, "sheet-body")), GTK_TYPE_SCROLLED_WINDOW);
    CHECK(frame);
    tap("sheet-reload");
    CHECK(!find(window, "sheet-body"));
    tap("sheet-load");
    tap("sheet-bar");
    tap("sheet-bar");
    tap("sheet-cover");
    CHECK(find(window, "sheet-body"));
    key(window, GDK_KEY_Escape, 0);
    CHECK(!find(window, "sheet-body"));
    tap("fit");
    modern_idle(80);
    CHECK(!strcmp(ex_detents(), "fit-content large"));
    GtkWidget *resize = named_button("Resize sheet");
    if (!resize) return;
    frame = gtk_widget_get_ancestor(resize, GTK_TYPE_SCROLLED_WINDOW);
    int initial = gtk_widget_get_allocated_height(frame);
    click_name("Resize sheet");
    modern_idle(80);
    CHECK(gtk_widget_get_allocated_height(frame) == initial + 48);
    click_name("Toggle sheet bar");
    CHECK(!named_widget(window, "Fitted sheet"));
    click_name("Close sheet");
    CHECK(!ex_can_back());
}

#ifdef EX_HTTP_HOST
extern bool allows_studio(const char *, const char *);
extern guint active_timeout(int i);

static gint studio_reads, studio_writes, studio_failed;
static const char studio_origin[] = "http://127.0.0.1:4740";

long test_studio(const char *url, bool post, const char *body, curl_write_callback write_chunk, void *target) {
    if (!g_str_has_prefix(url, studio_origin)) return 0;
    const char *path = url + sizeof studio_origin - 1;
    if (!post && !strcmp(path, "/board") && !*body) {
        int reads = g_atomic_int_add(&studio_reads, 1) + 1;
        int writes = g_atomic_int_get(&studio_writes);
        const char *design = writes < 3 ? "Sketch" : "indigo";
        const char *live = writes == 1 ? "true" : "false";
        const char *current = reads > 2 ? "true" : "false";
        const char *refused = reads > 2 ? "\"No brush preview\"" : "null";
        char *result = g_strdup_printf(
            "{\"design\":\"%s\",\"bounds\":{\"live\":1,\"refreshes\":1},\"cards\":["
            "{\"name\":\"Paper\",\"host\":\"Linux\",\"live\":%s,\"refreshing\":false,"
                "\"preview\":{\"design\":\"%s\",\"preview\":{\"url\":\"paper.png\",\"seen\":["
                    "{\"texts\":{\"test_id\":\"title\",\"texts\":[\"one\",\"two\"]},\"style\":null},"
                    "{\"texts\":null,\"style\":{\"test_id\":\"note\",\"property\":\"color\",\"value\":\"%s\"}}]}},"
                "\"current\":true,\"refused\":null},"
            "{\"name\":\"Canvas\",\"host\":\"Linux\",\"live\":false,\"refreshing\":false,"
                "\"preview\":null,\"current\":true,\"refused\":null},"
            "{\"name\":\"Brush\",\"host\":\"Linux\",\"live\":false,\"refreshing\":false,"
                "\"preview\":null,\"current\":%s,\"refused\":%s}]}",
            design, live, design, design, current, refused);
        size_t size = strlen(result);
        bool sent = write_chunk(result, 1, size, target) == size;
        g_free(result);
        return sent ? 200 : 0;
    }
    int n = g_atomic_int_add(&studio_writes, 1);
    const char *paths[] = {"/select/Paper", "/deselect/Paper", "/edit", "/select/Canvas", "/select/Brush"};
    if (!post || n >= (int)G_N_ELEMENTS(paths) || strcmp(paths[n], path) ||
        strcmp(body, n == 2 ? "{\"token\":\"note.ink\",\"value\":\"indigo\"}" : "")) {
        g_atomic_int_inc(&studio_failed);
        return 404;
    }
    char ok[] = "{\"accepted\":true,\"refused\":null}";
    char refusal[] = "{\"accepted\":false,\"refused\":{\"code\":\"busy\",\"message\":\"Card busy\",\"fix\":\"Pick another\"}}";
    char conflict[] = "{\"message\":\"Conflict\"}";
    char *answer = n == 3 ? refusal : n == 4 ? conflict : ok;
    size_t size = strlen(answer);
    if (write_chunk(answer, 1, size, target) != size) return 0;
    return n == 4 ? 409 : 200;
}

static bool card_position(const char *id, int *x, int *y) {
    GtkWidget *card = find(window, id);
    return card && gtk_widget_translate_coordinates(card, window, 0, 0, x, y);
}

static void check_studio(void) {
    CHECK(!allows_studio("http://127.0.0.1:4740/select/a/b", "POST"));
    CHECK(!allows_studio("http://127.0.0.1:4740/deselect/..", "POST"));
    CHECK(!allows_studio("http://127.0.0.1:4740/select/", "POST"));
    CHECK(!allows_studio("http://127.0.0.1:4740/board", "POST"));
    CHECK(!allows_studio("http://127.0.0.1:4740/edit", "GET"));
    CHECK(!allows_studio("http://127.0.0.1:4741/edit", "POST"));
    CHECK(!allows_studio("http://127.0.0.1:4740/select/Paper?extra=1", "POST"));
    drain_requests();
    for (int n = 0; n < 150 && g_atomic_int_get(&studio_reads) < 3; n++) modern_idle(20);
    drain_requests();
    text("card-refused-Brush", "No brush preview");
    CHECK(!active_timeout(0) && g_atomic_int_get(&studio_reads) == 3);
    text("host-Canvas", "Linux");
    text("state-Paper", "current");
    text("made-Paper", "Sketch");
    text("url-Paper", "paper.png");
    CHECK(named_widget(window, "one · two"));
    gtk_window_resize(GTK_WINDOW(window), 960, 760);
    int x1 = 0, x2 = 0, x3 = 0, y1 = 0, y2 = 0, y3 = 0;
    modern_idle(100);
    CHECK(card_position("name-Paper", &x1, &y1) && card_position("name-Brush", &x3, &y3));
    CHECK(x3 - x1 > 500 && y3 == y1);
    tap("select-Paper");
    drain_requests();
    text("live-Paper", "live");
    gtk_window_resize(GTK_WINDOW(window), 500, 760);
    modern_idle(100);
    CHECK(card_position("name-Paper", &x1, &y1) && card_position("name-Canvas", &x2, &y2) &&
          card_position("name-Brush", &x3, &y3));
    CHECK(y3 > y2 && y2 > y1 && x3 == x2 && x2 == x1);
    tap("deselect-Paper");
    drain_requests();
    text("live-Paper", "not live");
    edit("colour", "indigo", FALSE);
    tap("edit");
    drain_requests();
    text("made-Paper", "indigo");
    CHECK(named_widget(window, "color indigo"));
    CHECK(g_atomic_int_get(&studio_reads) == 6);
    tap("select-Canvas");
    drain_requests();
    text("refused-message", "Card busy");
    text("refused-fix", "Pick another");
    GtkWidget *alert = find(window, "refused");
    CHECK(alert && atk_object_get_role(gtk_widget_get_accessible(alert)) == ATK_ROLE_ALERT);
    tap("select-Brush");
    drain_requests();
    CHECK(named_widget(window, "409"));
    CHECK(g_atomic_int_get(&studio_writes) == 5 && !g_atomic_int_get(&studio_failed));
}
#endif

#include "gtk-gestures-test.h"
#ifdef EX_DUO_HOST
#include "gtk-duo-test.h"
#endif
#ifdef EX_CALTRAIN_HOST
#include "gtk-caltrain-test.h"
#endif
#ifdef EX_SHOP_HOST
#include "gtk-shop-test.h"
#endif
#ifdef EX_SHEET_HOST
#include "gtk-sheet-test.h"
#endif
#ifdef EX_FILES_HOST
#include "gtk-files-test.h"
#endif
#ifdef EX_FIELDBOOK_HOST
#include "gtk-fieldbook-test.h"
#endif
#ifdef EX_SDUI_HOST
#include "gtk-sdui-test.h"
#endif
#ifdef EX_PLAYER_HOST
#include "gtk-player-test.h"
#endif
#ifdef EX_CHAT_HISTORY_HOST
#include "gtk-conversation-test.h"
#endif
#ifdef EX_LOCAL_CHAT_HOST
#include "gtk-chat-test.h"
#endif
#include "gtk-document-test.h"
#ifdef EX_TERMINAL_HOST
#include "gtk-terminal-test.h"
#endif
#ifdef EX_VIEWER_HOST
#include "gtk-viewer-test.h"
#endif
#ifdef EX_WEBVIEW_HOST
#include "gtk-panes-test.h"
#endif
#ifdef EX_SENTRY_HOST
#include "gtk-sentry-test.h"
#endif
#ifdef EX_KOMA_HOST
#include "gtk-koma-test.h"
#endif
#include "gtk-forms-test.h"
#include "gtk-notes-test.h"
#ifdef EX_FRAME_HOST
#include "gtk-frame-test.h"
#endif
#ifdef EX_BADGE_HOST
#include "gtk-badge-test.h"
#endif
#ifdef EX_STOCK_HOST
#include "gtk-stock-test.h"
#endif

static void check_modern(const char *fixture) {
#if defined(EX_FRAME_HOST) || defined(EX_STOCK_HOST) || defined(EX_SHOP_HOST)
    int initial_width, initial_height;
    gtk_window_get_default_size(GTK_WINDOW(window), &initial_width, &initial_height);
    CHECK(initial_width == 540 && initial_height == 480);
    CHECK(gtk_window_get_titlebar(GTK_WINDOW(window)));
#endif
    if (!strcmp(fixture, "forma-starter")) {
        text("starter-count", "0 actions");
        tap("starter-primary");
        text("starter-count", "1 action");
        tap("starter-secondary");
        tap("starter-tertiary");
        tap("starter-icon");
        text("starter-count", "4 actions");
    } else if (!strcmp(fixture, "apple-alerts")) check_alerts();
#ifdef EX_STOCK_HOST
    else if (!strcmp(fixture, "stocktake")) check_stock();
#endif
#ifdef EX_BADGE_HOST
    else if (!strcmp(fixture, "badge")) check_badge();
#endif
#ifdef EX_FRAME_HOST
    else if (!strcmp(fixture, "frame")) check_frame();
#endif
#ifdef EX_KOMA_HOST
    else if (!strcmp(fixture, "koma")) check_koma(true);
    else if (!strcmp(fixture, "koma-denied")) check_koma(false);
#endif
#ifdef EX_SENTRY_HOST
    else if (!strcmp(fixture, "sentry")) check_sentry();
#endif
#ifdef EX_WEBVIEW_HOST
    else if (!strcmp(fixture, "form-check")) check_local_form();
    else if (!strcmp(fixture, "reading-room")) check_reading_room();
#endif
#ifdef EX_VIEWER_HOST
    else if (!strcmp(fixture, "live-video")) check_viewer();
#endif
#ifdef EX_TERMINAL_HOST
    else if (!strcmp(fixture, "surface-terminal")) check_terminals();
#endif
    else if (!strcmp(fixture, "web-fixture")) check_document();
#ifdef EX_LOCAL_CHAT_HOST
    else if (!strcmp(fixture, "local-chat")) check_chat();
#endif
#ifdef EX_CHAT_HISTORY_HOST
    else if (!strcmp(fixture, "chat")) check_conversation();
#endif
#ifdef EX_PLAYER_HOST
    else if (!strcmp(fixture, "player")) check_player();
#endif
#ifdef EX_SDUI_HOST
    else if (!strcmp(fixture, "sdui-demo")) check_sdui();
#endif
#ifdef EX_FIELDBOOK_HOST
    else if (!strcmp(fixture, "fieldbook")) check_fieldbook();
#endif
#ifdef EX_FILES_HOST
    else if (!strcmp(fixture, "files")) check_files();
#endif
#ifdef EX_SHEET_HOST
    else if (!strcmp(fixture, "sheet")) check_sheet();
#endif
#ifdef EX_SHOP_HOST
    else if (!strcmp(fixture, "shop")) check_shop();
#endif
#ifdef EX_CALTRAIN_HOST
    else if (!strcmp(fixture, "caltrain")) check_caltrain();
#endif
#ifdef EX_DUO_HOST
    else if (!strcmp(fixture, "duo-lab")) check_duo();
#endif
    else if (!strcmp(fixture, "apple-gestures")) check_gestures();
    else if (!strcmp(fixture, "apple-navigation")) check_modern_navigation();
    else if (!strcmp(fixture, "apple-appearance")) check_appearance();
    else if (!strcmp(fixture, "apple-fields")) check_fields();
    else if (!strcmp(fixture, "apple-text")) check_apple_text();
    else if (!strcmp(fixture, "apple-vectors")) check_apple_vectors();
    else if (!strcmp(fixture, "product-tabs")) check_product_tabs();
    else if (!strcmp(fixture, "tier2-text")) check_tier2();
    else if (!strcmp(fixture, "surface-meter")) check_meter();
    else if (!strcmp(fixture, "process-identity")) {
        GtkWidget *w = find(window, "identity");
        CHECK(GTK_IS_LABEL(w));
        if (!w) return;
        char *id = g_strdup(gtk_label_get_text(GTK_LABEL(w)));
        CHECK(g_uuid_string_is_valid(id));
        tap("refresh");
        text("identity", id);
        g_free(id);
#ifdef EX_HTTP_HOST
#ifdef EX_LIST_HOST
    } else if (!strcmp(fixture, "apple-list")) {
        check_apple_list();
#endif
    } else if (!strcmp(fixture, "notes")) {
        check_notes();
    } else if (!strcmp(fixture, "navigation-forms")) {
        check_forms();
    } else if (!strcmp(fixture, "studio")) {
        check_studio();
    } else if (!strcmp(fixture, "apple-tabs")) {
        gtk_container_check_resize(GTK_CONTAINER(window));
        // Three 33% controls leave 1% free. Test the actual outer edges,
        // since unequal widths are expected after rounding.
        const char *tabs[] = {"tab-home", "tab-search", "tab-saved"};
        for (int n = 0; n < 3; ++n) {
            GtkWidget *tab = find(window, tabs[n]);
            CHECK(GTK_IS_BUTTON(tab));
            if (!tab) continue;
            GtkWidget *bar = gtk_widget_get_parent(tab);
            int width = gtk_widget_get_allocated_width(bar), left = -1;
            CHECK(gtk_style_context_has_class(gtk_widget_get_style_context(tab), "native"));
            CHECK(gtk_widget_translate_coordinates(tab, bar, 0, 0, &left, NULL));
            CHECK(left == (33 * n * width + 50) / 100);
            CHECK(left + gtk_widget_get_allocated_width(tab) == (33 * (n + 1) * width + 50) / 100);
        }
        GtkWidget *pending = find(window, "pending");
        GtkWidget *title = pending ? find(pending, NULL) : NULL;
        CHECK(GTK_IS_LABEL(title));
        if (title) {
            int x = -1, y = -1;
            CHECK(gtk_widget_translate_coordinates(title, pending, 0, 0, &x, &y));
            CHECK(ABS(2 * x + gtk_widget_get_allocated_width(title) - gtk_widget_get_allocated_width(pending)) <= 1);
            CHECK(ABS(2 * y + gtk_widget_get_allocated_height(title) - gtk_widget_get_allocated_height(pending)) <= 1);
        }
        drain_requests();
        CHECK(find(window, "row-12"));
        tap("row-12");
        text("detail-title", "Product detail");
        GtkWidget *outlet = find(window, "outlet");
        GtkWidget *header = gtk_window_get_titlebar(GTK_WINDOW(window));
        CHECK(outlet && !find(outlet, "back"));
        CHECK(header && GTK_IS_BUTTON(find(header, "back")));
        tap("back");
        CHECK(!find(window, "back") && find(window, "pending"));
        tap("pending");
        key(window, GDK_KEY_Back, 0);
        tap("tab-search");
        text("search-title", "Search products");
        tap("tab-saved");
        text("saved-title", "Saved products");
        tap("cover");
        CHECK(find(window, "cover-panel") && !gtk_widget_is_sensitive(find(window, "cover")));
        tap("uncover");
        CHECK(!find(window, "cover-panel"));
    } else if (!strcmp(fixture, "apple-images")) {
        drain_requests();
        CHECK(find(window, "photo-11"));
        tap("repoint");
        drain_photos();
        gtk_container_check_resize(GTK_CONTAINER(window));
        CHECK(named_widget(window, "Bundled image loaded") && named_widget(window, "Remote image: error"));
        CHECK(pixel(find(window, "asset"), 0, 0) == 0x0000ff);
        CHECK(pixel(find(window, "asset"), 79, 39) == 0x00ff00);
        CHECK(pixel(find(window, "failed"), 0, 5) != 0);
        CHECK(pixel(find(window, "failed"), 22, 5) == 0);
        CHECK(pixel(find(window, "symbol"), 20, 4) == 0xff0000);
        CHECK(gtk_widget_get_allocated_height(find(window, "intrinsic")) == 20);
        CHECK(pixel(find(window, "photo-1"), 40, 40) == 0xff0000);
        CHECK(pixel(find(window, "photo-1"), 8, 40) == 0x0000ff);
        CHECK(pixel(find(window, "photo-2"), 20, 40) == 0xff0000);
        CHECK(pixel(find(window, "photo-3"), 5, 40) == 0);
        CHECK(pixel(find(window, "photo-1"), 40, 5) == 0);
        tap("cache");
        gtk_container_check_resize(GTK_CONTAINER(window));
        CHECK(pixel(find(window, "photo-1"), 40, 40) == 0xff0000);
        tap("retire");
        CHECK(!find(window, "photo-0"));
#endif
    } else CHECK(false);
}
