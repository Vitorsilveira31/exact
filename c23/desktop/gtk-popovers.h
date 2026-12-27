// GTK transient surfaces shared by the desktop adapters.
static GtkWidget *open_popover;

static void hide_popover(void) {
    if (!open_popover) return;
    gtk_popover_popdown(GTK_POPOVER(open_popover));
    open_popover = NULL;
}

static void popover_closed(GtkPopover *popover, gpointer data) {
    (void)data;
    if (GTK_WIDGET(popover) == open_popover) open_popover = NULL;
}

static void mount_popover(GtkWidget *body, int i) {
    GtkWidget *popup = gtk_popover_new(widgets[0]);
    gtk_container_set_border_width(GTK_CONTAINER(body), 12);
    gtk_box_set_spacing(GTK_BOX(body), MAX(4, ex_gap(i)));
    gtk_container_add(GTK_CONTAINER(popup), body);
    gtk_popover_set_position(GTK_POPOVER(popup), GTK_POS_BOTTOM);
    g_signal_connect(popup, "closed", G_CALLBACK(popover_closed), NULL);
    if (!strcmp(ex_role(i), "menu")) {
        atk_object_set_role(gtk_widget_get_accessible(body), ATK_ROLE_MENU);
    } else {
        gtk_widget_set_size_request(body, ex_width(i) ? ex_width(i) : 272, ex_height(i) ? ex_height(i) : -1);
    }
}

static void show_popover(GtkWidget *anchor, const char *target) {
    for (int i = 0; i < ex_count(); ++i) {
        if (!widgets[i] || !ex_visible(i) || !*property(i, "popover") || strcmp(ex_dom_id(i), target)) continue;
        GtkWidget *popup = gtk_widget_get_parent(widgets[i]);
        if (!GTK_IS_POPOVER(popup)) return;
        if (popup == open_popover && anchor == gtk_popover_get_relative_to(GTK_POPOVER(popup))) {
            hide_popover();
            return;
        }
        hide_popover();
        open_popover = popup;
        gtk_popover_set_relative_to(GTK_POPOVER(popup), anchor);
        gtk_widget_show_all(widgets[i]);
        gtk_popover_popup(GTK_POPOVER(popup));
        return;
    }
}

static void surface_command(GtkWidget *button, int i) {
    const char *target = property(i, "popovertarget");
    if (!*target) return;
    if (!strcmp(property(i, "popovertargetaction"), "hide")) hide_popover();
    else show_popover(button, target);
}

#ifdef EX_GTK_TEST
GtkWidget *current_popover(void) { return open_popover; }
#endif
