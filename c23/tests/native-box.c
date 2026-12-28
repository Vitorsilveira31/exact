#include "exact.h"
#include <assert.h>
#include <math.h>
#include <string.h>

static int find(const char *key) {
    for (int i = 0; i < ex_count(); ++i)
        if (!strcmp(ex_id(i), key) || !strcmp(ex_text(i), key)) return i;
    assert(false);
    return -1;
}

static void sides(int node, float left, float right, float ml, float mr) {
    assert(ex_has_logical_edges(node));
    assert(ex_box_edge(node, 0, 16, 0) == left);
    assert(ex_box_edge(node, 1, 16, 0) == right);
    assert(ex_box_edge(node, 4, 16, 0) == ml);
    assert(ex_box_edge(node, 5, 16, 0) == mr);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    ex_init();
    assert(ex_ready());
    if (!strcmp(argv[1], "inline")) {
        sides(find("outer"), 12, 4, 7, 3);
        sides(find("inner"), 8, 16, 9, 5);
        int start = find("start"), end = find("end");
        assert(ex_has_inline_offset(start) && ex_has_inline_offset(end));
        assert(ex_inline_offset(start, 1, 200, 16, NAN) == 20);
        assert(ex_inline_offset(start, 1, 240, 16, NAN) == 24);
        assert(isnan(ex_inline_offset(start, 0, 200, 16, NAN)));
        assert(ex_inline_offset(end, 1, 200, 16, NAN) == 8);
        assert(ex_press(find("toggle")));
        sides(find("outer"), 4, 12, 3, 7);
        sides(find("inner"), 16, 8, 2, 6);
        assert(ex_inline_offset(start, 0, 200, 16, NAN) == 20);
        assert(isnan(ex_inline_offset(start, 1, 200, 16, NAN)));
        assert(ex_inline_offset(end, 0, 200, 16, NAN) == 8);
        int content = find("content");
        assert(!ex_has_logical_edges(content));
        assert(isnan(ex_box_edge(content, 0, 16, NAN)));
    } else if (!strcmp(argv[1], "fallback")) {
        sides(0, 12, 12, 0, 0);
        sides(find("side"), 4, 0, 0, -2);
        assert(isnan(ex_box_edge(find("side"), 1, 16, NAN)));
        assert(ex_press(find("Swap")));
        sides(find("side"), 0, 4, -2, 0);
        assert(isnan(ex_box_edge(find("side"), 0, 16, NAN)));
    } else if (!strcmp(argv[1], "class")) {
        sides(find("a"), 8, 2, 8, 16);
        sides(find("b"), 8, 12, 0, 0);
    } else {
        sides(0, 12, 12, 0, 0);
        assert(ex_box_edge(0, 2, 16, NAN) == 8);
        assert(ex_box_edge(0, 3, 16, NAN) == 8);
        assert(ex_box_edge(0, 6, 16, NAN) == 20);
        assert(ex_box_edge(0, 7, 20, NAN) == 24);
        if (!strcmp(argv[1], "live")) {
            sides(find("row"), 16, 4, 8, 4);
            assert(ex_press(find("Grow")));
            sides(0, 16, 16, 0, 0);
        }
    }
}
