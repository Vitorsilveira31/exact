// Use the original labelled-controls example. Native hosts obtain the
// accessible name after following references, including later siblings.
#include "exact.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int control(const char *id) {
    for (int i=0; i<ex_count(); ++i)
        if (ex_visible(i) && !strcmp(id,ex_id(i))) return i;
    fprintf(stderr,"missing %s\n",id);
    return -1;
}

int main(void) {
    ex_init();
    assert(!strcmp(ex_label(control("switch")),"Reminders"));
    assert(!strcmp(ex_label(control("field")),"Name Profile"));
    assert(!strcmp(ex_label(control("edit")),"Notifications"));
    assert(!strcmp(ex_label(control("menu")),"Units"));
    assert(!strcmp(ex_label(control("slider")),"Volume"));
    assert(ex_press(control("edit")));
    assert(!strcmp(ex_label(control("switch")),"Daily reminders"));
    assert(!strcmp(ex_label(control("field")),"Name"));
    puts("Accessible names passed");
    return 0;
}
