// Link against the unchanged contract/corpus/segments.contract projection.
#include "exact.h"
#include <assert.h>
#include <string.h>

static int visible(const char *id) {
    int match = -1;
    for (int i = 0; i < ex_count(); ++i) {
        if (!ex_visible(i) || strcmp(id, ex_id(i))) continue;
        assert(match < 0);
        match = i;
    }
    return match;
}

static const char *style(int node, const char *key) {
    for (int i = 0; i < ex_style_count(node); ++i)
        if (!strcmp(key, ex_style_key(node, i))) return ex_style_value(node, i);
    return "";
}

static void facts(const char *posture, const char *columns, const char *rows, const char *size) {
    assert(!strcmp(ex_text(visible("fact-posture")), posture));
    assert(!strcmp(ex_text(visible("fact-h")), columns));
    assert(!strcmp(ex_text(visible("fact-v")), rows));
    assert(!strcmp(ex_text(visible("fact-size")), size));
    int list = visible("pane-list"), detail = visible("pane-detail"), marker = visible("corner");
    assert(list >= 0 && detail >= 0);
    if (!strcmp(columns, "2")) {
        assert(marker >= 0 && ex_absolute(list) && ex_absolute(detail));
        assert(!strcmp(style(list, "width"), "env(viewport-segment-width 0 0)"));
        assert(!strcmp(style(detail, "left"), "env(viewport-segment-left 1 0)"));
        assert(!strcmp(style(detail, "height"), "env(viewport-segment-height 1 0)"));
        assert(!strcmp(style(list, "top"), "env(viewport-segment-top 0 0)"));
        assert(!strcmp(style(marker, "left"), "calc(env(viewport-segment-right 0 0) - 4px)"));
        assert(!strcmp(style(marker, "top"), "calc(env(viewport-segment-bottom 0 0) - 4px)"));
    } else {
        assert(marker < 0 && !ex_absolute(list) && !ex_absolute(detail));
        assert(ex_full_width(list) && ex_full_width(detail));
        assert(ex_flex(list) == 1 && ex_flex(detail) == 1);
    }
}

int main(void) {
    ex_init();
    assert(ex_ready() && ex_wants_viewport());
    assert(ex_viewport(390, 810, 0, EX_FINE));
    facts("continuous", "1", "1", "390×810");
    assert(ex_segments(940, 600, 1, EX_COARSE, 0, 1, 2, 1, 1));
    facts("folded", "2", "1", "940×600");
    assert(!ex_segments(700, 400, 0, EX_FINE, 0, 0, 1.5, 1, 1));
    assert(!ex_segments(700, 400, 0, EX_FINE, 0, 0, 1, 0, 1));
    assert(!ex_segments(700, 400, 0, EX_FINE, 0, 2, 1, 1, 1));
    assert(!ex_segments(0, 400, 0, EX_FINE, 0, 0, 1, 1, 1));
    facts("folded", "2", "1", "940×600");
    assert(ex_segments(600, 940, 0, EX_COARSE, 0, 1, 1, 2, 1));
    facts("folded", "1", "2", "600×940");
    assert(ex_segments(960, 640, 0, EX_FINE, 0, 0, 2, 1, 1));
    facts("continuous", "2", "1", "960×640");
    assert(ex_segments(600, 940, 0, EX_FINE, 0, 0, 1, 1, 1));
    facts("continuous", "1", "1", "600×940");
}
