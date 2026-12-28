// Run the public Linux model for the reading list in data.md.
#include "exact.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test); exit(1); } } while (0)

static int list, field, draws;
static char saved[4096];

static bool fresh(char id[33]) {
    CHECK(draws < 6);
    memset(id, 'a' + draws++, 32);
    id[32] = 0;
    return true;
}

static void boot(int count) {
    ex_init();
    ex_origin_generator(fresh);
    CHECK(ex_origin_open(*saved ? saved : NULL, (int)strlen(saved), 1700000000000.));
    CHECK(ex_ready() && !ex_origin_pending());
    list = field = -1;
    for (int i = 0; i < ex_count(); ++i) {
        if (!ex_visible(i)) continue;
        if (ex_kind(i) == EX_INPUT && !strcmp(ex_label(i), "Title")) field = i;
        if (ex_list_end(i) > i) list = i;
    }
    CHECK(field >= 0 && list >= 0 && ex_list_count(list) == count);
}

static int button(const char *text) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && ex_kind(i) == EX_BUTTON && !strcmp(ex_text(i), text)) return i;
    return -1;
}

static int status(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return i;
    return -1;
}

static void publish(int count) {
    int revision = ex_list_version(list);
    CHECK(ex_origin_pending());
    const char *stage = ex_origin_stage(NULL);
    CHECK(stage && strlen(stage) < sizeof saved);
    strcpy(saved, stage);
    CHECK(ex_list_version(list) == revision);
    CHECK(ex_origin_finish(1) == 1 && !ex_origin_pending());
    CHECK(ex_list_count(list) == count && ex_list_version(list) != revision);
    size_t n = strlen(saved) + 1;
    CHECK(fwrite(saved, 1, n, stdout) == n);
}

static void add(const char *text, int ms) {
    ex_set_time(ms);
    CHECK(ex_input(field, text));
    CHECK(ex_press(button("Add book")) && ex_origin_pending());
    CHECK(!*ex_text(field));
}

static int control(const char *name, const char *format, const char *title) {
    int i = button(name);
    char label[64];
    snprintf(label, sizeof label, format, title);
    CHECK(i > list && i < ex_list_end(list) && ex_parent(i) == list + 1);
    CHECK(!strcmp(ex_label(i), label));
    return i;
}

enum Action { INSPECT, MARK, RENAME, REMOVE };
static void row(int index, const char *title, bool read, enum Action action) {
    CHECK(ex_list_bind(list, index));
    int label = list + 2;
    CHECK(ex_kind(list + 1) == EX_ROW && ex_kind(label) == EX_TEXT && ex_visible(label));
    CHECK(!strcmp(ex_text(label), title));
    int mark = -1;
    if (read) CHECK(button("Mark read") < 0);
    else mark = control("Mark read", "Mark %s read", title);
    int rename = control("Rename", "Rename %s", title);
    int remove = control("Remove", "Remove %s", title);
    CHECK(!!ex_disabled(rename) == !*ex_text(field));
    if (action == MARK) CHECK(mark >= 0 && ex_press(mark));
    if (action == RENAME) CHECK(ex_press(rename));
    if (action == REMOVE) CHECK(ex_press(remove));
    CHECK(ex_list_bind(list, -1));
}

static void original(void) {
    boot(0);
    CHECK(ex_input(field, "  "));
    CHECK(ex_press(button("Add book")));
    CHECK(!ex_origin_pending() && !draws);
    add("Red", 100);
    publish(1);
    add("Blue", 200);
    publish(2);
    row(0, "Blue", false, INSPECT);
    row(1, "Red", false, MARK);
    publish(2);
    row(1, "Red", true, INSPECT);
    CHECK(ex_input(field, "Green"));
    row(1, "Red", true, RENAME);
    publish(2);
    boot(2);
    row(1, "Green", true, INSPECT);
    row(0, "Blue", false, REMOVE);
    publish(1);
    row(0, "Green", true, REMOVE);
    publish(0);
    boot(0);
    CHECK(draws == 2);
}

static void batch(void) {
    boot(0);
    CHECK(ex_press(button("Pair")));
    CHECK(draws == 2 && status("pair-pending") >= 0 && !ex_list_count(list));
    CHECK(!strcmp(ex_text(status("last")), "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"));
    publish(2);
    CHECK(status("pair-pending") < 0);
    row(0, "Beta", false, INSPECT);
    row(1, "Alpha", true, INSPECT);

    // The first two writes are valid, the last targets a missing record.
    int revision = ex_list_version(list);
    CHECK(ex_press(button("Invalid")));
    CHECK(draws == 3 && status("broken-pending") >= 0 && ex_origin_pending());
    CHECK(!ex_origin_stage(NULL) && !ex_origin_finish(1));
    CHECK(ex_origin_finish(0) == 1 && !ex_origin_pending());
    CHECK(status("broken-pending") < 0 && status("broken-failed") >= 0);
    CHECK(ex_list_count(list) == 2 && ex_list_version(list) == revision);
    row(0, "Beta", false, INSPECT);
    row(1, "Alpha", true, INSPECT);

    // The unmodified add action assigns lastAdded from added.id.
    add("Delta", 300);
    CHECK(draws == 4 && !strcmp(ex_text(status("last")), "dddddddddddddddddddddddddddddddd"));
    publish(3);
    boot(3);
    row(0, "Delta", false, INSPECT);
    row(1, "Beta", false, INSPECT);
    row(2, "Alpha", true, INSPECT);
}

int main(int argc, char **argv) {
    CHECK(argc == 2);
    if (!strcmp(argv[1], "batch")) batch();
    else original();
}
