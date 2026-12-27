// Inspect the original SVG gallery across all ten pages, including the
// StageSix component's local state and the native event entry point.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "SVG line %d: %s\n", __LINE__, #c);                                         \
            ++errors;                                                                                   \
        }                                                                                               \
    } while (0)
#define EQ(a, b) CHECK(!strcmp((a), (b)))
static int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return i;
    return -1;
}
static const char *property(int i, const char *key) {
    for (int j = 0; j < ex_style_count(i); ++j)
        if (!strcmp(ex_style_key(i, j), key)) return ex_style_value(i, j);
    return "";
}
static int child(int owner, const char *tag, int nth) {
    if (owner < 0) return -1;
    for (int i = owner + 1; i < ex_count() && ex_parent(i) >= owner; ++i)
        if (!strcmp(ex_tag(i), tag) && --nth == 0) return i;
    return -1;
}
static void select_shape(int i, const char *expected) {
    CHECK(ex_svg(i) && ex_pressable(i) && ex_press(i));
    EQ(ex_text(find("picked-label")), expected);
}
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_frame_count() > 0);
    const char *examples[] = {"fx-shapes", "fx-spin",   "fx-use",          "fx-plot",  "fx-axis",
                              "fx-hit",    "fx-arrows", "fx-pattern-dots", "fx-noise", "fx-geometry"};
    int disc = -1;
    for (int j = 0; j < 10; ++j) {
        char id[16];
        snprintf(id, sizeof id, "page-%d", j + 1);
        CHECK(ex_press(find(id)));
        int root = find(examples[j]);
        CHECK(ex_svg(root) && ex_width(root) == 120 && ex_height(root) == 80);
        EQ(ex_tag(root), "svg");
        EQ(property(root, "viewBox"), "0 0 120 80");
        for (int k = 0; k < 10; ++k)
            CHECK((find(examples[k]) >= 0) == (j == k));
        switch (j) {
        case 0:
            EQ(property(child(root, "rect", 1), "rx"), "6");
            EQ(property(child(find("fx-units"), "rect", 2), "width"), "12pt");
            EQ(property(child(find("fx-style"), "ellipse", 1), "stroke"), "currentcolor");
            break;
        case 2:
            EQ(property(child(find("fx-badge-#f43f5e"), "stop", 2), "stop-color"), "#f43f5e");
            EQ(property(child(find("fx-badge-#14b8a6"), "stop", 2), "stop-color"), "#14b8a6");
            break;
        case 4:
            EQ(ex_text(child(find("fx-runs"), "tspan", 3)), "↑");
            break;
        case 5: {
            int veil = child(root, "rect", 2);
            disc = child(root, "circle", 1);
            CHECK(!ex_press(root) && !ex_pressable(veil) && !ex_press(veil));
            EQ(property(veil, "pointer-events"), "none");
            EQ(ex_text(find("picked-label")), "none");
            select_shape(disc, "disc");
            EQ(property(disc, "fill"), "#16a34a");
            select_shape(child(root, "rect", 1), "back");
            EQ(property(disc, "fill"), "#64748b");
            select_shape(child(find("fx-bars"), "g", 1), "bars");
            select_shape(child(find("fx-bars"), "polyline", 1), "line");
            break;
        }
        case 7:
            CHECK(!ex_svg(child(find("web-foreign"), "foreignObject", 1) + 1));
            break;
        case 8: {
            int image = child(find("fx-image-filter"), "image", 4);
            CHECK(ex_asset_size(image) > 8 && !memcmp(ex_asset_data(image), "\211PNG\r\n\032\n", 8));
            break;
        }
        case 9:
            CHECK(!ex_press(disc) && find("fx-mix") >= 0);
            break;
        }
    }
    CHECK(ex_press(find("page-6")));
    EQ(ex_text(find("picked-label")), "none");
    printf("SVG gallery, %d failures\n", errors);
    return errors != 0;
}
