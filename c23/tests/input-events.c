// Dispatch to the original web-fixture/events model. Native adapters
// decide which physical events reach a field on each platform.
#include "exact.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int node(const char *id) {
    for (int i=0;i<ex_count();++i)
        if (!strcmp(ex_id(i),id)) return i;
    assert(0);
    return -1;
}

static void dispatch(const char *id,int event,const char *payload) {
    int i=node(id);
    assert(ex_event_mask(i)&event);
    assert(ex_event(i,event,payload));
}

static void state(const char *expected) {
    const char *actual=ex_text(node("state"));
    if (strcmp(actual,expected)) fprintf(stderr,"unexpected events %s\n",actual);
    assert(!strcmp(actual,expected));
}

int main(void) {
    ex_init();
    assert(ex_ready());
    state("0||0|0|||||0|0|");
    assert(ex_press(node("press")));
    assert(ex_input(node("input"),"draft"));
    dispatch("focus",EX_FOCUS_EVENT,"{\"target\":\"focus\",\"relatedTarget\":null,\"within\":false}");
    dispatch("blur",EX_BLUR_EVENT,"{\"target\":\"blur\",\"relatedTarget\":\"key\",\"within\":false}");
    dispatch("key",EX_KEY_DOWN,"ArrowRight");
    dispatch("keyup",EX_KEY_UP,"Enter");
    dispatch("keycapture",EX_KEY_CAPTURE,"Tab");
    assert(ex_input(node("change"),"new"));
    dispatch("focusin",EX_FOCUS_IN,"{\"target\":\"focusin\",\"relatedTarget\":null,\"within\":false}");
    dispatch("focusout",EX_FOCUS_OUT,"{\"target\":\"focusout\",\"relatedTarget\":null,\"within\":false}");
    state("1|draft|1|1|ArrowRight|Enter|Tab|new|1|1|");

    int scroll=node("scroll");
    assert(ex_event_mask(scroll)&EX_SCROLL_EVENT);
    assert(!ex_scroll(node("input"),14,45));
    assert(!ex_scroll(scroll,NAN,0));
    assert(!ex_scroll(scroll,12,INFINITY));
    assert(!ex_event(node("focus"),EX_BLUR_EVENT,""));
    assert(!ex_event(node("keyup"),EX_KEY_UP,"\xc0\xaf"));
    assert(ex_scroll(scroll,15,30.5));
    assert(ex_scroll(scroll,0,4));
    state("1|draft|1|1|ArrowRight|Enter|Tab|new|1|1|;15,30.5;0,4");
    const char *rows="[{\"id\":\"1\",\"title\":\"First\"}]";
    assert(ex_respond(0,ex_request_token(0),rows,(int)strlen(rows)));
    assert(!strcmp(ex_text(node("rows")),"1"));
    state("1|draft|1|1|ArrowRight|Enter|Tab|new|1|1|;15,30.5;0,4");
    puts("Native input and scroll model passed");
}
