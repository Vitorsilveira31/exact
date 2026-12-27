// Drive the two original designs. Components receive events via the same
// UTF-8 message entry point as the native adapters.
#include "exact.h"
#include <stdio.h>
#include <string.h>

static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "Forma line %d: %s\n", __LINE__, #c);                                       \
            ++errors;                                                                                   \
        }                                                                                               \
    } while (0)
#define EQ(a, b) CHECK(!strcmp((a), (b)))
static int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(id, ex_id(i))) return i;
    return -1;
}
static const char *token(int i, const char *key, int dark) {
    for (int j = 0; j < ex_token_count(); ++j)
        if (!strcmp(ex_token_name(j), key)) return ex_token_value(i, j, dark);
    return "";
}
static const char *style(int i, const char *key) {
    for (int j = 0; j < ex_style_count(i); ++j)
        if (!strcmp(ex_style_key(i, j), key)) return ex_style_value(i, j);
    return "";
}
static void theme(void) {
    int page = find("page"), card = find("card"), dim = find("dim-preview"),
        black = find("black-preview");
    CHECK(ex_ready() && ex_token_count() == 9);
    EQ(ex_tag(page), "scroll");
    EQ(token(page, "surface.page", 0), "#ffffff");
    EQ(token(page, "surface.page", 1), "#000000");
    EQ(token(find("light"), "surface.page", 1), "#ffffff");
    EQ(token(dim, "surface.page", 0), "#15202b");
    EQ(token(black, "surface.page", 0), "#000000");
    EQ(style(card, "border-radius"), "12px");
    EQ(style(card, "transition"), "background-color 400ms");
    EQ(ex_color(page), "text.primary");
    CHECK(ex_press(find("dim")));
    EQ(token(card, "surface.card", 1), "#1e2732");
    EQ(token(card, "surface.card", 0), "#f1f3f5");
    EQ(token(black + 1, "surface.card", 1), "#16181c");
    CHECK(ex_press(find("swap")));
    EQ(token(dim + 1, "surface.card", 0), "#16181c");
    EQ(token(black + 1, "surface.card", 0), "#1e2732");
    CHECK(ex_press(find("black")));
    EQ(token(page, "surface.page", 1), "#000000");
    EQ(token(black, "surface.page", 1), "#15202b");
    CHECK(ex_press(find("swap")));
    EQ(token(dim, "surface.page", 1), "#15202b");
    ex_init();
    EQ(token(page, "surface.page", 1), "#000000");
}
static void host(void) {
    int window = find("window"), pinned = find("pinned");
    CHECK(ex_ready() && ex_token_count() == 7);
    EQ(style(find("android-pinned"), "hatch"), "swatch");
    EQ(token(find("android-pinned"), "swatch.fill", 1), "#64b5f6");
    EQ(token(window, "swatch.fill", 0), "#c8102e");
    EQ(token(window, "Swatch.ringWidth", 0), "4px");
    EQ(token(window, "Swatch.ring", 0), "color-mix(in oklab, swatch.fill 55%, black)");
    EQ(token(pinned, "swatch.fill", 0), "#0a7aff");
    CHECK(ex_message(window, "warm"));
    CHECK(ex_message(pinned, "cool"));
    CHECK(ex_press(find("flip")));
    EQ(token(window, "swatch.fill", 0), "#0a7aff");
    CHECK(ex_message(window, "cool"));
    EQ(ex_text(find("window-said")), "cool ×2");
    EQ(ex_text(find("pinned-said")), "cool ×1");
    CHECK(!ex_message(find("flip"), "wrong event"));
    CHECK(!ex_input(window, "wrong event"));
    ex_init();
    EQ(token(window, "swatch.fill", 0), "#c8102e");
}
int main(int argc, char **argv) {
    if (argc != 2) return 1;
    ex_init();
    if (!strcmp(argv[1], "theme-fixture"))
        theme();
    else if (!strcmp(argv[1], "forma-host"))
        host();
    else
        return 1;
    EQ(ex_style_value(-1, 0), "");
    EQ(ex_token_value(0, ex_token_count(), 0), "");
    printf("%s, %d failures\n", argv[1], errors);
    return errors != 0;
}
