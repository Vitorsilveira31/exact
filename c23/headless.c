#include "exact.h"
#include <stdio.h>
#include <string.h>

int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (*id && !strcmp(ex_id(i), id) && ex_visible(i)) return i;
#ifndef EX_TEST
    for (int i = 0; i < ex_count(); ++i)
        if (*id && !strcmp(ex_dom_id(i), id) && ex_visible(i)) return i;
#endif
    return -1;
}

#ifdef EX_TEST
int ex_tests(void);
int main(void) { return ex_tests() != 0; }
#else
int main(int argc, char **argv) {
    ex_init();
    if(ex_store_buffer()) ex_store_client("00000000000000000000000000000001");
    if (!ex_ready()) {
        fprintf(stderr, "%s\n", ex_text(0));
        return 1;
    }
    for (int a = 1; a < argc;) {
        // A headless host consumes the previous batch without invoking it.
        while (*ex_effect_kind()) ex_effect_pop();
        const char *cmd = argv[a++];
        if (!strcmp(cmd, "back")) {
            if (ex_back()) continue;
            fprintf(stderr, "no previous page\n");
            return 1;
        }
        if (a == argc) goto usage;
        const char *id = argv[a++];
        int i = find(id);
        if (!strcmp(cmd, "go")) {
            if (ex_go(id)) continue;
        } else if (!strcmp(cmd, "tap")) {
            if (ex_press(i)) continue;
        } else if (!strcmp(cmd, "type") && a < argc) {
            if (ex_input(i, argv[a++])) continue;
        } else
            goto usage;
        fprintf(stderr, "refused %s on '%s'\n", cmd, id);
        return 1;
    }
    static const char *names[] = {"column", "row", "text", "button", "input", "checkbox"};
    for (int i = 0; i < ex_count(); ++i) {
        if (!ex_visible(i)) continue;
        for (int j = ex_parent(i); j >= 0; j = ex_parent(j))
            fputs("  ", stdout);
        const char *tag = *ex_tag(i) ? ex_tag(i) : ex_radio(i) ? "radio" : names[ex_kind(i)];
        printf("%s [%s] %s%s%s\n", tag, *ex_id(i) ? ex_id(i) : ex_dom_id(i),
               ex_kind(i) == EX_TOGGLE ? ex_label(i) : ex_text(i), ex_checked(i) ? " (checked)" : "",
               ex_disabled(i) ? " (disabled)" : "");
    }
    return 0;
usage:
    fputs("usage: exact [tap ID | type ID VALUE | go URL | back] ...\n", stderr);
    return 2;
}
#endif
