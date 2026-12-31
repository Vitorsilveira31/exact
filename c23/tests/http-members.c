// Exercise the published request interface with local responses. The order
// and retired-token checks follow web/tests/source_state.rs::steps.
#include "exact.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)

static int node(const char *id) {
    for (int i=0;i<ex_count();++i) if (ex_visible(i) && !strcmp(ex_id(i),id)) return i;
    return -1;
}
static int slot(const char *url) {
    for (int i=0;i<ex_request_count();++i)
        if (ex_request_token(i) && !strcmp(ex_request_url(i),url)) return i;
    fprintf(stderr,"missing request %s\n",url);
    exit(1);
}
static int pending(void) {
    int n=0;
    for (int i=0;i<ex_request_count();++i) n+=ex_request_token(i)>0;
    return n;
}
static void view(const char *id, const char *text) {
    int i=node(id);
    CHECK(i>=0);
    if (strcmp(ex_text(i),text)) {
        fprintf(stderr,"%s: got <%s>, expected <%s>\n",id,ex_text(i),text);
        exit(1);
    }
}
static void reply(const char *url, int status, const char *json) {
    int i=slot(url);
    CHECK(!strcmp(ex_request_method(i),"GET"));
    CHECK(ex_respond_status(i,ex_request_token(i),status,json,(int)strlen(json)));
    CHECK(ex_ready());
}
static void tap(const char *id) { CHECK(ex_press(node(id))); }

static void keyed(void) {
    const char *a="https://items.example/read/a", *b="https://items.example/read/b";
    CHECK(pending()==2);
    view("answers",","); view("pending","true"); view("failed","false");
    reply(b,200,"\"B\"");
    view("answer-1","B"); view("pending","true");
    reply(a,500,"\"failure\"");
    view("failed","true"); view("pending","false");
    tap("remove");
    view("answers","B"); view("failed","false"); CHECK(!pending());
    tap("restore");
    int old=slot(a), token=ex_request_token(old);
    tap("remove");
    CHECK(!pending());
    tap("restore");
    CHECK(pending()==1);
    CHECK(!ex_respond(old,token,"\"late\"",6));
    view("answers",",B");
    reply(a,200,"\"A\"");
    view("answers","A,B");
    tap("refresh");
    view("answers","A,B"); CHECK(pending()==2);
    reply(b,200,"\"fresh\"");
    reply(a,200,"17");
    view("answers","A,fresh"); view("failed","true"); view("pending","false");
    tap("restore");
    view("answers","A,A,fresh"); CHECK(!pending());
    tap("refresh");
    CHECK(pending()==2);
    reply(a,200,"\"next\""); reply(b,200,"{");
    view("answers","next,next,fresh"); view("failed","true");
    tap("refresh");
    reply(a,200,"false"); reply(b,200,"null");
    view("answers","next,next,fresh"); view("failed","true");
    tap("refresh");
    reply(a,200,"\"\""); reply(b,200,"\"ü\"");
    view("answers",",,ü"); view("failed","false"); view("pending","false");
}
static void routed(void) {
    const char *url="https://turn.example/detail-rows/sample";
    CHECK(!pending());
    tap("home"); CHECK(pending()==1);
    int i=slot(url), token=ex_request_token(i);
    CHECK(ex_back()); CHECK(!pending());
    CHECK(!ex_respond(i,token,"\"late\"",6));
    tap("home"); reply(url,200,"\"accepted\"");
    view("summary","accepted"); view("detail-row","accepted");
    CHECK(ex_back()); CHECK(!pending());
    tap("home"); view("summary",""); CHECK(pending()==1);
}
static void records(void) {
    CHECK(pending()==3);
    reply("https://routed-items.example/info",200,"{\"value\":\"HEAD\"}");
    reply("https://routed-items.example/read/b",200,"{\"value\":\"B\"}");
    reply("https://routed-items.example/read/a",200,"{\"value\":\"A\"}");
    view("info","HEAD"); view("answers","A,B"); view("snapshot-1","B");
    tap("remove");
    view("answers","B"); view("snapshot-0","B"); CHECK(!pending());
    tap("reload"); CHECK(pending()==1);
    reply("https://routed-items.example/read/b",200,"{\"value\":4}");
    view("answers","B");
}
static void scalars(void) {
    const char *value="https://fixture.example/answer", *flag="https://fixture.example/flag/true";
    const char *title="https://fixture.example/name", *option="https://fixture.example/optional";
    const char *first="https://fixture.example/score/a%20b", *last="https://fixture.example/score/%2F";
    CHECK(pending()==6);
    reply(value,200,"-12.5");
    reply(flag,200,"true");
    reply(title,200,"{\"title\":\"ready\"}");
    reply(option,200,"null");
    reply(first,200,"2");
    reply(last,200,"7");
    view("value","-12.5"); view("flag","true"); view("title","ready"); view("bad","false/false/false");
    view("optional","true/false"); view("scores","2,7"); view("error","none");
    tap("refresh");
    view("value","-12.5"); view("status","true/true/none");
    reply(value,200,"\"12\""); reply(flag,200,"1"); reply(title,200,"{\"title\":false}");
    reply(option,200,"false"); reply(first,200,"null"); reply(last,200,"10");
    view("bad","true/true/true"); view("optional","true/true");
    view("value","-12.5"); view("status","false/true/shape"); view("title","ready");
    view("scores","2,10"); view("error","shape");
    tap("refresh");
    reply(value,200,"1e500"); reply(flag,200,"false"); reply(title,200,"{}");
    reply(option,200,"7"); reply(first,200,"3"); reply(last,503,"{}");
    view("bad","true/false/true"); view("flag","false"); view("optional","true/false");
    view("scores","3,10"); view("error","error"); CHECK(!pending());
    tap("retry");
    view("status","true/true/none");
    int i=slot(value), old=ex_request_token(i);
    tap("toggle");
    view("status","false/false/none"); view("value","0"); CHECK(!pending());
    tap("reload");
    view("status","false/false/none"); CHECK(!pending());
    tap("toggle");
    view("status","true/false/none"); CHECK(pending()==1);
    CHECK(!ex_respond_status(i,old,503,"{}",2));
    view("status","true/false/none");
    reply(value,503,"{}");
    view("status","false/false/error");
    tap("retry");
    reply(value,200,"42");
    view("status","false/true/none"); view("value","42");
    tap("reload");
    reply(value,503,"{}");
    view("status","false/true/error"); view("value","42");
    tap("retry");
    reply(value,200,"51");
    view("status","false/true/none"); view("value","51"); CHECK(!pending());
}
int main(int argc, char **argv) {
    CHECK(argc==2);
    ex_init();
    CHECK(ex_ready());
    if (!strcmp(argv[1],"src3-items")) keyed();
    else if (!strcmp(argv[1],"turn-shop/back-members")) routed();
    else if (!strcmp(argv[1],"routed-items")) records();
    else if (!strcmp(argv[1],"scalars")) scalars();
    else return 2;
    printf("%s passed\n",argv[1]);
}
