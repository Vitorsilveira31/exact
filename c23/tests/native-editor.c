// Replay the editor's public model events. Native hosts own focus serials.
#include "exact.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test); exit(1); } } while (0)

static int find(const char *name) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && (!strcmp(ex_dom_id(i), name) || !strcmp(ex_id(i), name))) return i;
    fprintf(stderr, "missing node %s\n", name);
    exit(1);
}

static void trace(const char *expected) {
    CHECK(ex_ready());
    const char *actual = ex_text(find("trace"));
    if (strcmp(expected, actual)) {
        fprintf(stderr, "expected %s, got %s\n", expected, actual);
        exit(1);
    }
}

static void dismiss(void) {
    CHECK(ex_press(find("dismiss")));
    CHECK(!strcmp(ex_effect_kind(), "blur") && !strcmp(ex_effect_args(), "{}"));
    ex_effect_pop();
    CHECK(!*ex_effect_kind());
}

int main(int argc,char **argv) {
    ex_init();
    int field = find("editor");
    CHECK(argc == 2);
    CHECK(!ex_accepts_submit(find("dismiss")));
    if (!strcmp(argv[1], "submit")) {
        CHECK(!strcmp(ex_tag(field), "textarea"));
        CHECK(ex_accepts_submit(field));
        CHECK(ex_field_focus(field, -1, 1));
        CHECK(ex_input(field, "hé\nllo"));
        CHECK(ex_field_commit(field));
        CHECK(ex_submit(field));
        CHECK(!strcmp(ex_effect_kind(), "blur"));
        ex_effect_pop();
        CHECK(ex_field_focus(field, -1, 0));
        trace("Log in commit[hé\nllo] out[hé\nllo] (hé\nllo)");
        return 0;
    }
    CHECK(!ex_accepts_submit(field));
    if (!strcmp(argv[1], "plain")) {
        // No focus listeners. Losing focus still commits the changed value.
        CHECK(!ex_field_focus(field, -1, 1));
        CHECK(ex_input(field, "é"));
        CHECK(!ex_input(field, NULL));
        CHECK(!ex_field_commit(-1));
        CHECK(!ex_field_commit(find("dismiss")));
        trace("Log (é)");
        CHECK(ex_field_focus(field, -1, 0));
        CHECK(!ex_field_focus(field, -1, 0));
        trace("Log commit[é] (é)");
        return 0;
    }
    CHECK(ex_field_focus(field, -1, 1));
    CHECK(!ex_field_focus(field, -1, 1));
    trace("Log in ()");
    CHECK(ex_input(field, "a"));
    trace("Log in (a)");
    dismiss();
    CHECK(ex_field_focus(field, -1, 0));
    CHECK(!ex_field_focus(field, -1, 0));
    trace("Log in commit[a] out[a] (a)");

    // Edits can still arrive between the blur request and actual focus loss.
    CHECK(ex_field_focus(field, -1, 1));
    trace("Log in commit[a] out[a] in (a)");
    dismiss();
    CHECK(ex_input(field, "ab"));
    trace("Log in commit[a] out[a] in (ab)");
    CHECK(ex_input(field, "a"));
    CHECK(ex_field_focus(field, -1, 0));
    trace("Log in commit[a] out[a] in out[a] (a)");

    // Enter commits the current value just once, even if focus stays put.
    ex_init();
    field = find("editor");
    CHECK(ex_field_focus(field, -1, 1));
    CHECK(ex_field_commit(field) == 0);
    CHECK(ex_field_focus(field, -1, 0));
    trace("Log in out[] ()");
    CHECK(ex_field_focus(field, -1, 1));
    CHECK(ex_input(field, "b"));
    CHECK(ex_input(field, "bye"));
    trace("Log in out[] in (bye)");
    CHECK(ex_field_commit(field) == 1);
    trace("Log in out[] in commit[bye] (bye)");
    CHECK(ex_field_commit(field) == 0);
    CHECK(ex_field_focus(field, -1, 0));
    trace("Log in out[] in commit[bye] out[bye] (bye)");

    // Further typing after Enter uses the last committed value as its baseline.
    ex_init();
    field = find("editor");
    CHECK(ex_field_focus(field, -1, 1));
    CHECK(ex_input(field, "a"));
    CHECK(ex_field_commit(field) == 1);
    CHECK(ex_input(field, ""));
    CHECK(ex_field_focus(field, -1, 0));
    trace("Log in commit[a] commit[] out[] ()");
}
