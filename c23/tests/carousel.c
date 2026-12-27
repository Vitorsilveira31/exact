// Bind rows of the original Carousel document, including nested templates.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "carousel line %d: %s\n", __LINE__, #c);                                    \
            ++errors;                                                                                   \
        }                                                                                               \
    } while (0)
#define EQ(a, b) CHECK(!strcmp((a), (b)))
static int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return i;
    return -1;
}
static const char *style(int i, const char *key) {
    for (int j = 0; j < ex_style_count(i); ++j)
        if (!strcmp(ex_style_key(i, j), key)) return ex_style_value(i, j);
    return "";
}
int main(void) {
    ex_init();
    CHECK(ex_ready() && ex_count() < 100);
    int list = find("strip");
    CHECK(list > 0 && ex_list_count(list) == 25000 && ex_list_end(list) == list + 3);
    CHECK(!ex_list_end(-1) && !ex_list_end(ex_count()));
    CHECK(!ex_list_bind(list, -2) && !ex_list_bind(list, 25000));
    CHECK(ex_list_offset(list, -1) == -1 && ex_list_offset(list, 25001) == -1);
    CHECK(!ex_visible(list + 1));
    EQ(style(list, "virtualized"), "true");
    int widths[] = {96, 120, 160, 120, 200}, px = 0;
    for (int j = 0; j < 25000; ++j) {
        CHECK(ex_list_offset(list, j) == px);
        CHECK(ex_list_bind(list, j));
        CHECK(ex_visible(list + 1) && ex_width(list + 1) == widths[j % 5]);
        char label[32];
        snprintf(label, sizeof label, "Card %d", j);
        EQ(ex_text(list + 2), label);
        px += widths[j % 5] + 8;
    }
    CHECK(ex_list_offset(list, 25000) == px && px == 3680000);
    EQ(ex_id(list + 1), "card-24999");
    EQ(style(list + 1, "background-color"), "#b91c1c");
    CHECK(ex_list_bind(list, -1) && !ex_visible(list + 1));
    CHECK(ex_press(find("far")));
    EQ(style(list, "scrollLeft"), "100000");
    CHECK(ex_list_offset(list, 679) <= 100000 && ex_list_offset(list, 680) > 100000);
    CHECK(ex_press(find("eager")));
    int eager = find("strip");
    CHECK(eager != list && ex_list_count(eager) == 2000 && ex_list_count(list) == 0);
    CHECK(ex_list_offset(eager, 2000) == 294400);
    EQ(style(eager, "virtualized"), "");
    CHECK(ex_press(find("feed-page")));
    for (int pass = 0; pass < 2; ++pass) {
        int feed = find("feed");
        CHECK(ex_list_count(feed) == 200);
        EQ(style(feed, "virtualized"), pass ? "true" : "");
        CHECK(ex_list_bind(feed, 7));
        int inbox = find("inbox-7");
        CHECK(ex_list_count(inbox) == 120);
        CHECK(ex_list_bind(inbox, 119));
        CHECK(ex_list_offset(feed, 1) == 173);
        CHECK(ex_list_offset(feed, 2) == 254);
        CHECK(ex_list_offset(feed, 8) - ex_list_offset(feed, 7) == 341);
        CHECK(ex_list_offset(inbox, 120) == 8352);
        CHECK(find("msg-7-119") == inbox + 1 && ex_height(inbox + 1) == 100);
        EQ(ex_text(inbox + 2), "Card 119");
        CHECK(ex_list_bind(feed, 35));
        int strip = find("strip-35");
        CHECK(find("inbox-7") == -1 && ex_list_count(inbox) == 0 && ex_list_count(strip) == 200);
        CHECK(ex_list_bind(strip, 199) && find("card-35-199") == strip + 1);
        px = 0;
        for (int j = 0; j < 200; ++j) {
            CHECK(ex_list_offset(feed, j) == px);
            px += j % 5 == 0 ? 173 : j % 7 == 0 ? 341 : 81;
        }
        CHECK(ex_list_offset(feed, 200) == px);
        CHECK(ex_press(find("feed-far")));
        EQ(style(feed, "scrollTop"), "6000");
        CHECK(ex_press(find("feed-top")));
        EQ(style(feed, "scrollTop"), "0");
        CHECK(ex_press(find("eager")));
    }
    printf("Carousel, %d failures\n", errors);
    return errors != 0;
}
