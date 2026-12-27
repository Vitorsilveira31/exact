static int shop_list_count(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return ex_list_count(i);
    return 0;
}

static void shop_pages(const char *id, int first, int final) {
    GtkWidget *grid = find(window, id);
    CHECK(GTK_IS_LAYOUT(grid) && shop_list_count(id) == first);
    if (!GTK_IS_LAYOUT(grid)) return;
    for (int n = 0; n < 6 && shop_list_count(id) < final; ++n) {
        // The end-of-list callback runs at idle priority. Wait for the
        // page to arrive before targeting its new last row.
        int before = shop_list_count(id);
        key(grid, GDK_KEY_End, 0);
        for (int j = 0; j < 40 && shop_list_count(id) == before; ++j)
            modern_idle(25);
    }
    CHECK(shop_list_count(id) == final);
    key(grid, GDK_KEY_Home, 0);
    modern_idle(80);
}

static void check_shop(void) {
    gtk_window_resize(GTK_WINDOW(window), 390, 844);
    modern_idle(150);
    CHECK(named_widget(window, "Alder & Spindle"));
    GtkWidget *featured = find(window, "featured-collection");
    CHECK(featured && gtk_widget_get_allocated_height(featured) == 240);
    CHECK(find(window, "collection-chip-0") && find(window, "best-seller-0"));
    GtkWidget *card = find(window, "collection-card-0");
    CHECK(card && pixel(card, 25, 30) == 0xf4f1ec);
    tap("featured-collection");
    modern_idle(150);
    shop_pages("product-grid", 12, 42);
    CHECK(find(window, "product-card-0") && find(window, "product-card-1"));
    tap("back");
    tap("tab-search");
    modern_idle(80);
    GtkWidget *code = named_widget(window, "Enter item code");
    GtkWidget *search = find(window, "search-input");
    CHECK(GTK_IS_ENTRY(code) && GTK_IS_ENTRY(search));
    if (!GTK_IS_ENTRY(code) || !GTK_IS_ENTRY(search)) return;
    edit("search-input", "jack", FALSE);
    edit("search-input", "jacket", FALSE);
    for (int j = 0; j < 100 && !find(window, "search-count"); ++j) modern_idle(20);
    modern_idle(80);
    text("search-count", "81 results");
    shop_pages("search-results", 24, 81);
    edit("search-input", "", FALSE);
    gtk_entry_set_text(GTK_ENTRY(code), "  jkt-12  ");
    CHECK(!*gtk_entry_get_text(GTK_ENTRY(search)));
    g_signal_emit_by_name(code, "activate");
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(search)), "JKT-12"));
    for (int j = 0; j < 100 && shop_list_count("search-results") != 1; ++j) modern_idle(20);
    modern_idle(80);
    text("search-count", "1 result");
    tap("search-result-0");
    modern_idle(80);
    text("product-title", "Hearthline Jacket");
    CHECK(!find(window, "tabs"));
    text("product-price", "$123.58");
    GtkWidget *carousel = find(window, "product-carousel");
    GtkWidget *frame = carousel ? gtk_widget_get_ancestor(carousel, GTK_TYPE_SCROLLED_WINDOW) : NULL;
    CHECK(frame);
    if (frame) {
        GtkAdjustment *a = gtk_scrolled_window_get_hadjustment(GTK_SCROLLED_WINDOW(frame));
        for (int j = 0; j < 100; ++j) {
            double width = gtk_adjustment_get_page_size(a);
            if (width > 300 && gtk_adjustment_get_upper(a) == 3 * width) break;
            modern_idle(20);
        }
        double page = gtk_adjustment_get_page_size(a);
        CHECK(page > 300 && gtk_adjustment_get_upper(a) == 3 * page);
        gtk_adjustment_set_value(a, .8 * page);
        for (int j = 0; j < 100 && gtk_adjustment_get_value(a) != page; ++j) modern_idle(20);
        CHECK(gtk_adjustment_get_value(a) == page);
    }
    tap("option-Finish-Slate");
    text("option-label-Finish", "Slate");
    tap("add-to-cart");
    text("qty-0", "1");
    CHECK(find(window, "cart-badge"));
    tap("qty-inc-0");
    text("qty-0", "2");
    text("cart-subtotal", "$247.16");
    GtkWidget *checkout = find(window, "checkout");
    CHECK(GTK_IS_LINK_BUTTON(checkout));
    if (GTK_IS_LINK_BUTTON(checkout)) {
        gboolean handled = FALSE;
        g_signal_emit_by_name(checkout, "activate-link", &handled);
        CHECK(handled && ex_request_count() == 0);
    }
    tap("qty-dec-0");
    tap("qty-dec-0");
    CHECK(find(window, "cart-empty") && !find(window, "cart-badge"));
    tap("start-shopping");
    CHECK(find(window, "home-scroll"));
}
