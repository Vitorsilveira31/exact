// Match the Tick DataSource and UI checks in contract/cli/tests/it/lists.rs.
// The original fixture has one button to call pick("b").
#define main run_script
#include "../headless.c"
#undef main

int ex_test_reply(const char *source, const char *body);
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"empty-list failed at %d: %s\n",__LINE__,#x); return 1; } } while (0)
static int text(const char *id,const char *expected) {
    int node=find(id);
    return node>=0 && !strcmp(ex_text(node),expected);
}
int main(void) {
    CHECK(ex_test_reply("tick", "[{\"id\":\"a\",\"tags\":[\"x\"]},{\"id\":\"b\",\"tags\":[]}]"));
    ex_init();
    CHECK(ex_ready());
    CHECK(text("count","0 coins"));
    CHECK(text("shown",""));
    CHECK(text("picked",""));
    CHECK(text("fn",""));
    CHECK(text("tags","0 tags"));
    CHECK(ex_press(find("tick")));
    CHECK(text("count","2 coins"));
    CHECK(text("shown",""));
    CHECK(ex_press(find("toggle")));
    CHECK(text("shown","a,b"));
    CHECK(ex_press(find("toggle")));
    CHECK(text("shown",""));
    CHECK(ex_press(find("pick-b")));
    CHECK(text("picked","b"));

    // A fresh run without the selected ID exercises the empty result.
    CHECK(ex_test_reply("tick", "[{\"id\":\"zzz\",\"tags\":[]}]"));
    ex_init();
    CHECK(ex_press(find("tick")));
    CHECK(text("count","1 coins"));
    CHECK(ex_press(find("pick-b")));
    CHECK(text("picked",""));

    // A missing field must still refuse the answer.
    CHECK(ex_test_reply("tick", "[{\"id\":\"a\"}]"));
    ex_init();
    CHECK(!ex_press(find("tick")));
    CHECK(text("count","0 coins"));
    puts("Empty list and typed mutation reply passed");
    return 0;
}
