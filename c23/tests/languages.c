// Drive apps/web-fixture/texts through the public API, including a partial
// translation and a second action after selecting a regional subtag.
#include "exact.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int node(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && strcmp(ex_id(i),id) == 0) return i;
    assert(0 && "missing node");
    return -1;
}
static int shows(const char *value) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && strcmp(ex_text(i),value) == 0) return 1;
    return 0;
}
static void check(const char *requested, const char *resolved, const char *one, const char *two,
                  const char *button) {
    ex_language(requested);
    assert(!strcmp(ex_language_tag(),resolved));
    ex_init();
    assert(ex_ready() && !strcmp(ex_text(node("label")),one) && shows(button));
    assert(ex_press(node("run")));
    assert(!strcmp(ex_text(node("label")),two) && shows(button));
}
int main(void) {
    check("en-US", "en", "1 items", "2 items", "Add");
    check("de-DE", "de", "1 Dinge", "2 Dinge", "Mehr");
    check("de-AT", "de-AT", "1 Sachen", "2 Sachen", "Add");
    check("DE-at-u-nu-latn", "de-AT", "1 Sachen", "2 Sachen", "Add");
    check("de--AT", "en", "1 items", "2 items", "Add");
    check("it-IT", "en", "1 items", "2 items", "Add");
    puts("Catalog selection and fallback passed");
}
