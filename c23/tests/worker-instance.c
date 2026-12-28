// The original contract/corpus/instance-args.contract passes a route Entry
// and a save action to a child with its own editable display name.
#include "exact.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int reads, writes;
static const char *expected;

static int invoke(const char *name, const char *args, int mutation, char *reply, int capacity) {
    if (!mutation) {
        assert(!strcmp(name, "app"));
        assert(!strcmp(args, "[true]"));
        ++reads;
        return snprintf(reply, capacity, "{\"ios\":false,\"viewer\":{\"id\":\"u1\",\"name\":\"Ada\"}}");
    }
    assert(!strcmp(name, "command") && expected && !strcmp(args, expected));
    ++writes;
    return snprintf(reply, capacity, "{\"ok\":true}");
}

static int node(const char *id) {
    int result = -1;
    for (int i = 0; i < ex_count(); ++i) {
        if (!ex_visible(i) || strcmp(id, ex_id(i))) continue;
        assert(result < 0);
        result = i;
    }
    assert(result >= 0);
    return result;
}

static void save(const char *name, const char *args) {
    int before = writes;
    expected = args;
    assert(!strcmp(ex_text(node("profile-name")), name));
    assert(ex_press(node("save-profile")));
    assert(writes == before + 1);
    expected = NULL;
    assert(!strcmp(ex_text(node("profile-name")), name));
}

int main(void) {
    ex_set_worker(invoke);
    ex_init();
    assert(ex_ready() && reads == 1 && !writes);
    save("Ada", "[\"profile\",\"Ada\"]");
    assert(ex_input(node("profile-name"), "A \"B\""));
    save("A \"B\"", "[\"profile\",\"A \\\"B\\\"\"]");
    assert(ex_input(node("profile-name"), ""));
    save("", "[\"profile\",\"\"]");
    assert(reads == 1);
}
