static void check_sdui(void) {
    modern_idle(80);
    CHECK(find(window, "demo-remote-feed") && !named_widget(window, "Connecting to X3RS"));
    CHECK(named_widget(window, "Overview Feed") && named_widget(window, "X3RS binary frame:"));
    GtkWidget *draft = find(window, "island-draft");
    CHECK(GTK_IS_ENTRY(draft));
    if (!GTK_IS_ENTRY(draft)) return;
    edit("island-draft", "Run the numbers", FALSE);
    tap("island-counter-btn");
    tap("bump_counter");
    tap("refresh_feed");
    text("summary", "Section: overview | Server revision: v3 | Server action clicks: 1");
    tap("toggle_unknown");
    CHECK(named_widget(window, "FutureChartV9"));
    tap("toggle_unknown");
    CHECK(!find(window, "experimental"));
    tap("section-finance");
    modern_idle(35);
    CHECK(named_widget(window, "Finance Feed"));
    tap("section-study");
    CHECK(named_widget(window, "Study Feed"));
    CHECK(find(window, "island-draft") == draft);
    CHECK(!strcmp(gtk_entry_get_text(GTK_ENTRY(draft)), "Run the numbers"));
    CHECK(named_widget(window, "Local clicks: 1"));
    tap("nav-widgets");
    modern_idle(100);
    CHECK(!find(window, "demo-remote-feed") && find(window, "demo-widget-mortgage"));
    text("k_pmt", "$2,528.27");
    text("k_int", "$510,177.95");
    const char *ids[] = {"s_loan", "s_apr", "s_years"};
    int values[] = {500000, 5, 20};
    for (int i = 0; i < 3; ++i) {
        GtkWidget *slider = find(window, ids[i]);
        CHECK(GTK_IS_RANGE(slider));
        if (GTK_IS_RANGE(slider)) gtk_range_set_value(GTK_RANGE(slider), values[i]);
    }
    text("l_apr", "Interest rate: 5% APR");
    text("l_years", "Loan term: 20 years");
    text("k_pmt", "$3,299.78");
    text("k_int", "$291,946.89");
    GtkWidget *area = find(window, "c_amort");
    CHECK(area);
    if (area) {
        GdkEvent *event = gdk_event_new(GDK_MOTION_NOTIFY);
        event->motion.x = gtk_widget_get_allocated_width(area);
        gboolean handled = FALSE;
        g_signal_emit_by_name(area, "motion-notify-event", event, &handled);
        CHECK(handled);
        gdk_event_free(event);
        text("chart-value", "Year 20  ·  $0.00");
    }
    text("status", "Question 1 of 3 | Score: 0");
    tap("btn_a");
    tap("btn_b");
    tap("btn_a");
    text("done_txt", "Quiz complete! Final score: 3/3");
    CHECK(!find(window, "btn_a"));
    tap("btn_emit");
    CHECK(named_widget(window, "action=submit_quiz_score payload={\"score\":3}"));
    tap("btn_reset");
    tap("btn_b");
    text("status", "Question 2 of 3 | Score: 0");
    CHECK(!find(window, "btn_emit"));
    CHECK(find(window, "demo-widget-math-diagram") && find(window, "math-rendered"));
    CHECK(named_widget(window, "Math AST wire: 84 B") && named_widget(window, "CoreSession SubArena"));
    GtkWidget *drawing = find(window, "diagram-rendered");
    CHECK(drawing);
    if (drawing) {
        modern_idle(60);
        int dx = gtk_widget_get_allocated_width(drawing), dy = gtk_widget_get_allocated_height(drawing);
        double scale = MIN(dx / 624., dy / 178.);
        CHECK(scale > .4);
        unsigned tint = pixel(drawing, (int)(dx * .5 - 280 * scale), (int)(dy * .5 - 66 * scale));
        if (tint != 0xeff6ff) g_printerr("Diagram node fill %06x at %d × %d\n", tint, dx, dy);
        CHECK(tint == 0xeff6ff);
    }
    tap("nav-artifacts");
    CHECK(find(window, "demo-artifact-preview") && find(window, "demo-artifact-host"));
    CHECK(named_widget(window, "Sandbox closed (0 live WebViews)."));
    tap("nav-home");
    CHECK(named_widget(window, "Overview Feed"));
}
