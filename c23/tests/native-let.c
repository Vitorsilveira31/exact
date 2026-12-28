// Exercise all actions from contract/corpus/let.contract on both native models.
#include "exact.h"
#include <assert.h>
#include <string.h>

static int node(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (!strcmp(ex_id(i), id) || !strcmp(ex_label_id(i), id)) return i;
    assert(false);
    return -1;
}

static void press(const char *id, const char *output, const char *expected) {
    assert(ex_press(node(id)));
    assert(!strcmp(ex_text(node(output)), expected));
}

int main(void) {
    ex_init();
    assert(ex_ready());
    press("small", "label", "small 3");
    press("big", "label", "big 30");
    press("place", "spot", "2,7");
    press("clear", "spot", "0,0");
    press("step", "counts", "6 5 5");
    press("place", "spot", "2,8");
    press("double", "doubled", "12");
    press("say", "said", "child");
    assert(!strcmp(ex_text(node("label")), "big 30"));
    int bay = -1;
    for (int i = 0; i < ex_count(); ++i)
        if (!strcmp(ex_dom_id(i), "bay")) bay = i;
    assert(bay >= 0 && ex_height(bay) == 300);
    assert(ex_read_boxes(node("read")) == 1);
    ex_box(bay, 0, 0, 240, ex_height(bay), 240, ex_height(bay));
    press("read", "room", "300 600");
    ex_read_boxes(node("read"));
    ex_box(bay, 10, 5, 200, 85.5, 200, 85.5);
    press("read", "room", "85.5 171");
    ex_read_boxes(node("read"));
    press("read", "room", "0 0");
    return 0;
}
