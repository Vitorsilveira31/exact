// Exercise the host API used to project several text siblings from one row.
#include "exact.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #test); exit(1); } } while (0)

static void bind_row(int root, int row) {
    CHECK(ex_list_bind(root, row));
    CHECK(ex_ready());
    for (int i = root + 1; i < ex_list_end(root); ++i) {
        if (!ex_visible(i)) continue;
        CHECK(row >= 0);
        CHECK(ex_parent(i) == root && ex_kind(i) == EX_TEXT);
        CHECK(*ex_id(i) && ex_has_text(i));
        printf("%d%c%s%c", row, 0, ex_id(i), 0);
        fwrite(ex_text(i), 1, (size_t)ex_text_length(i), stdout);
        putchar(0);
    }
}

int main(void) {
    static char response[65536];
    size_t size = fread(response, 1, sizeof response, stdin);
    CHECK(size && size < sizeof response && !ferror(stdin));
    ex_init();
    CHECK(ex_ready() && ex_request_count() == 1);
    CHECK(!strcmp(ex_request_url(0), "https://expr.example/rows"));
    int token = ex_request_token(0);
    int root = 0;
    CHECK(ex_parent(root) == -1 && ex_kind(root) == EX_COLUMN);
    CHECK(ex_text_fragments(root) && ex_list_end(root) == ex_count());
    CHECK(!ex_list_count(root) && !ex_list_bind(root, 0));
    CHECK(ex_respond(0, token, response, (int)size));
    CHECK(ex_ready() && !ex_request_token(0));
    int rows = ex_list_count(root);
    CHECK(!ex_list_bind(root, rows));
    for (int row = 0; row < rows; ++row) bind_row(root, row);
    // A late answer for the completed request must not replace the data.
    CHECK(!ex_respond(0, token, "[]", 2));
    CHECK(ex_list_count(root) == rows);
    bind_row(root, -1);
    for (int row = rows; row-- > 0;) bind_row(root, row);
    bind_row(root, -1);
    CHECK(!ex_request_token(0));
}
