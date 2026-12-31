// Drive the original Feed through the same request API used by Web.
#include "exact.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int node(const char *id) {
    for (int i=0;i<ex_count();++i)
        if (ex_visible(i) && !strcmp(ex_id(i),id)) return i;
    assert(0 && "missing visible node");
    return -1;
}
static void tap(const char *id) { assert(ex_press(node(id))); }
static void view(const char *items,const char *state) {
    assert(ex_ready());
    assert(!strcmp(ex_text(node("feed")),items));
    assert(!strcmp(ex_text(node("feed-state")),state));
}
static int request(const char *after) {
    int slot=-1;
    for (int i=0;i<ex_request_count();++i) if (ex_request_token(i)>0) {
        assert(slot==-1);
        slot=i;
    }
    if (!after) {
        assert(slot==-1);
        return slot;
    }
    assert(slot>=0);
    char url[128];
    snprintf(url,sizeof url,"https://items.example/page?after=%s",after);
    assert(!strcmp(ex_request_url(slot),url));
    assert(!strcmp(ex_request_method(slot),"GET"));
    assert(!strcmp(ex_request_header(slot,0,0),"X-Client"));
    assert(!strcmp(ex_request_header(slot,0,1),"limits"));
    return slot;
}
static void reply(const char *after,int status,const char *body) {
    int i=request(after);
    assert(ex_respond_status(i,ex_request_token(i),status,body,(int)strlen(body)));
}
#ifdef CHECK_PAGE_FAILURES
static void error_text(const char *expected) {
    const char *actual=ex_text(node("tail-error"));
    if (strcmp(actual,expected)) fprintf(stderr,"tail error expected '%s', got '%s'\n",expected,actual);
    assert(!strcmp(actual,expected));
}
static void failure_details(void) {
    ex_init();
    tap("open-feed");
    reply("",503,"{}"); error_text("");
    tap("retry");
    reply("",200,"{\"items\":[\"a\"],\"next\":\"b\"}");
    tap("more"); error_text("");
    reply("b",200,"{\"items\":[0]}");
    error_text("shape|items.page: unexpected response shape|");
    tap("retry"); error_text("");
    reply("b",200,"{\"items\":[\"bad\"],\"next\":\"b\"}");
    tap("more"); request(NULL);
    error_text("pagination|non-advancing pagination cursor|");
    tap("retry"); error_text("");
    reply("b",200,"{\"items\":[\"b\"],\"next\":\"c\"}");
    tap("more");
    reply("c",0,""); error_text("offline|Network error|");
    tap("retry"); error_text("");
    reply("c",-1,""); error_text("timeout|the request took too long|");
    tap("retry"); error_text("");
    reply("c",503,"{}"); error_text("error|items.page: HTTP 503 from https://items.example|");
    // Each item fits, but the projected label exceeds the output buffer.
    char item[221], body[1200];
    memset(item,'x',sizeof item-1);
    item[sizeof item-1]=0;
    snprintf(body,sizeof body,"{\"items\":[\"%s\",\"%s\",\"%s\",\"%s\",\"%s\"]}",item,item,item,item,item);
    tap("retry");
    reply("c",200,body);
    view("a,b","failed more"); error_text("error|ValueTooLarge|");
    tap("reload"); error_text(""); view("a,b","pending");
    reply("",503,"{}"); error_text(""); view("a,b","failed");
    tap("retry");
    reply("",200,body); error_text(""); view("a,b","failed");
    tap("retry");
    reply("",200,"{\"items\":[\"x\"],\"next\":\"b\"}");
    view("x","still"); error_text("");
    tap("more");
    int slot=request("b"), token=ex_request_token(slot);
    tap("reload");
    assert(!ex_respond_status(slot,token,503,"{}",2));
    reply("",200,"{\"items\":[\"y\"],\"next\":\"z\"}");
    view("y","pending"); error_text("");
    reply("z",200,"{\"items\":[\"z\"],\"next\":\"next\"}");
    view("y,z","still"); error_text("");
    tap("more"); reply("next",0,""); error_text("offline|Network error|");
    tap("open-feed"); request(NULL);
    tap("open-feed"); view("","pending"); error_text("");
    reply("",200,"{\"items\":[\"fresh\"]}");
    view("fresh","still"); error_text("");
}
#endif
int main(void) {
#ifdef CHECK_PAGE_FAILURES
    failure_details();
#endif
    ex_init();
    request(NULL);
    tap("open-feed"); view("","pending");
    tap("more"); tap("retry");
    reply("",503,"{}"); view("","failed");
    tap("more"); request(NULL);
    tap("retry"); view("","pending");
    reply("",200,"{\"items\":[\"a\"],\"next\":\"a +/é\"}");
    view("a","still");
    tap("retry"); request(NULL);
    tap("more"); view("a","pending");
    const char *encoded="a%20%2B%2F%C3%A9";
    int slot=request(encoded), token=ex_request_token(slot);
    tap("more"); tap("retry");
    assert(ex_request_token(slot)==token);
    reply(encoded,200,"{\"items\":[42]}"); view("a","failed more");
    tap("more"); request(NULL);
    tap("retry"); view("a","pending");
    assert(!ex_respond(slot,token,"{}",2));
    reply(encoded,200,"{\"items\":[\"bad\"],\"next\":\"a +/é\"}");
    view("a","failed more");
    tap("retry");
    reply(encoded,200,"{\"items\":[\"b\"],\"next\":\"\"}");
    view("a,b","still");
    // An empty string is still a cursor. Only a missing or null token ends the list.
    tap("more"); reply("",200,"{\"items\":[\"c\"],\"next\":null}");
    tap("more"); tap("retry"); request(NULL); view("a,b,c","still");

    ex_init();
    tap("open-feed");
    // The original limit counts pages, including pages with no items.
    for (int i=0;i<10;++i) {
        char body[64], after[16]="";
        if (i) {
            snprintf(after,sizeof after,"%d",i);
            tap("more");
        }
        snprintf(body,sizeof body,"{\"items\":[],\"next\":\"%d\"}",i+1);
        reply(after,200,body);
        view("","still");
    }
    tap("more"); tap("retry"); request(NULL);
}
