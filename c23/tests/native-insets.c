// Exercise the original Insets field and the button that ends editing.
#include "exact.h"
#include <assert.h>
#include <string.h>

static int node(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (!strcmp(ex_id(i), id)) return i;
    assert(false);
    return -1;
}

int main(void) {
    ex_init();
    assert(ex_ready());
    int field = node("note"), dismiss = node("dismiss"), editing = node("editing");
    assert(!ex_visible(editing) && ex_visible(node("idle")));
    assert(ex_field_focus(field, -1, 1));
    assert(ex_visible(editing));
    assert(!ex_field_focus(node("retain"), field, 1));
    assert(ex_visible(editing));
    assert(ex_field_focus(dismiss, field, 1));
    assert(!ex_visible(editing));
    assert(ex_field_focus(field, dismiss, 1));
    assert(ex_visible(editing));
    assert(ex_field_focus(field, dismiss, 0));
    assert(!ex_visible(editing));
}
