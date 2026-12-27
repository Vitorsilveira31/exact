// Compile with the original semantics/corpus/persist/records.contract.
#include "exact.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int load(int i, const char *value) {
    return ex_persist_load(i, value, (int)strlen(value));
}

static int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return i;
    assert(0);
    return -1;
}

int main(void) {
    const char *games = "[\"*{title:s,cells:*{letter:s,by:?s,},}\",[[\"game 0\",[[\"a\",\"b\"]]]]]";
    const char *last = "[\"?{title:s,cells:*{letter:s,by:?s,},}\",[\"game 0\",[[\"a\",\"b\"]]]]";
    const char *best = "[\"{letter:s,by:?s,}\",[\"z\",\"b\"]]";
    ex_init();
    assert(ex_persist_count() == 3);
    assert(!strcmp(ex_persist_json(0), "[\"*{title:s,cells:*{letter:s,by:?s,},}\",[]]"));
    assert(!strcmp(ex_persist_json(1), "[\"?{title:s,cells:*{letter:s,by:?s,},}\",null]"));
    assert(!strcmp(ex_persist_json(2), "[\"{letter:s,by:?s,}\",[\"\",null]]"));
    assert(ex_press(find("play")));
    assert(!strcmp(ex_persist_json(0), games));
    assert(!strcmp(ex_persist_json(1), last));
    assert(!strcmp(ex_persist_json(2), best));
    ex_init();
    ex_persist_begin();
    assert(!load(2, "[\"{mark:s,by:?s,}\",[\"a\",null]]"));
    assert(!load(2, "[\"{letter:s,by:?s,}\",[\"a\",null,7]]"));
    assert(!load(2, "[\"{letter:s,by:?s,}\",[\"a\"]]"));
    assert(!load(2, "[\"{letter:s,by:?s,}\",[\"a\",true]]"));
    assert(!load(2, "[\"{letter:s,by:?s,}\",null]"));
    assert(!load(1, "[\"?{title:s,cells:*{letter:s,by:?s,},}\",[\"x\",[[\"a\",0]]]]"));
    assert(!load(1, "[\"?{title:s,cells:*{letter:s,by:?s,},}\",[\"x\",[[\"a\",null],[\"b\",null],[\"c\",null]]]]"));
    assert(!load(0, "[\"*{title:s,cells:*{letter:s,by:?s,},}\",[[\"a\",[]],[\"b\",[]],[\"c\",[]]]]"));
    assert(load(0, games));
    assert(load(1, last));
    assert(ex_persist_apply());
    assert(!strcmp(ex_text(find("shown")), "1 game 0  nobody"));
    ex_persist_begin();
    assert(load(2, best));
    assert(ex_persist_apply());
    assert(!strcmp(ex_text(find("shown")), "1 game 0 z b"));
    assert(ex_press(find("play")));
    assert(!strcmp(ex_text(find("shown")), "2 game 1 z b"));
    ex_persist_begin();
    assert(load(1, "[\"?{title:s,cells:*{letter:s,by:?s,},}\",null]"));
    assert(ex_persist_apply());
    assert(!strcmp(ex_text(find("shown")), "2 none z b"));
    puts("Persisted record shapes passed");
}
