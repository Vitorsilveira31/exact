// Model side of the Notebook trial. The host decides whether a staged
// replacement reached durable storage, and can restart from the last success.
#include "exact.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test); exit(1); } } while (0)

static const char first[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
static const char second[] = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
static const char third[] = "cccccccccccccccccccccccccccccccc";
static const double epoch = 1700000000000.;
static bool ascending;

static int visible(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return i;
    return -1;
}

static int find(const char *id) {
    int i = visible(id);
    if (i >= 0) return i;
    fprintf(stderr, "missing node %s\n", id);
    exit(1);
}

static int list_node(void) {
    return find(ascending ? "entries" : "notes");
}

static int count(void) {
    return ex_list_count(list_node());
}

static void row(int index, const char *id, const char *title, int open) {
    int list = list_node();
    // Index zero denotes the latest edit. The ascending variant must
    // present that edit at the other end of the list.
    if (ascending) index = count() - 1 - index;
    CHECK(ex_list_bind(list, index));
    char name[4096];
    snprintf(name, sizeof name, "row-%s", id);
    int item = find(name);
    CHECK(item > list && item < ex_list_end(list) && ex_parent(item) == list);
    snprintf(name, sizeof name, "open-%s", title);
    int button = find(name);
    CHECK(button > item && button < ex_list_end(list) && ex_parent(button) == item);
    CHECK(ex_kind(button) == EX_BUTTON && ex_pressable(button));
    int label = button;
    for (int i = button + 1; i < ex_list_end(list); ++i)
        if (ex_parent(i) == button && ex_visible(i) && ex_kind(i) == EX_TEXT) label = i;
    CHECK(!strcmp(ex_text(label), title));
    if (open) CHECK(ex_press(button));
    CHECK(ex_list_bind(list, -1));
    if (open) CHECK(!strcmp(ex_text(find("title")), title));
}

static void start(double ms, const char *action, const char *status, const char *message) {
    CHECK(!ex_origin_pending());
    ex_set_time(ms);
    CHECK(ex_press(find(action)));
    CHECK(ex_origin_pending());
    CHECK(!strcmp(ex_text(find(status)), message));
    ex_set_time(ms + 1); // Writing the snapshot must not resample the action's time.
}

static void failure(const char *id, const char *prefix) {
    CHECK(ex_origin_finish(0) == 1);
    CHECK(!ex_origin_pending());
    const char *message = ex_text(find(id));
    CHECK(!strncmp(message, prefix, strlen(prefix)) && message[strlen(prefix)]);
}

static void success(const char *snapshot) {
    CHECK(ex_origin_pending());
    size_t size = strlen(snapshot) + 1;
    CHECK(fwrite(snapshot, 1, size, stdout) == size);
    CHECK(ex_origin_finish(1) == 1);
    CHECK(!ex_origin_pending());
    CHECK(visible("adding") < 0 && visible("saving") < 0);
    CHECK(visible("add-failed") < 0 && visible("save-failed") < 0);
}

// In an otherwise full store, adding a new key must fail without losing
// existing rows. Replacing a row with a shorter one can still succeed.
static void capacity(int rows) {
    static char json[EX_ORIGIN_BYTES];
    size_t n = fread(json, 1, sizeof json, stdin);
    CHECK(feof(stdin) && !ferror(stdin));
    ex_init();
    if (n + 1 == sizeof json) {
        json[n] = ' '; // Valid JSON, one byte over the image limit.
        CHECK(!ex_origin_open(json, (int)sizeof json, epoch));
    }
    CHECK(ex_origin_open(json, (int)n, epoch));
    CHECK(count() == rows && ex_list_offset(list_node(), rows) == 48 * rows);
    int version = ex_list_version(list_node());
    start(100, "add", "adding", "Adding…");
    CHECK(!ex_origin_stage(first) && !ex_origin_finish(1));
    failure("add-failed", "The note couldn't be added: ");
    CHECK(count() == rows && ex_list_version(list_node()) == version);
    const char *id = "00000000000000000000000000000000";
    row(rows - 1, id, "Oldest note to be replaced", 1);
    CHECK(ex_input(find("title"), ""));
    start(200, "save", "saving", "Saving…");
    CHECK(ex_origin_stage(NULL) && ex_origin_finish(1));
    CHECK(count() == rows && ex_list_version(list_node()) != version);
    row(0, id, "", 0);
}

int main(int argc, char **argv) {
    CHECK(argc >= 3);
    if (!strcmp(argv[1], "--capacity")) {
        capacity(atoi(argv[2]));
        return 0;
    }
    if (!strcmp(argv[1], "--ascending")) {
        ascending = true;
        --argc;
        ++argv;
    }
    const char *edited = argv[1];
    for (int i = 2; i < argc; ++i) {
        ex_init();
        if (ex_origin_open(argv[i], (int)strlen(argv[i]), epoch)) {
            fprintf(stderr, "accepted invalid snapshot: %s\n", argv[i]);
            return 1;
        }
        CHECK(!ex_origin_pending() && !count());
        CHECK(!strcmp(ex_text(find("unavailable")), "Notes are unavailable."));
        CHECK(ex_origin_open(NULL, 0, epoch));
        CHECK(visible("unavailable") < 0 && !count());
    }

    ex_init();
    CHECK(visible("draft") < 0 && !ex_origin_pending());
    CHECK(ex_origin_open(NULL, 0, epoch));
    CHECK(ex_ready() && visible("unavailable") < 0 && !count());
    CHECK(!ex_origin_stage(first) && !ex_origin_finish(1));
    CHECK(ex_input(find("draft"), "Olive"));
    start(50, "add", "adding", "Adding…");
    CHECK(ex_origin_stage(first) && !count());
    failure("add-failed", "The note couldn't be added: ");
    CHECK(visible("adding") < 0 && !count());
    start(100, "add", "adding", "Adding…");
    const char *snapshot = ex_origin_stage(first);
    CHECK(snapshot && !count());
    success(snapshot);
    CHECK(count() == 1);
    row(0, first, "Olive", 0);

    CHECK(ex_input(find("draft"), "Birch"));
    start(200, "add", "adding", "Adding…");
    snapshot = ex_origin_stage(second);
    CHECK(snapshot && count() == 1);
    success(snapshot);
    CHECK(count() == 2);
    row(0, second, "Birch", 0);
    row(1, first, "Olive", 1);

    // With a stable row count GTK relies on a new version to refresh the list.
    int version = ex_list_version(list_node());
    CHECK(ex_input(find("title"), edited));
    start(300, "save", "saving", "Saving…");
    CHECK(ex_origin_stage(NULL));
    row(1, first, "Olive", 0);
    failure("save-failed", "The note couldn't be saved: ");
    CHECK(visible("saving") < 0 && count() == 2);
    CHECK(ex_list_version(list_node()) == version);
    row(1, first, "Olive", 0);
    start(400, "save", "saving", "Saving…");
    snapshot = ex_origin_stage(NULL);
    CHECK(snapshot && count() == 2);
    CHECK(ex_list_version(list_node()) == version);
    char saved[4096];
    CHECK(strlen(snapshot) < sizeof saved);
    strcpy(saved, snapshot);
    row(0, second, "Birch", 0);
    row(1, first, "Olive", 0);
    success(saved);
    CHECK(ex_list_version(list_node()) != version);
    CHECK(ex_press(find("done")) && count() == 2);
    row(0, first, edited, 0);
    row(1, second, "Birch", 0);

    ex_init();
    CHECK(ex_origin_open(saved, (int)strlen(saved), epoch));
    CHECK(!ex_origin_open(NULL, 0, epoch));
    CHECK(count() == 2 && !ex_origin_pending());
    const char *invalid[] = {"invalid", first};
    for (int i = 0; i < 2; ++i) {
        start(500, "add", "adding", "Adding…");
        CHECK(!ex_origin_stage(invalid[i]));
        if (ex_origin_pending()) CHECK(ex_origin_finish(0) == 1);
        CHECK(count() == 2);
    }
    // As in the final upstream trial, an empty new title is allowed.
    CHECK(!*ex_text(find("draft")));
    start(600, "add", "adding", "Adding…");
    snapshot = ex_origin_stage(third);
    CHECK(snapshot && count() == 2);
    success(snapshot);
    CHECK(count() == 3);
    row(0, third, "", 0);
    row(2, second, "Birch", 0);
    row(1, first, edited, 1);

    // The open button's testId prepends five bytes. The largest title
    // that still fits must bind, and a larger one must never be published.
    ex_init();
    CHECK(ex_origin_open(NULL, 0, epoch));
    char title[1024];
    memset(title, 'x', sizeof title - 1);
    title[sizeof title - 1] = 0;
    title[1018] = 0;
    CHECK(ex_input(find("draft"), title));
    start(100, "add", "adding", "Adding…");
    CHECK(ex_origin_stage(first) && ex_origin_finish(1));
    row(0, first, title, 0);
    title[1018] = 'x';
    CHECK(ex_input(find("draft"), title));
    start(200, "add", "adding", "Adding…");
    CHECK(ex_list_bind(list_node(), 0));
    CHECK(!ex_origin_stage(second));
    CHECK(visible("row-aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa") >= 0);
    CHECK(ex_list_bind(list_node(), -1));
    failure("add-failed", "The note couldn't be added: ");
    CHECK(count() == 1);
    title[1018] = 0;
    row(0, first, title, 1);
}
