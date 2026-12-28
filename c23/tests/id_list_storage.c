#include "exact.h"
#include <assert.h>
#include <string.h>

enum { KEYS, LABELS, SHELF, OPTIONAL, SLOT_COUNT };

static void shown(const char *id, const char *expected) {
    for (int i = 0; i < ex_count(); ++i) {
        if (strcmp(ex_id(i), id)) continue;
        assert(!strcmp(ex_text(i), expected));
        return;
    }
    assert(0);
}

static int restore(int slot, const char *json) {
    return ex_persist_load(slot, json, (int)strlen(json));
}

static void saved(int slot, const char *json) {
    assert(!strcmp(ex_persist_json(slot), json));
}

static void restored_lists(void) {
    saved(KEYS, "[5000000001,1.25]");
    saved(LABELS, "[\"0007\",\"7\"]");
    saved(SHELF, "[\"{keys:*n,labels:*s,}\",[[2.5,5000000002],[\"003\",\"0004\"]]]");
    shown("number", "5000000001");
    shown("label", "0007");
    shown("nested", "2.5");
    shown("padded", "003");
}

int main(void) {
    ex_init();
    assert(ex_ready() && ex_persist_count() == SLOT_COUNT);
    saved(KEYS, "[41,42]");
    saved(LABELS, "[\"0041\"]");
    saved(SHELF, "[\"{keys:*n,labels:*s,}\",[[43],[\"0043\"]]]");
    saved(OPTIONAL, "[44]");
    shown("number", "41");
    shown("label", "0041");
    shown("nested", "43");
    shown("padded", "0043");
    shown("optional", "present");

    // Numeric IDs retain the number carrier beyond the 32-bit range.
    ex_persist_begin();
    assert(restore(KEYS, "[5000000001,1.25]"));
    assert(restore(LABELS, "[\"0007\",\"7\"]"));
    assert(restore(SHELF, "[\"{keys:*n,labels:*s,}\",[[2.5,5000000002],[\"003\",\"0004\"]]]"));
    assert(restore(OPTIONAL, "null"));
    shown("number", "41");
    assert(ex_persist_apply());
    restored_lists();
    saved(OPTIONAL, "null");
    shown("optional", "absent");

    // A bad trailing element must not replace a valid list with its prefix.
    // Apply one valid edit in the same batch to exercise the commit path.
    ex_persist_begin();
    assert(!restore(KEYS, "[1,\"02\"]"));
    assert(!restore(KEYS, "[1,2,3]"));
    assert(!restore(KEYS, "[1e309]"));
    assert(!restore(KEYS, "null"));
    assert(!restore(LABELS, "[\"08\",9]"));
    assert(!restore(LABELS, "[\"1\",\"2\",\"3\"]"));
    assert(!restore(SHELF, "[\"{keys:*s,labels:*s,}\",[[1],[\"1\"]]]"));
    assert(!restore(SHELF, "[\"{keys:*n,labels:*s,}\",[[\"1\"],[\"1\"]]]"));
    assert(!restore(SHELF, "[\"{keys:*n,labels:*s,}\",[[1],[2]]]"));
    assert(!restore(SHELF, "[\"{keys:*n,labels:*s,}\",[[1,2,3],[]]]"));
    assert(restore(OPTIONAL, "[]"));
    assert(ex_persist_apply());
    restored_lists();
    saved(OPTIONAL, "[]");
    shown("optional", "present");

    ex_persist_begin();
    assert(!restore(OPTIONAL, "[null]"));
    assert(!restore(OPTIONAL, "[\"12\"]"));
    assert(!restore(OPTIONAL, "[1,2,3]"));
    assert(ex_persist_apply());
    saved(OPTIONAL, "[]");
    restored_lists();

    ex_persist_begin();
    assert(restore(KEYS, "[]"));
    assert(restore(LABELS, "[]"));
    assert(restore(SHELF, "[\"{keys:*n,labels:*s,}\",[[],[]]]"));
    assert(restore(OPTIONAL, "[5,6]"));
    assert(ex_persist_apply());
    saved(KEYS, "[]");
    saved(LABELS, "[]");
    saved(SHELF, "[\"{keys:*n,labels:*s,}\",[[],[]]]");
    saved(OPTIONAL, "[5,6]");
    shown("number", "0");
    shown("label", "empty");
    shown("nested", "0");
    shown("padded", "empty");
}
