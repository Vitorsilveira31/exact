// Preserve both the icon-only button in accessibility.contract and the
// symbol, caption and badge in the tabs.contract navigation bar.
#include "exact.h"
#include <assert.h>
#include <string.h>

static int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i), id)) return i;
    assert(false);
    return -1;
}

static int button(const char *id, const char *name, int size) {
    int parent = find(id);
    assert(ex_rich_button(parent) && ex_pressable(parent));
    int image = parent + 1;
    assert(ex_visible(image) && ex_parent(image) == parent && !strcmp(ex_tag(image), "image"));
    assert(!strcmp(ex_icon(image), name) && !strcmp(ex_text(image), name));
    assert(ex_width(image) == size && ex_height(image) == size);
    return parent;
}

static int tab(const char *id, const char *icon, const char *caption) {
    int parent = button(id, icon, 22);
    int image = parent + 1;
    assert(!strcmp(ex_role(parent), "tab"));
    assert(ex_style_count(image) == 1);
    assert(!strcmp(ex_style_key(image, 0), "object-fit"));
    assert(!strcmp(ex_style_value(image, 0), "contain"));
    int label = image + 1;
    assert(ex_parent(label) == parent && !strcmp(ex_text(label), caption));
    return parent;
}

int main(int argc, char **argv) {
    assert(argc == 2);
    ex_init();
    assert(ex_ready());
    if (!strcmp(argv[1], "accessibility")) {
        int add = button("unnamed", "symbol:compose", 20);
        assert(!*ex_label(add));
        assert(ex_press(find("name-it")));
        assert(!strcmp(ex_label(add), "Add"));
        assert(ex_press(add));
        assert(!strcmp(ex_text(find("live-count")), "Count 1"));
    } else {
        assert(!strcmp(argv[1], "tabs"));
        int home = tab("tab-home", "symbol:home", "Home");
        int saved = tab("tab-saved", "symbol:heart", "Saved");
        assert(ex_selected(home) && !ex_selected(saved));
        assert(ex_press(find("say")));
        int badge = saved + 3;
        assert(ex_parent(badge) == saved && ex_parent(badge + 1) == badge);
        assert(!strcmp(ex_text(badge + 1), "3"));
        assert(ex_press(saved));
        assert(!ex_selected(home) && ex_selected(saved));
        assert(ex_press(home));
        assert(ex_selected(home) && !ex_selected(saved));
    }
}
