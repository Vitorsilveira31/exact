// Compile with SAMPLE_DATA=1 and each of the three original Contracts.
// No host transport is installed. Every source must finish inside C.
#include "exact.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *app;
#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr,"%s:%d: %s\n",app,__LINE__,#test); exit(1); \
} } while(0)

static int find(const char *id) {
    for (int i=0; i<ex_count(); ++i)
        if (ex_visible(i) && !strcmp(ex_id(i),id)) return i;
    return -1;
}

static void idle(void) {
    CHECK(ex_ready());
    for (int i=0; i<ex_request_count(); ++i) {
        CHECK(!ex_request_token(i));
        CHECK(!*ex_request_url(i));
    }
}

static void press(const char *id) {
    int i=find(id);
    CHECK(i>=0 && ex_press(i));
    idle();
}

static void matches(const char *id, const char *text) {
    int i=find(id);
    CHECK(i>=0 && !strcmp(ex_text(i),text));
}

static void notes(void) {
    matches("title-1","Groceries");
    matches("title-2","Ideas");
    press("row-2");
    matches("title","Ideas");
    CHECK(ex_input(find("title"),"Ideas, sorted"));
    press("save");
    CHECK(find("error")<0 && ex_back());
    matches("title-2","Ideas, sorted");
    const char *title="Feijão, \"café\" e pão\n\\ lista";
    press("row-1");
    CHECK(ex_input(find("title"),title));
    press("save");
    CHECK(ex_back());
    matches("title-1",title);
    matches("title-2","Ideas, sorted");
    press("row-2");
    matches("title","Ideas, sorted");
    CHECK(ex_input(find("title"),""));
    press("save");
    CHECK(ex_back());
    matches("title-2","");
    press("row-1");
    matches("title",title);
    CHECK(ex_back());
    CHECK(ex_go("/notes/99") && find("retry-detail")>=0);
    press("retry-detail");
    CHECK(find("retry-detail")>=0);
    ex_init();
    matches("title-1","Groceries");
    matches("title-2","Ideas");
}

static void list(void) {
    int rows=find("rows");
    CHECK(rows>=0 && ex_list_count(rows)==40);
    CHECK(ex_input(find("search"),"Cedar"));
    CHECK(ex_timer_delay(0)==300 && ex_timer_fire(0));
    idle();
    CHECK(!ex_timer_fire(0));
    for (int page=1; page<=4; ++page) {
        char label[32];
        snprintf(label,sizeof label,"Juniper %d.40",page);
        CHECK(ex_list_count(rows)==40*page);
        CHECK(ex_list_bind(rows,40*page-1));
        CHECK(!strcmp(ex_text(rows+1),label));
        ex_list_bind(rows,-1);
        CHECK(ex_event(rows,EX_REACHEND,""));
        idle();
    }
    matches("state","160|5|true|4");
    CHECK(ex_list_count(rows)==160);
    ex_init();
    CHECK(ex_list_count(rows)==40);
}

static void tabs(void) {
    int item=find("row-1");
    CHECK(item>=0 && !strcmp(ex_text(item+1),"Canvas tote"));
    press("row-1");
    matches("detail-title","Product detail");
    CHECK(ex_back());
    press("tab-search");
    matches("search-title","Search products");
    press("tab-home");
    CHECK(find("row-1")>=0);
}

int main(int argc,char **argv) {
    if (argc!=2) return 2;
    app=argv[1];
    ex_init();
    idle();
    if (!strcmp(app,"notes")) notes();
    else if (!strcmp(app,"apple-list")) list();
    else if (!strcmp(app,"apple-tabs")) tabs();
    else return 2;
    idle();
    printf("%s sample data passed\n",app);
    return 0;
}
