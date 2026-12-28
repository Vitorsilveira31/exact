// The original examples have no test IDs. Use the field's accessible name,
// the Add button and the two labelled actions of each bound row.
#include "exact.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test); exit(1); } } while (0)

static int field, add, list;
static char saved[4096];

static void boot(int count) {
    ex_init();
    CHECK(ex_origin_open(*saved ? saved : NULL, (int)strlen(saved), 1700000000000.));
    CHECK(ex_ready() && !ex_origin_pending());
    field = add = list = -1;
    for (int i = 0; i < ex_count(); ++i) {
        if (!ex_visible(i)) continue;
        if (ex_kind(i) == EX_INPUT && !strcmp(ex_label(i), "New or replacement title")) field = i;
        if (ex_kind(i) == EX_BUTTON && !strcmp(ex_text(i), "Add note")) add = i;
        if (ex_list_end(i) > i) list = i;
    }
    CHECK(field >= 0 && add >= 0 && list >= 0);
    CHECK(ex_list_count(list) == count && !ex_list_bind(list, count));
    CHECK(!ex_visible(list + 1) && !*ex_text(field));
}

enum Action { INSPECT, SAVE, REMOVE };

static void row(int index, const char *title, enum Action action) {
    CHECK(ex_list_bind(list, index));
    int root = list + 1;
    CHECK(ex_visible(root) && ex_kind(root) == EX_ROW && ex_parent(root) == list);
    int child[3], n = 0;
    for (int i = root + 1; i < ex_list_end(list); ++i) {
        if (!ex_visible(i) || ex_parent(i) != root) continue;
        CHECK(n < 3);
        child[n++] = i;
    }
    CHECK(n == 3 && ex_kind(child[0]) == EX_TEXT && !strcmp(ex_text(child[0]), title));
    char save[64], remove[64];
    snprintf(save, sizeof save, "Replace title of %s", title);
    snprintf(remove, sizeof remove, "Remove %s", title);
    CHECK(ex_kind(child[1]) == EX_BUTTON && !strcmp(ex_text(child[1]), "Save edit"));
    CHECK(ex_kind(child[2]) == EX_BUTTON && !strcmp(ex_text(child[2]), "Remove"));
    CHECK(!strcmp(ex_label(child[1]), save) && !strcmp(ex_label(child[2]), remove));
    if (action != INSPECT) CHECK(ex_press(child[action]));
    CHECK(ex_list_bind(list, -1) && !ex_visible(root));
}

static void finish(const char *fresh_id, int success, int count) {
    CHECK(ex_origin_pending());
    int version = ex_list_version(list);
    const char *stage = ex_origin_stage(fresh_id);
    CHECK(stage && strlen(stage) < sizeof saved);
    if (success) {
        strcpy(saved, stage);
        size_t bytes = strlen(saved) + 1;
        CHECK(fwrite(saved, 1, bytes, stdout) == bytes);
    }
    CHECK(ex_origin_finish(success) == 1);
    CHECK(ex_ready() && !ex_origin_pending() && ex_list_count(list) == count);
    CHECK((ex_list_version(list) != version) == success);
}

int main(int argc, char **argv) {
    boot(0);
    CHECK(ex_input(field, "alpha") && ex_press(add));
    finish("ffffffffffffffffffffffffffffffff", 1, 1);
    row(0, "alpha", INSPECT);
    CHECK(ex_input(field, "beta") && ex_press(add));
    finish("00000000000000000000000000000000", 1, 2);
    row(0, "beta", INSPECT);
    row(1, "alpha", INSPECT);

    boot(2);
    CHECK(ex_input(field, "alpha two"));
    row(1, "alpha", SAVE);
    finish(NULL, 0, 2);
    row(1, "alpha", SAVE);
    row(1, "alpha", INSPECT);
    finish(NULL, 1, 2);
    row(1, "alpha two", INSPECT);
    row(0, "beta", INSPECT);

    boot(2);
    row(0, "beta", REMOVE);
    finish(NULL, 0, 2);
    row(0, "beta", REMOVE);
    finish(NULL, 1, 1);
    row(0, "alpha two", INSPECT);

    boot(1);
    row(0, "alpha two", REMOVE);
    finish(NULL, 1, 0);
    CHECK(!ex_list_bind(list, 0) && !ex_visible(list + 1));
    boot(0);

    // Repeat the row actions on an authored string key.
    CHECK(argc == 2 && strlen(argv[1]) < sizeof saved);
    strcpy(saved, argv[1]);
    boot(1);
    CHECK(ex_input(field, "alpha two"));
    row(0, "alpha", SAVE);
    finish(NULL, 1, 1);
    boot(1);
    row(0, "alpha two", REMOVE);
    finish(NULL, 1, 0);
    boot(0);
}
