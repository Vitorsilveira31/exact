// Original six routes, their controls, and effect hand-off to the platform.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "unsaid line %d: %s\n", __LINE__, #c);                                      \
            ++errors;                                                                                   \
        }                                                                                               \
    } while (0)
static int find(const char *id) {
    int at = -1;
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) {
            CHECK(at < 0);
            at = i;
        }
    return at;
}
static void shown(const char *id, const char *text) { CHECK(!strcmp(ex_text(find(id)), text)); }
static const char *property(int i, const char *key) {
    for (int j = 0; j < ex_style_count(i); ++j)
        if (!strcmp(ex_style_key(i, j), key)) return ex_style_value(i, j);
    CHECK(0);
    return "";
}
static void press(const char *id) { CHECK(ex_press(find(id))); }
static void effect(const char *kind, const char *args) {
    CHECK(!strcmp(ex_effect_kind(), kind));
    CHECK(!strcmp(ex_effect_args(), args));
    ex_effect_pop();
}
int main(void) {
    ex_init();
    CHECK(ex_ready() && find("heading") >= 0);
    CHECK(ex_input(find("field"), "Olá"));
    press("button");
    CHECK(!strcmp(ex_location(), "/next"));
    shown("next-heading", "The next page");
    CHECK(ex_back());
    shown("field", "Olá");
    press("open-colours");
    CHECK(!strcmp(property(find("cards"), "display"), "grid"));
    CHECK(!strcmp(property(find("progress"), "value"), "60"));
    CHECK(!strcmp(property(find("link-mail"), "href"), "mailto:someone@example.com"));
    press("author");
    shown("author", "The platform's accent");
    press("haptic");
    press("copy");
    press("share");
    press("open-url");
    effect("haptic", "{\"kind\":\"success\"}");
    effect("copyText", "{\"text\":\"Copied from Unsaid\"}");
    effect(
        "share",
        "{\"title\":\"Unsaid\",\"text\":\"Shared from Unsaid\",\"url\":\"https://example.com/unsaid\"}");
    effect("openURL", "{\"url\":\"https://example.com/\"}");
    CHECK(!*ex_effect_kind());
    CHECK(ex_back());
    press("open-form");
    CHECK(find("f-extra-9") >= 0 && find("f-extra-10") == -1);
    CHECK(ex_input(find("f-lower"), "AÇÃO TESTE"));
    shown("f-lower", "ação teste");
    CHECK(ex_input(find("f-first"), "A"));
    CHECK(ex_input(find("f-second"), "B"));
    CHECK(ex_input(find("f-last"), "C"));
    CHECK(ex_submit(find("f-last")));
    shown("sent", "Submitted: A / B / C");
    CHECK(ex_back());
    press("open-surfaces");
    press("held");
    shown("chose", "Chose: the row");
    CHECK(ex_event(find("held"), EX_CONTEXTMENU, ""));
    shown("chose", "Held: the row");
    press("ask");
    CHECK(ex_dialog() >= 0 && !strcmp(ex_dom_id(ex_dialog()), "confirm"));
    CHECK(!ex_press(find("held")));
    press("confirm-delete");
    CHECK(ex_dialog() == -1);
    shown("chose", "Chose: Delete");
    press("ask-three");
    press("three-discard");
    shown("chose", "Chose: Discard");
    CHECK(ex_input(find("ask-field"), "ask") && ex_dialog() >= 0);
    CHECK(ex_back() && ex_dialog() < 0 && ex_back());
    press("open-rows");
    int list = find("rows");
    CHECK(ex_list_count(list) == 240 && ex_list_end(list) > list);
    CHECK(ex_list_offset(list, 1) == 120 && ex_list_offset(list, 2) == 320);
    CHECK(ex_list_offset(list, 240) == 13648);
    CHECK(ex_list_bind(list, 0) && ex_disabled(find("row-0")));
    CHECK(find("strip") >= 0 && find("nested") == -1);
    CHECK(ex_list_bind(list, 1) && ex_disabled(find("row-1")));
    CHECK(find("strip") == -1 && find("nested") >= 0);
    for (int i = 2; i < 240; ++i) {
        char id[24];
        snprintf(id, sizeof id, "row-%d", i);
        CHECK(ex_list_bind(list, i) && !strcmp(ex_id(list + 1), id));
        CHECK(!strcmp(ex_role(list + 1), "button"));
    }
    press("row-239");
    shown("picked", "Pressed row 239");
    press("jump");
    CHECK(!strcmp(property(list, "scrollTop"), "8608"));
    press("jump");
    CHECK(!strcmp(property(list, "scrollTop"), "3568"));
    CHECK(ex_back());
    shown("field", "Olá");
    printf("Unsaid, %d failures\n", errors);
    return !!errors;
}
