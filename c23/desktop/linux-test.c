// Drive the GTK controls and observe their rendered values, including the
// test IDs GTK exposes after an action. No direct access to the C23 model.
#include <gtk/gtk.h>
#include <string.h>

static GtkWidget *window;
static int failures;
#define CHECK(expr) do { \
    if (!(expr)) { \
        g_printerr("%s:%d: %s\n", __FILE__, __LINE__, #expr); \
        ++failures; \
    } \
} while (0)

static GtkWidget *find(GtkWidget *w, const char *id) {
    if (!gtk_widget_get_visible(w)) return NULL;
    if (id ? !g_strcmp0(gtk_buildable_get_name(GTK_BUILDABLE(w)), id) : GTK_IS_LABEL(w))
        return w;
    if (!GTK_IS_CONTAINER(w)) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(w));
    GtkWidget *found = NULL;
    for (GList *p = children; p && !found; p = p->next)
        found = find(p->data, id);
    g_list_free(children);
    return found;
}

static void text(const char *id, const char *expected) {
    GtkWidget *w = find(window, id);
    const char *actual = GTK_IS_LABEL(w) ? gtk_label_get_text(GTK_LABEL(w)) : NULL;
    if (g_strcmp0(actual, expected)) {
        g_printerr("%s: expected '%s', got '%s'\n", id ? id : "first text",
                   expected, actual ? actual : "(missing)");
        ++failures;
    }
}

static void tap(const char *id) {
    GtkWidget *w = find(window, id);
    CHECK(GTK_IS_BUTTON(w) && gtk_widget_is_sensitive(w));
    if (GTK_IS_BUTTON(w) && gtk_widget_is_sensitive(w))
        gtk_button_clicked(GTK_BUTTON(w));
}

static void type(const char *id, const char *value) {
    GtkWidget *w = find(window, id);
    CHECK(GTK_IS_ENTRY(w) && gtk_widget_is_sensitive(w));
    if (GTK_IS_ENTRY(w) && gtk_widget_is_sensitive(w))
        gtk_entry_set_text(GTK_ENTRY(w), value);
}

static gboolean drive(gpointer data) {
    const char *fixture = data;
    GtkWidget *specimen = find(window, "specimen");
    if (!strcmp(fixture, "hello")) {
        text(NULL, "Hello world");
    } else if (!strcmp(fixture, "material-specimens")) {
        text(NULL, "Launch with x_plan naming a specimen's plan.");
    } else if (!strcmp(fixture, "counter")) {
        text("msg", "hi: 0 (0)");
        tap("inc");
        text("msg", "hi: 1 (2)");
        tap("add");
        text("msg", "hi!: 7 (14)");
    } else if (!strcmp(fixture, "input-change")) {
        type("first", "Ada");
        type("last", "Lovelace");
        text("full", "Ada Lovelace");
        text("meta", "last 2");
        type("first", "João");
        type("last", "Gonçalves");
        text("full", "João Gonçalves");
        type("first", "");
        text("full", "Gonçalves");
        text("meta", "last 5");
    } else if (!strcmp(fixture, "testid-dynamic")) {
        tap("btn-a");
        text("hits", "1");
        tap("flip");
        tap("btn-a");
        tap("btn-b");
        text("hits", "121");
    } else if (!strcmp(fixture, "when-else")) {
        text("zero", "zero");
        tap("inc");
        text("nonzero", "n=1");
        CHECK(!find(window, "zero"));
        tap("inc");
        CHECK(!find(window, "reset"));
        tap("inc");
        text("many", "many");
        tap("reset");
        text("zero", "zero");
        CHECK(!find(window, "nonzero"));
    } else if (!strcmp(fixture, "text-field-disabled")) {
        CHECK(GTK_IS_ENTRY(specimen));
        if (GTK_IS_ENTRY(specimen)) {
            CHECK(!gtk_widget_is_sensitive(specimen));
            CHECK(gtk_widget_get_allocated_width(specimen) == 280);
            CHECK(gtk_widget_get_allocated_height(specimen) == 36);
            CHECK(gtk_widget_get_halign(specimen) == GTK_ALIGN_START);
            CHECK(!g_strcmp0(gtk_entry_get_text(GTK_ENTRY(specimen)), "Moby-Dick"));
            CHECK(!g_strcmp0(gtk_entry_get_placeholder_text(GTK_ENTRY(specimen)), "Title"));
        }
    } else if (!strcmp(fixture, "checkbox-checked")) {
        CHECK(GTK_IS_CHECK_BUTTON(specimen));
        if (GTK_IS_CHECK_BUTTON(specimen)) {
            CHECK(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(specimen)));
            CHECK(!g_strcmp0(atk_object_get_name(gtk_widget_get_accessible(specimen)), "Done"));
        }
    } else if (!strcmp(fixture, "filled-button-disabled") || !strcmp(fixture, "text-button")
               || !strcmp(fixture, "tonal-button") || !strcmp(fixture, "outlined-button")) {
        CHECK(GTK_IS_BUTTON(specimen));
        if (GTK_IS_BUTTON(specimen)) {
            bool disabled = !strcmp(fixture, "filled-button-disabled");
            CHECK(gtk_widget_is_sensitive(specimen) == !disabled);
            CHECK(gtk_widget_get_halign(specimen) == GTK_ALIGN_START);
            CHECK(gtk_widget_get_allocated_height(specimen) == 36);
            text("label", "Save");
        }
    } else {
        g_printerr("Unknown GTK fixture '%s'\n", fixture);
        ++failures;
    }
    g_print("%s: %d failure(s)\n", fixture, failures);
    gtk_widget_destroy(window);
    return G_SOURCE_REMOVE;
}

int test_window(GtkWidget *w, const char *fixture) {
    window = w;
    g_idle_add(drive, (gpointer)fixture);
    gtk_main();
    return failures != 0;
}
