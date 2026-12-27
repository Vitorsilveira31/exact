// Exercise the same record construction and editing sequence as
// contract/cli/tests/it/records.rs, including that runner's Echo provider.
#define main run_script
#include "../headless.c"
#undef main

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"records failed at %d: %s\n",__LINE__,#x); return 1; } } while (0)
static int text(const char *id,const char *expected) {
    int node=find(id);
    return node>=0 && !strcmp(ex_text(node),expected);
}
int main(void) {
    ex_init();
    CHECK(ex_ready());
    CHECK(text("title","Groceries"));
    CHECK(text("body","eggs"));
    CHECK(text("pinned","loose"));
    CHECK(text("dirty","clean"));
    CHECK(text("note","n1 Groceries eggs."));
    CHECK(text("preview","preview"));
    CHECK(text("echoed","Groceries pinned"));
    CHECK(ex_press(find("retitle")));
    CHECK(text("title","Errands"));
    CHECK(text("body","eggs"));
    CHECK(text("dirty","dirty"));
    CHECK(ex_press(find("pin")));
    CHECK(text("pinned","pinned"));
    CHECK(text("title","Errands"));
    CHECK(ex_press(find("blank")));
    CHECK(text("title","Fresh"));
    CHECK(text("body",""));
    CHECK(text("pinned","loose"));
    CHECK(ex_press(find("inline")));
    CHECK(text("title","Inline"));
    CHECK(text("body","b"));
    CHECK(text("pinned","pinned"));
    CHECK(ex_press(find("save")));
    CHECK(text("dirty","clean"));
    CHECK(text("echoed","Inline pinned"));
    CHECK(ex_press(find("retitle")));
    CHECK(ex_press(find("retitle")));
    CHECK(text("dirty","dirty"));
    CHECK(ex_press(find("inline")));
    CHECK(text("dirty","clean"));
    CHECK(ex_press(find("discard")));
    CHECK(text("title","Inline"));
    puts("Record edits, derived copies and test echoes passed");
    return 0;
}
