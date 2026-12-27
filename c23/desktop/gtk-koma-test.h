extern void mock_capture(bool approved);

static void check_koma(bool approve) {
    text("ready", "Press Control+Shift+PrintScreen to capture once.");
    GtkWidget *button = named_button("Capture all displays");
    if (!button) return;
    if (approve) key(window, GDK_KEY_Print, GDK_CONTROL_MASK | GDK_SHIFT_MASK);
    else gtk_button_clicked(GTK_BUTTON(button));
    text("status", "Capturing");
    CHECK(!gtk_widget_is_sensitive(button) && ex_service_token(0) > 0);
    int token = ex_service_token(0);
    key(window, GDK_KEY_Print, GDK_CONTROL_MASK | GDK_SHIFT_MASK);
    CHECK(ex_service_token(0) == token);
    mock_capture(approve);
    text("status", approve ? "Displays: 2. Pointer on display 1 at pixel (12, 48), 144 DPI." :
                              "Capture failed. Restart Koma to retry.");
    CHECK(!gtk_widget_is_sensitive(button) && !ex_service_token(0));
}
