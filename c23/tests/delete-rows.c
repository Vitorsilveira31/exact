// The semantic runner can dispatch disabled controls. Check the host's
// public press path and the generated swipe structure independently.
#include "../exact.h"
#include <stdio.h>
#include <string.h>

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr,"delete-rows failed at %d: %s\n",__LINE__,#condition); return 1; \
} } while (0)

static int node(const char *id) {
    for (int i=0;i<ex_count();++i)
        if (ex_visible(i) && !strcmp(ex_id(i),id)) return i;
    return -1;
}
static const char *property(int i,const char *name) {
    for (int j=0;j<ex_style_count(i);++j)
        if (!strcmp(ex_style_key(i,j),name)) return ex_style_value(i,j);
    return "";
}
int main(void) {
    ex_init();
    int row=node("row-b"), button=node("row-b-delete");
    CHECK(row>=0 && button>=0 && ex_kind(button)==EX_BUTTON);
    int scroll=ex_parent(row);
    CHECK(scroll>=0 && ex_parent(button)==scroll && !strcmp(ex_tag(scroll),"scroll"));
    CHECK(!strcmp(property(scroll,"swipeContent"),ex_dom_id(row)));
    CHECK(!strcmp(property(scroll,"swipeTrailing"),ex_dom_id(button)));
    CHECK(!strcmp(ex_dom_id(button),"exact-swipe-delete"));
    CHECK(!strcmp(ex_label(button),"Delete") && !strcmp(ex_text(button),"Delete"));
    CHECK(!strcmp(property(button,"destructive"),"true"));
    CHECK(!ex_disabled(row) && ex_press(row));
    CHECK(ex_disabled(button) && !ex_press(button));
    CHECK(ex_press(node("unlock")));
    CHECK(!ex_disabled(button) && ex_press(button));
}
