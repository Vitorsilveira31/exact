// Upstream web/tests/sources-requests.rs::journey, observed with the Exact 3
// CLI (open, press, requests, answer, show) on the unchanged requests fixtures.
// Drive the C request boundary without connecting to any of these URLs.
#include "exact.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d: %s\n",__LINE__,#x); exit(1); } } while (0)
#define BASE "https://requests.example"
static int node(const char *id) {
    for (int i=0;i<ex_count();++i) if (ex_visible(i) && !strcmp(ex_id(i),id)) return i;
    fprintf(stderr,"node %s is missing\n",id);
    exit(1);
}
static void same(const char *name,const char *got,const char *want) {
    if (strcmp(got,want)) {
        fprintf(stderr,"%s: got <%s> expected <%s>\n",name,got,want);
        exit(1);
    }
}
static void view(const char *id,const char *want) { same(id,ex_text(node(id)),want); }
static int only_request(void) {
    int slot=-1;
    for(int i=0;i<ex_request_count();++i) if(ex_request_token(i)) {
        CHECK(slot==-1);
        slot=i;
    }
    return slot;
}
static int submitted;
static void reply(const char *method,const char *url,const char *body,int status,const char *answer) {
    int i=only_request();
    CHECK(i>=0);
    same("method",ex_request_method(i),method);
    same("url",ex_request_url(i),url);
    same("body",ex_request_body(i),body);
    if (*body) {
        same("first header",ex_request_header(i,0,0),"X-Client");
        same("client",ex_request_header(i,0,1),"page");
        same("second header",ex_request_header(i,1,0),"X-Schema");
        same("schema",ex_request_header(i,1,1),"one");
    }
    CHECK(!*ex_request_header(i,*body?2:0,0));
    CHECK(!*ex_request_header(i,-1,0) && !*ex_request_header(-1,0,1));
    char json[128];
    int n=snprintf(json,sizeof json,"{\"data\":{\"answer\":{\"title\":\"%s\"}}}",answer);
    CHECK(ex_respond_status(i,ex_request_token(i),status,json,n));
    CHECK(ex_ready());
    CHECK(!*ex_request_header(i,0,0));
    ++submitted;
}
static void frame(const char *draft,const char *answer,int reading,int busy,int broken,const char *saved) {
    view("draft",draft);
    view("answer",answer);
    view("reading",reading?"true":"false");
    view("busy",busy?"true":"false");
    view("broken",broken?"true":"false");
    view("failure",broken?"write: HTTP 403 from " BASE:"");
    view("saved",saved);
}
static void journey(int payload) {
    const char *body=payload ?
        "{\"alpha\":1,\"payload\":{\"absent\":null,\"present\":\"yes\",\"values\":[1,1.5,1000000000000000100],"
        "\"zeta\":\"nested\"},\"zeta\":\"a/b ?\"}" : "";
    const char *method=payload?"POST":"GET";
    const char *read=payload?BASE "/read/a%2Fb%20%3F":BASE "/read";
    const char *yes=payload?BASE "/write/a%2Fb%20%3F":BASE "/write/yes";
    const char *no=payload?yes:BASE "/write/no";
    const char *empty=payload?"nested":"", *on=payload?"nested":"yes", *off=payload?"nested":"no";
    frame(empty,"",1,0,0,"none");
    reply(method,read,body,200,"first");
    frame(empty,"first",0,0,0,"none");
    CHECK(ex_press(node("save")));
    frame(on,"first",0,1,0,"none");
    reply("POST",yes,body,200,"saved");
    frame(on,"first",1,0,0,"saved");
    reply(method,read,body,200,"fresh");
    frame(on,"fresh",0,0,0,"saved");
    CHECK(ex_press(node("save")));
    frame(off,"fresh",0,1,0,"saved");
    reply("POST",no,body,403,"denied");
    frame(off,"fresh",1,0,1,"saved");
    reply(method,read,body,200,"after-failure");
    frame(off,"after-failure",0,0,1,"saved");
    CHECK(ex_press(node("save")));
    frame(on,"after-failure",0,1,0,"saved");
    reply("POST",yes,body,200,"again");
    frame(on,"after-failure",1,0,0,"again");
    reply(method,read,body,200,"last");
    frame(on,"last",0,0,0,"again");
    CHECK(submitted==7);
}
int main(int argc,char **argv) {
    CHECK(argc==2);
    ex_init();
    CHECK(ex_ready());
    if(!strcmp(argv[1],"resource")) {
        view("answer",""); view("reading","true");
        reply("POST",BASE "/read","{\"payload\":{\"absent\":null,\"values\":[1,1.5]}}",200,"reply");
        view("answer","reply"); view("reading","false");
    } else journey(!strcmp(argv[1],"app"));
    CHECK(only_request()==-1);
    printf("requests/%s HTTP: %d replies passed\n",argv[1],submitted);
}
