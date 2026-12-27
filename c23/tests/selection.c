// Follow contract/cli/tests/it/lists.rs through two disjoint pages and a half page.
#include "../exact.h"
#include <stdio.h>
#include <string.h>

static int node(const char *text) {
    for (int i=0;i<ex_count();++i)
        if (ex_visible(i) && !strcmp(ex_text(i),text)) return i;
    return -1;
}
static int expect(const char *label) {
    int i=node(label);
    return i>=0 && !strcmp(ex_id(i),"count");
}

int main(void) {
    ex_init();
    if (!ex_ready() || !expect("0 visible of 0 selected")) return 1;
    if (!ex_press(node("Select page")) || !expect("256 visible of 256 selected")) return 1;
    if (!ex_press(node("Next page")) || !expect("0 visible of 256 selected")) return 1;
    if (!ex_press(node("Back half a page")) || !expect("128 visible of 256 selected")) return 1;
    puts("Page selection count passed");
    return 0;
}
