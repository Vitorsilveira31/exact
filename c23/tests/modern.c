// Runs against the current Contract entry point. No live network requests.
#include "exact.h"
#include <stdio.h>
#include <string.h>
static int errors;
#define CHECK(c)                                                                                        \
    do {                                                                                                \
        if (!(c)) {                                                                                     \
            fprintf(stderr, "%s:%d: %s\n", app, __LINE__, #c);                                          \
            ++errors;                                                                                   \
        }                                                                                               \
    } while (0)
#define EQ(x, y) (!strcmp(x, y))
static const char *app;
static int find(const char *id) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && (EQ(ex_id(i), id) || EQ(ex_dom_id(i), id))) return i;
    return -1;
}
static int text(const char *s) {
    for (int i = 0; i < ex_count(); ++i)
        if (ex_visible(i) && EQ(ex_text(i), s)) return i;
    return -1;
}
static const char *style(int i, const char *key) {
    for (int j = 0; j < ex_style_count(i); ++j)
        if (EQ(ex_style_key(i, j), key)) return ex_style_value(i, j);
    return "";
}
static void press(const char *s) { CHECK(ex_press(find(s))); }
static void tap(const char *s) {
    int i = text(s);
    while (i >= 0 && !ex_pressable(i))
        i = ex_parent(i);
    CHECK(ex_press(i));
}
static void deliver_page(int slot, int start, int last) {
    char data[4096];
    int n=snprintf(data,sizeof data,"{\"last\":%s,\"rows\":[",last?"true":"false");
    for(int i=start;i<start+30;++i)
        n+=snprintf(data+n,sizeof data-n,"%s{\"id\":\"%d\",\"title\":\"Tile %d\"}",
                    i==start?"":",",i,i);
    n+=snprintf(data+n,sizeof data-n,"]}");
    CHECK(ex_respond(slot,ex_request_token(slot),data,n));
}
static int service(const char *name) {
    for (int i=0;i<ex_service_count();++i)
        if (ex_service_token(i)>0 && EQ(name,ex_service_name(i))) return i;
    CHECK(0);
    return -1;
}
static void respond(int i,const char *json) {
    int token=ex_request_token(i);
    CHECK(token && ex_respond(i,token,json,(int)strlen(json)));
    CHECK(!ex_respond(i,token,json,(int)strlen(json)));
}
#include "modern-documents.h"
static void local_chat(void) {
    CHECK(find("offline")>=0 && !ex_request_token(0) && !ex_request_token(1));
    press("connect");
    CHECK(EQ(ex_request_method(1),"GET") && EQ(ex_request_url(1),"http://127.0.0.1:11434/api/tags"));
    CHECK(ex_respond_status(1,ex_request_token(1),503,"{}",2));
    CHECK(find("failed")>=0);
    press("connect");
    respond(1,"{\"models\":[{\"name\":\"sample\",\"size\":3300000000}]}");
    int list=find("models");
    CHECK(ex_list_count(list)==1 && ex_list_bind(list,0));
    CHECK(text("3.3 GB")>=0);
    press("model-0");
    CHECK(EQ(ex_text(find("selected")),"sample") && ex_disabled(find("review")));
    CHECK(ex_input(find("draft"),"Tea?"));
    press("review");
    CHECK(!ex_request_token(0) && find("outgoing")>=0);
    CHECK(ex_take_focus_target()==find("review-text"));
    CHECK(ex_event(0,65536,"Escape") && ex_prevented());
    CHECK(find("review")>=0);
    press("review");
    press("send");
    CHECK(EQ(ex_request_url(0),"http://127.0.0.1:11434/api/chat") && EQ(ex_request_method(0),"POST"));
    CHECK(EQ(ex_request_body(0),"{\"model\":\"sample\",\"messages\":[{\"role\":\"user\",\"content\":\"Tea?\"}],\"stream\":false}"));
    respond(0,"{\"message\":{\"role\":\"assistant\",\"content\":\"Green.\"},\"done\":true}");
    CHECK(EQ(ex_text(find("reply")),"Green."));
    press("copy-reply");
    CHECK(EQ(ex_effect_kind(),"copyText") && strstr(ex_effect_args(),"Green."));
    ex_effect_pop();
    press("new-message");
    CHECK(EQ(ex_text(find("draft")),""));
    CHECK(ex_input(find("draft"),"Next"));
    press("review");
    press("include");
    press("stream");
    press("send");
    CHECK(strstr(ex_request_body(0),"Tea?") && strstr(ex_request_body(0),"Green."));
    int token=ex_request_token(0);
    const char *lines="{\"message\":{\"role\":\"assistant\",\"content\":\"Café\"},\"done\":false}\n"
                      "{\"message\":{\"role\":\"assistant\",\"content\":\"!\"},\"done\":true}";
    int split=(int)(strstr(lines,"é")-lines)+1;
    CHECK(ex_chat_feed(0,token,lines,split,0));
    CHECK(ex_chat_feed(0,token,lines+split,(int)strlen(lines)-split,1));
    CHECK(!ex_chat_feed(0,token,NULL,0,1));
    CHECK(EQ(ex_text(find("reply")),"Café!"));
    press("older");
    CHECK(EQ(ex_text(find("reply")),"Green."));
    press("latest");
    press("export-chat");
    press("save-chat");
    CHECK(EQ(ex_effect_kind(),"saveFile") && strstr(ex_effect_args(),"Tea?") && strstr(ex_effect_args(),"Café!"));
    ex_effect_pop();
    press("export-format");
    press("save-markdown");
    CHECK(strstr(ex_effect_args(),"## Assistant"));
    ex_effect_pop();
    press("cancel-export");
    press("new-message");
    CHECK(ex_input(find("draft"),"Stop"));
    press("review");
    press("send");
    token=ex_request_token(0);
    press("stop");
    CHECK(token>0 && !ex_request_token(0) && !ex_chat_feed(0,token,lines,(int)strlen(lines),1));
    CHECK(ex_event(0,131072,"") && ex_prevented() && find("decision")>=0);
    press("stay");
}
static void notes(void) {
    const char *one="{\"id\":1,\"title\":\"Groceries\"}";
    const char *two="{\"id\":2,\"title\":\"Ideas\"}";
    const char *list="[{\"id\":1,\"title\":\"Groceries\",\"pinned\":true},{\"id\":2,\"title\":\"Ideas\"}]";
    respond(0,list);
    CHECK(find("pinned-1")>=0 && find("pinned-2")<0);
    press("row-1");
    CHECK(EQ(ex_location(),"/notes/1"));
    CHECK(EQ(ex_request_url(1),"https://notes.example/notes/1"));
    press("save");
    CHECK(ex_request_token(2)==0);
    int stale=ex_request_token(1);
    CHECK(ex_back());
    CHECK(!ex_respond(1,stale,one,(int)strlen(one)));
    press("row-2");
    CHECK(EQ(ex_text(find("title")),""));
    respond(1,two);
    CHECK(EQ(ex_text(find("title")),"Ideas"));
    CHECK(ex_input(find("title"),"Ideas, sorted"));
    press("save");
    CHECK(EQ(ex_request_method(2),"PATCH") && EQ(ex_request_url(2),"https://notes.example/notes/2"));
    CHECK(EQ(ex_request_body(2),"{\"id\":\"2\",\"title\":\"Ideas, sorted\"}"));
    CHECK(ex_respond_status(2,ex_request_token(2),500,"{}",2) && find("error")>=0);
    press("save");
    respond(2,"{\"id\":2,\"title\":\"Ideas, sorted\"}");
    CHECK(find("error")<0 && ex_request_token(0)>0);
    respond(0,list);
    CHECK(ex_back());
    press("row-1");
    CHECK(EQ(ex_text(find("title")),""));
    CHECK(ex_input(find("title"),"New title") && ex_input(find("title"),""));
    press("save");
    CHECK(EQ(ex_request_body(2),"{\"id\":\"1\",\"title\":\"\"}"));
    ex_init();
    CHECK(ex_go("/notes/1"));
    CHECK(ex_respond_status(0,ex_request_token(0),500,"{}",2));
    CHECK(ex_respond_status(1,ex_request_token(1),500,"{}",2));
    CHECK(find("retry-list")>=0 && find("retry-detail")>=0);
    CHECK(ex_input(find("title"),"Remember this"));
    press("retry-detail");
    CHECK(find("retry-list")>=0 && find("retry-detail")<0);
    press("retry-list");
    CHECK(find("retry-list")<0);
    respond(0,list);
    respond(1,one);
    CHECK(EQ(ex_text(find("title")),"Remember this"));
    CHECK(ex_go("/unknown") && find("not-found")>=0);
    press("not-found-home");
    CHECK(EQ(ex_location(),"/"));
}
static void fixture(void) {
    CHECK(find("marketing-page")>=0 && ex_asset_size(find("hero-image"))>0);
    press("nav-counter");
    press("counter-increment");
    CHECK(EQ(ex_text(find("counter-value")),"1"));
    press("nav-products");
    press("filter-storage");
    CHECK(EQ(ex_location(),"/products?category=storage"));
    CHECK(find("product-fold-box")>=0 && find("product-paper-lamp")<0);
    press("product-fold-box");
    CHECK(EQ(ex_location(),"/products/fold-box?category=storage"));
    CHECK(find("product-detail")>=0 && find("product-missing")<0);
    press("cart-add");
    CHECK(EQ(ex_text(find("cart-badge")),"Cart: 1"));
    press("product-return");
    CHECK(EQ(ex_location(),"/products?category=storage"));
    press("filter-light");
    CHECK(find("product-fold-box")<0 && find("product-paper-lamp")>=0);
    CHECK(ex_go("/products/not-here") && find("product-missing")>=0);
    press("nav-docs");
    press("article-images-link");
    CHECK(EQ(ex_location(),"/docs#images") && find("article-table")>=0);
    press("nav-form");
    CHECK(ex_input(find("reply-address"),"example"));
    press("form-submit");
    CHECK(find("form-error")>=0);
    CHECK(ex_input(find("reply-address"),"a@example.net") && ex_submit(find("reply-address")));
    CHECK(find("form-success")>=0);
    press("nav-live");
    CHECK(EQ(ex_text(find("live-count")),"0 updates"));
    CHECK(ex_timer_delay(0)==1000);
    press("live-mark");
    for(int j=0;j<5;++j) CHECK(ex_timer_fire(0));
    CHECK(ex_timer_delay(0)<0 && text("Shelf cleared")>=0 && text("Marked")>=0);
    press("nav-home");
    press("nav-live");
    CHECK(EQ(ex_text(find("live-count")),"0 updates") && text("Unmarked")>=0);
    CHECK(ex_go("/missing-page") && find("notfound-page")>=0);
}
static void terminal(void) {
    int i=find("terminal-1");
    CHECK(i>0 && EQ(style(i,"name"),"shell 1") && EQ(style(i,"work"),"lines"));
    ex_terminal_tick(i,0);
    CHECK(ex_terminal_size(i)==13);
    CHECK(ex_terminal_tick(i,100) && text("shell 1: 10000 lines")>=0);
    CHECK(strstr(ex_terminal_row(i,19,20),"#9999"));
    ex_terminal_scroll(i,-19.5);
    CHECK(strstr(ex_terminal_row(i,19,20),"#9979"));
    CHECK(ex_terminal_offset(i,20)==.5 && ex_terminal_offset(i,40)==0);
    CHECK(strstr(ex_terminal_row(i,21,20),"#9981"));
    press("newest");
    ex_terminal_tick(i,200);
    CHECK(ex_terminal_offset(i,20)==0);
    CHECK(strstr(ex_terminal_row(i,19,20),"#10000"));
    ex_terminal_zoom(i,.1);
    CHECK(ex_terminal_size(i)==6);
    ex_terminal_zoom(i,100);
    CHECK(ex_terminal_size(i)==40);
    press("rest");
    ex_terminal_tick(i,220);
    ex_terminal_tick(i,1220);
    CHECK(strstr(ex_terminal_row(i,19,20),"#10000"));
    press("measure");
    ex_terminal_tick(i,1230);
    CHECK(ex_terminal_frame(i)==1 && strlen(ex_terminal_row(i,59,60))==200);
    ex_terminal_tick(i,1246);
    ex_terminal_tick(i,61230);
    CHECK(ex_terminal_frame(i)==0 && strstr(ex_text(find("title-1")),"3 frames"));
    press("lines");
    for(int j=2;j<=5;++j) {
        press("open");
        char id[24];
        snprintf(id,sizeof id,"terminal-%d",j);
        ex_terminal_tick(find(id),61300);
        ex_terminal_tick(find(id),61400);
    }
    CHECK(ex_terminal_frame(find("terminal-5"))==-1 && text("Only four terminals can run at once.")>=0);
    press("close-1");
    CHECK(find("terminal-1")<0 && find("terminal-2")>=0);
    for (int j=2;j<=5;++j) {
        char id[24], title[48];
        snprintf(id,sizeof id,"terminal-%d",j);
        snprintf(title,sizeof title,"shell %d: 10000 lines",j);
        ex_terminal_tick(find(id),61500);
        ex_terminal_tick(find(id),61600);
        CHECK(text(title)>=0);
    }
    CHECK(ex_terminal_frame(find("terminal-5"))==0 && text("Only four terminals can run at once.")<0);
}
static void viewer(void) {
    int i=0;
    while (i<ex_count() && !EQ(ex_tag(i),"live-video")) ++i;
    CHECK(i<ex_count() && EQ(style(i,"source"),"http://127.0.0.1:8090/frames"));
    CHECK(EQ(style(i,"paused"),"false") && EQ(style(i,"relay"),"false"));
    CHECK(!ex_event(i,65536,"{}"));
    CHECK(ex_event(i,65536,"{\"width\":640,\"height\":480}") && text("Live")>=0);
    CHECK(ex_event(i,131072,"{\"kind\":\"focus\"}") && text("focus")>=0);
    tap("Pause");
    CHECK(text("Paused")>=0 && EQ(style(i,"paused"),"true"));
    tap("Resume");
    CHECK(text("Connecting")>=0 && EQ(style(i,"paused"),"false"));
    tap("Send input to loopback");
    CHECK(EQ(style(i,"relay"),"true"));
    CHECK(ex_event(i,32768,"Unavailable") && text("Unavailable")>=0);
    CHECK(EQ(style(i,"relay"),"false"));
    CHECK(ex_event(i,262144,"Disconnected") && text("Disconnected")>=0);
}
static void pages(int form) {
    int i = find(form ? "form" : "article");
    CHECK(i >= 0 && EQ(ex_tag(find("reference")), "reference-page"));
    CHECK(!*ex_page_html("/../app.json") && !*ex_page_html("https://example.org/"));
    CHECK(!ex_event(find("reference"),65536,"Ignored"));
    if (form) {
        CHECK(EQ(style(i,"src"),"http://127.0.0.1:8080/"));
        CHECK(strstr(ex_page_html("/"),"Plant labels"));
        CHECK(EQ(ex_page_html("/"),ex_page_html("/index.html")));
        tap("Type Maple");
        CHECK(EQ(ex_effect_kind(),"type"));
        CHECK(EQ(ex_effect_args(),"{\"target\":\"form\",\"selector\":\"#name\",\"text\":\"Maple\"}"));
        ex_effect_pop();
        CHECK(ex_event(i,65536,"Typed") && text("Typed")>=0);
        tap("Preview");
        CHECK(EQ(ex_effect_kind(),"click") && strstr(ex_effect_args(),"#preview"));
        ex_effect_pop();
        CHECK(ex_event(i,131072,"Label updated"));
        tap("Read result");
        CHECK(EQ(ex_effect_kind(),"read") && strstr(ex_effect_args(),"#result"));
        ex_effect_pop();
        CHECK(ex_event(i,65536,"Plant · Maple"));
        CHECK(text("Label updated")>=0 && text("Plant · Maple")>=0);
    } else {
        CHECK(strstr(ex_page_html("/article.html"),"Salt marsh"));
        CHECK(*ex_page_html("/shore.html") && *ex_page_html("/notes.css") && *ex_page_html("/reference.html"));
        CHECK(!*ex_page_html("/"));
        const char *buttons[]={"Focus article","Float or dock","Show or hide","Compare snapshot","Toggle inspection"};
        const char *commands[]={"focus","float","toggle","capture","inspect"};
        for (int j=0;j<5;++j) {
            tap(buttons[j]);
            CHECK(EQ(ex_effect_kind(),commands[j]) && EQ(ex_effect_args(),"{\"target\":\"article\"}"));
            ex_effect_pop();
            CHECK(ex_event(i,65536,commands[j]) && text(commands[j])>=0);
        }
    }
}
static void sentry(void) {
    const char *coupon = "0123456789abcdef0123456789abcdef";
    const char *feedback = "fedcba9876543210fedcba9876543210";
    const double start = 1760000000123.;
    int i = service("startReporting");
    CHECK(ex_disabled(find("send")));
    CHECK(ex_report_start(i, ex_service_token(i), -1));
    press("retry");
    CHECK(ex_report_start(i, ex_service_token(i), start));
    CHECK(!ex_disabled(find("message")));
    ex_set_time(16.25);
    CHECK(ex_timer_fire(0));
    ex_set_time(32.75);
    CHECK(ex_timer_fire(1));
    i = service("checkoutDisplayed");
    int token = ex_service_token(i);
    const char *env = ex_report_envelope(i, token, feedback, start + 33);
    CHECK(strstr(env,"\"start_timestamp\":1760000000.123"));
    CHECK(strstr(env,"\"time_to_full_display\":{\"unit\":\"millisecond\",\"value\":32}"));
    CHECK(ex_report_finish(i, token, 1));
    press("send");
    i = service("applyCoupon");
    token = ex_service_token(i);
    CHECK(!*ex_report_envelope(i, token, "invalid", start + 34));
    env = ex_report_envelope(i, token, coupon, start + 34);
    CHECK(strstr(env,"CheckoutError") && strstr(env,"demo-customer") && strstr(env,coupon));
    CHECK(ex_report_finish(i, token, 1) && !ex_report_finish(i, token, 1));
    CHECK(EQ(ex_text(find("event-id")), coupon) && ex_disabled(find("feedback")));
    CHECK(ex_input(find("note"),"  no \"coupon\"  "));
    press("feedback");
    i = service("sendFeedback");
    token = ex_service_token(i);
    env = ex_report_envelope(i, token, feedback, start + 35);
    CHECK(strstr(env, feedback) && strstr(env, coupon) && strstr(env, "\"message\":\"no \\\"coupon\\\"\""));
    CHECK(ex_report_finish(i, token, 0));
    CHECK(EQ(ex_text(find("note")), "  no \"coupon\"  "));
    press("feedback");
    token = ex_service_token(i);
    CHECK(*ex_report_envelope(i, token, feedback, start + 36));
    CHECK(ex_report_finish(i, token, 1) && find("feedback-sent") >= 0);
    press("message");
    i = service("sendMessage");
    token = ex_service_token(i);
    env = ex_report_envelope(i, token, feedback, start + 37);
    CHECK(strstr(env, "Checkout opened") && !strstr(env, "customer") && !strstr(env, coupon));
    CHECK(ex_report_finish(i, token, 1) && EQ(ex_text(find("event-id")), feedback));
    CHECK(EQ(ex_text(find("note")), ""));
}
static void koma(void) {
    CHECK(find("ready")>=0 && find("status")<0 && !ex_service_token(0));
    tap("Capture all displays");
    CHECK(EQ(ex_text(find("status")),"Capturing"));
    int i=service("captureScreens");
    int token=ex_service_token(i);
    CHECK(token && !ex_press(text("Capture all displays")));
    const char *summary="\"Displays: 1. Pointer on display 1 at pixel (8, 9), 96 DPI.\"";
    CHECK(ex_service_reply(i,token,summary,(int)strlen(summary)));
    CHECK(EQ(ex_text(find("status")),"Displays: 1. Pointer on display 1 at pixel (8, 9), 96 DPI."));
    CHECK(!ex_service_token(i) && !ex_service_reply(i,token,NULL,0));
    ex_init();
    tap("Capture all displays");
    CHECK(ex_service_reply(i,ex_service_token(i),NULL,0));
    CHECK(EQ(ex_text(find("status")),"Capture failed. Restart Koma to retry."));
}
static void forms(void) {
    const char *pencils="{\"id\":1,\"title\":\"Pencils\",\"quantity\":3}";
    const char *folders="{\"id\":2,\"title\":\"Folders\",\"quantity\":5}";
    const char *pens="{\"id\":1,\"title\":\"Pens\",\"quantity\":4}";
    char list[256];
    CHECK(ex_go("/items/0") && find("loading-item")>=0);
    CHECK(!ex_input(find("title"),"too soon"));
    CHECK(ex_back() && find("items-pane")>=0 && find("title")<0);
    snprintf(list,sizeof list,"[%s,%s]",pencils,folders);
    respond(0,list);
    press("item-1");
    CHECK(find("loading-item")>=0 && EQ(style(find("title"),"readonly"),"true"));
    CHECK(EQ(ex_request_url(1),"http://127.0.0.1:43189/api/items/1"));
    respond(1,pencils);
    CHECK(EQ(ex_text(find("title")),"Pencils"));
    CHECK(ex_input(find("title"),"  ") && find("title-error")>=0);
    CHECK(EQ(style(find("title"),"aria-invalid"),"true"));
    CHECK(ex_input(find("quantity"),"1.25") && find("quantity-error")>=0);
    CHECK(ex_disabled(find("save")));
    CHECK(ex_input(find("quantity"),"4") && ex_input(find("title"),"Pens"));
    CHECK(ex_back() && find("discard-dialog")>=0);
    press("keep-editing");
    CHECK(ex_submit(find("quantity")) && ex_disabled(find("save")));
    CHECK(!ex_input(find("title"),"not while saving"));
    CHECK(EQ(ex_request_method(2),"PATCH"));
    CHECK(EQ(ex_request_body(2),"{\"id\":\"1\",\"title\":\"Pens\",\"quantity\":4}"));
    CHECK(ex_respond_status(2,ex_request_token(2),409,"{}",2));
    CHECK(ex_request_token(0)>0 && ex_request_token(1)>0);
    respond(0,list);
    respond(1,pencils);
    CHECK(EQ(ex_text(find("title")),"Pens") && EQ(ex_text(find("quantity")),"4"));
    CHECK(find("save-error")>=0 && !ex_disabled(find("save")));
    press("save");
    respond(2,pens);
    snprintf(list,sizeof list,"[%s,%s]",pens,folders);
    respond(0,list);
    respond(1,pens);
    CHECK(EQ(ex_text(find("title")),"Pens") && find("save-error")<0);
    CHECK(ex_input(find("title"),"Unsaved"));
    press("other-item");
    respond(1,folders);
    CHECK(EQ(ex_text(find("title")),"Folders"));
    press("items-tab");
    press("keep-stack");
    CHECK(ex_back());
    respond(1,pens);
    CHECK(EQ(ex_text(find("title")),"Unsaved"));
    press("cancel");
    press("discard-edits");
    CHECK(find("items-pane")>=0);
    press("settings-tab");
    press("preference");
    press("reminders");
    CHECK(ex_checked(find("reminders")));
    CHECK(ex_input(find("frequency"),"weekly"));
    press("details");
    CHECK(EQ(ex_text(find("interval")),"weekly") && text("Reminders on")>=0);
    CHECK(ex_back());
    press("meaning");
    CHECK(ex_input(find("meaning-field"),"Things"));
    press("save-meaning");
    CHECK(EQ(ex_text(find("summary-value")),"Things"));
    press("items-tab");
    CHECK(text("Quantity: 4")>=0);
}
static void frame(void) {
    int i=find("finder");
    CHECK(i>0 && EQ(ex_tag(i),"camera-preview") && EQ(style(i,"feed"),"auto"));
    tap("Enable camera");
    int slot=service("enable");
    CHECK(ex_service_reply(slot,ex_service_token(slot),"\"denied\"",8));
    CHECK(EQ(style(i,"feed"),"denied") && ex_event(i,65536,"denied"));
    tap("Open Settings");
    CHECK(EQ(ex_effect_kind(),"settings") && EQ(ex_effect_args(),"{\"target\":\"finder\"}"));
    ex_effect_pop();
    tap("Try sample");
    CHECK(EQ(style(i,"feed"),"sample") && ex_event(i,65536,"sample"));
    CHECK(EQ(style(i,"grid"),"false") && text("SAMPLE")>=0);
    int dial=find("grid")+1;
    CHECK(EQ(style(dial,"background-color"),"light-dark(#EAE9E0, #303335)"));
    press("grid");
    CHECK(EQ(style(i,"grid"),"true") && EQ(style(dial,"background-color"),"light-dark(#222420, #F7F6EF)"));
    press("timer");
    press("shutter");
    CHECK(EQ(ex_effect_kind(),"shutter") && EQ(ex_effect_args(),"{\"target\":\"finder\",\"delay\":true}"));
    ex_effect_pop();
    CHECK(ex_event(i,65536,"review") && ex_event(i,131072,"#10AFCC"));
    CHECK(text("Copy #10AFCC")>=0);
    press("copy");
    CHECK(text("Copied #10AFCC")>=0 && EQ(ex_effect_kind(),"copyText") &&
          EQ(ex_effect_args(),"{\"text\":\"#10AFCC\"}"));
    ex_effect_pop();
    press("retake");
    CHECK(EQ(ex_effect_kind(),"retake"));
    ex_effect_pop();
    CHECK(!*ex_effect_kind());
}
static void crop(const char *data) {
    press("edit");
    int slot=service("edit");
    CHECK(EQ(ex_service_args(slot),"{}"));
    CHECK(ex_service_reply(slot,ex_service_token(slot),data,(int)strlen(data)));
}
static void badge(void) {
    int preview=0;
    while(preview<ex_count() && !EQ(ex_tag(preview),"badge-preview"))++preview;
    CHECK(ex_visible(preview) && !*style(preview,"token") && text("Original")>=0);
    CHECK(ex_gap(find("edit"))==10);
    crop("{\"token\":\"\",\"size\":\"\"}");
    CHECK(text("Cancelled. Your badge is unchanged.")>=0 && find("reset")<0);
    crop("{\"token\":\"crop-a\",\"size\":\"512 × 512\"}");
    CHECK(EQ(style(preview,"token"),"crop-a") && text("512 × 512")>=0);
    CHECK(text("Edit again")>=0 && text("Badge ready. Edit again or start over.")>=0);
    crop("{\"token\":\"\",\"size\":\"\"}");
    CHECK(EQ(style(preview,"token"),"crop-a") && text("512 × 512")>=0);
    press("reset");
    CHECK(text("Crop badge")>=0 && !*style(preview,"token"));
    crop("{\"error\":\"Unavailable\"}");
    CHECK(text("Editor unavailable. Try again.")>=0);
}
static void stock(const char *saved, const char *expected, int write) {
    int i=service("tally"), token=ex_service_token(i);
    const char *result=ex_stock_update(i,token,saved,(int)strlen(saved));
    CHECK(EQ(result,expected));
    CHECK(ex_stock_commit(i,token,write));
    CHECK(!ex_stock_commit(i,token,write));
}
static void stocktake(void) {
    CHECK(text("Stocktake")>=0 && text("Try LIME-42")>=0);
    CHECK(EQ(style(find("list"),"background-color"),"#DDE6D8"));
    CHECK(EQ(style(find("add"),"background-color"),"#17392D"));
    press("sample");
    stock("[]","[[\"LIME-42\",1]]",1);
    CHECK(text("Total units · 1")>=0 && text("LIME-42")>=0);
    press("more");
    stock("[[\"LIME-42\",1]]","[[\"LIME-42\",2]]",1);
    CHECK(EQ(ex_text(find("quantity")),"2"));
    press("less");
    stock("[[\"LIME-42\",2]]","[[\"LIME-42\",1]]",1);
    press("copy");
    int i=service("copyLabel");
    CHECK(EQ(ex_service_args(i),"{\"text\":\"LIME-42\"}"));
    CHECK(ex_service_reply(i,ex_service_token(i),"true",4));
    CHECK(text("Label copied")>=0);
    press("scan");
    i=service("requestCamera");
    CHECK(ex_service_reply(i,ex_service_token(i),"false",5));
    CHECK(text("Camera unavailable. Enter a code instead.")>=0 && find("stop")<0);
    press("scan");
    i=service("requestCamera");
    CHECK(ex_service_reply(i,ex_service_token(i),"true",4));
    int camera=0;
    while(camera<ex_count() && !EQ(ex_tag(camera),"camera-box"))++camera;
    CHECK(ex_visible(camera) && ex_event(camera,EX_SCANNED,"  A.4  "));
    CHECK(!ex_visible(camera));
    stock("[[\"LIME-42\",1]]","[[\"A.4\",1],[\"LIME-42\",1]]",1);
    CHECK(text("Total units · 2")>=0 && text("A.4")>=0);
    press("list");
    stock("[[\"LIME-42\",1],[\"A.4\",1]]","[[\"A.4\",1],[\"LIME-42\",1]]",1);
    CHECK(EQ(ex_text(find("summary")),"A.4  ·  1\nLIME-42  ·  1"));
    tap("Done");
    CHECK(ex_input(find("code"),"a+b"));
    press("add");
    stock("[]","",0);
    CHECK(text("Use 1–48 letters, digits, dots, underscores or dashes.")>=0);
    press("sample");
    stock("[[\"x\",1],[\"x\",2]]","",0);
    press("sample");
    stock("[[\"x\",0.1]]","",0);
    press("sample");
    stock("[]","[[\"LIME-42\",1]]",0);
    CHECK(find("selected")<0 && EQ(ex_text(find("code")),"LIME-42"));
    ex_init();
    press("sample");
    stock("[]","[[\"LIME-42\",1]]",1);
    press("less");
    stock("[[\"LIME-42\",1]]","[]",1);
    CHECK(text("Total units · 0")>=0);
}
static int release(const char *id, int kind, double value) {
    return ex_gesture(find(id),kind,0,value,1,0,0,0);
}
static void gestures(void) {
    CHECK(ex_gesture_mask(find("swipe-card"))==6);
    CHECK(release("swipe-card",EX_SWIPE_RIGHT,0) && text("Swipes: 1 (right)")>=0);
    CHECK(release("swipe-card",EX_SWIPE_LEFT,0) && text("Swipes: 2 (left)")>=0);
    CHECK(!release("swipe-row-Row B",EX_SWIPE_RIGHT,0));
    CHECK(release("swipe-row-Row B",EX_SWIPE_LEFT,0) && find("swipe-row-Row B")<0);
    CHECK(find("swipe-row-Row C")>=0);
    int photo=find("photo-card");
    CHECK(!ex_gesture(photo,EX_TRANSFORM_RELEASE,20,30,-1,0,0,0));
    CHECK(ex_gesture(photo,EX_TRANSFORM_RELEASE,20,30,1.5,0,0,0));
    CHECK(EQ(style(photo,"translate"),"20px 30px") && EQ(style(photo,"scale"),"1.5"));
    CHECK(release("photo-card",EX_DOUBLE_CLICK,0) && EQ(style(photo,"scale"),"1"));
    CHECK(release("hold-drag-card",EX_LONG_PRESS,0));
    CHECK(release("hold-drag-card",EX_PAN_RELEASE,0) && text("Holds: 1 · Drops: 1")>=0);
    CHECK(release("height-drawer",EX_HEIGHT_RELEASE,124) && text("Drawer: 124px")>=0);
    press("toggle-drawer");
    CHECK(text("Drawer: 64px")>=0);
    CHECK(release("detent-sheet",EX_DETENT_RELEASE,-110) && text("Detent: -110px")>=0);
    press("close-sheet");
    CHECK(text("Detent: 0px")>=0);
    press("tab-reorder");
    int single=find("single-list"),todo=find("col-todo"),done=find("col-done");
    CHECK(!release("swipe-card",EX_SWIPE_LEFT,0));
    CHECK(EQ(ex_row_key(find("single-grip-t2")),"t2"));
    CHECK(ex_reorder(single,"t3","t1","single-list"));
    CHECK(text("1. Single List (t3, t1, t2, t4)")>=0);
    CHECK(ex_reorder(single,"t1","","single-list"));
    CHECK(text("1. Single List (t3, t2, t4, t5)")>=0);
    CHECK(!ex_reorder(done,"t1","","single-list"));
    CHECK(!ex_reorder(done,"bad","","col-todo"));
    CHECK(!ex_reorder(todo,"c1","bad","col-todo"));
    CHECK(ex_reorder(done,"c2","","col-todo"));
    CHECK(ex_reorder(done,"c3","c2","col-todo"));
    CHECK(text("2. Group Board (Todo: c1 | Done: c3,c2)")>=0);
    CHECK(text("Drops: 4 · c3:col-todo->col-done@c2")>=0);
    CHECK(ex_reorder(todo,"c2","c1","col-done"));
    CHECK(text("2. Group Board (Todo: c2,c1 | Done: c3)")>=0);
    press("reset-reorder");
    CHECK(text("Drops: 0 · none")>=0);
}
static void answer(int slot, int status, const char *data) {
    CHECK(ex_respond_status(slot, ex_request_token(slot), status, data, (int)strlen(data)));
}
static void studio(void) {
    const char *stale =
        "{\"design\":\"d0\",\"bounds\":{\"live\":2,\"refreshes\":3},\"cards\":["
        "{\"name\":\"Paper\",\"host\":\"web\",\"live\":false,\"refreshing\":false,\"current\":false},"
        "{\"name\":\"Ink\",\"host\":\"linux\",\"live\":true,\"refreshing\":false,\"current\":true,"
        "\"preview\":{\"design\":\"d0\",\"preview\":{\"url\":\"/ink\",\"seen\":["
        "{\"texts\":{\"test_id\":\"a\",\"texts\":[\"One\",\"Two\"]}},"
        "{\"style\":{\"test_id\":\"b\",\"property\":\"fill\",\"value\":\"red\"}}]}}}]}";
    const char *ready =
        "{\"design\":\"d1\",\"bounds\":{\"live\":2,\"refreshes\":3},\"cards\":["
        "{\"name\":\"Paper\",\"host\":\"web\",\"live\":true,\"refreshing\":false,\"current\":true},"
        "{\"name\":\"Ink\",\"host\":\"linux\",\"live\":false,\"refreshing\":false,\"current\":true}]}";
    CHECK(ex_request_count()==4 && EQ(ex_request_method(0),"GET"));
    CHECK(EQ(ex_request_url(0),"http://127.0.0.1:4740/board"));
    answer(0,200,stale);
    CHECK(text("One · Two")>=0 && text("fill red")>=0);
    CHECK(text("no preview")>=0 && ex_timer_delay(0)==250);
    CHECK(ex_timer_fire(0) && ex_request_token(0));
    answer(0,200,stale);
    CHECK(ex_timer_delay(0)==250);
    press("deselect-Ink");
    CHECK(EQ(ex_request_url(2),"http://127.0.0.1:4740/deselect/Ink"));
    CHECK(EQ(ex_request_method(2),"POST") && !*ex_request_body(2));
    answer(2,200,"{\"accepted\":true,\"refused\":null}");
    answer(0,200,ready);
    CHECK(!ex_timer_fire(0) && text("One · Two")<0);
    press("select-Ink");
    CHECK(EQ(ex_request_url(1),"http://127.0.0.1:4740/select/Ink"));
    answer(1,200,"{\"accepted\":false,\"refused\":{\"code\":\"limit\",\"message\":\"Full\",\"fix\":\"Remove\"}}");
    answer(0,200,ready);
    CHECK(text("Full")>=0 && text("Remove")>=0);
    press("select-Ink");
    answer(1,409,"{}");
    CHECK(text("select: HTTP 409 from http://127.0.0.1:4740")>=0 && text("Full")<0 && text("Remove")<0);
    CHECK(ex_request_token(0) && EQ(ex_request_url(0),"http://127.0.0.1:4740/board"));
    answer(0,200,ready);
    CHECK(!ex_request_token(0) && ex_input(find("colour"),"in\"digo"));
    press("edit");
    CHECK(EQ(ex_request_body(3),"{\"token\":\"note.ink\",\"value\":\"in\\\"digo\"}"));
    CHECK(EQ(ex_request_method(3),"POST") &&
          EQ(ex_request_url(3),"http://127.0.0.1:4740/edit"));
    answer(3,200,"{\"accepted\":true}");
    answer(0,200,ready);
    CHECK(!ex_request_token(0) && !*ex_request_body(3));
}
int main(int argc, char **argv) {
    if (argc != 2) return 2;
    app = argv[1];
    ex_init();
    CHECK(ex_ready() && ex_modern());
    if (EQ(app,"duo-lab")) duo();
    else if (EQ(app,"caltrain")) caltrain();
    else if (EQ(app,"shop")) shop();
    else if (EQ(app,"sheet")) sheet();
    else if (EQ(app,"files")) files();
    else if (EQ(app,"fieldbook")) fieldbook();
    else if (EQ(app,"sdui-demo")) sdui_demo();
    else if (EQ(app,"player")) player();
    else if (EQ(app,"chat")) chat_history();
    else if (EQ(app, "local-chat")) local_chat();
    else if (EQ(app, "notes")) notes();
    else if (EQ(app, "web-fixture")) fixture();
    else if (EQ(app, "surface-terminal")) terminal();
    else if (EQ(app, "live-video")) viewer();
    else if (EQ(app, "form-check") || EQ(app, "reading-room")) pages(EQ(app, "form-check"));
    else if (EQ(app, "sentry")) sentry();
    else if (EQ(app, "koma")) koma();
    else if (EQ(app, "navigation-forms")) forms();
    else if (EQ(app, "frame")) frame();
    else if (EQ(app, "badge")) badge();
    else if (EQ(app, "stocktake")) stocktake();
    else if (EQ(app, "apple-gestures")) gestures();
    else if (EQ(app, "studio")) studio();
    else if (EQ(app, "hello")) {
        CHECK(ex_count() == 1 && text("Hello world") == 0);
    } else if (EQ(app, "forma-starter")) {
        CHECK(text("0 actions") >= 0);
        press("starter-primary");
        CHECK(text("1 action") >= 0);
        press("starter-secondary");
        press("starter-tertiary");
        press("starter-icon");
        CHECK(text("4 actions") >= 0);
    } else if (EQ(app, "apple-alerts")) {
        press("open");
        CHECK(ex_dialog() == find("alert"));
        press("keep");
        CHECK(ex_dialog() < 0 && text("keep|1") >= 0);
        press("open");
        press("remove");
        CHECK(text("remove|2") >= 0);
        press("open-guarded");
        CHECK(ex_dismiss());
        CHECK(ex_dialog() == find("guarded") && text("cancels:1") >= 0);
        ex_init();
        press("open-sheet");
        CHECK(ex_height(find("sheet")) == 240);
        tap("Resize");
        CHECK(ex_height(find("sheet")) == 288);
        press("close-sheet");
        CHECK(text("none|1") >= 0);
    } else if (EQ(app, "apple-appearance")) {
        CHECK(ex_disabled(find("styled-disabled")));
        press("toggle-disabled");
        press("styled-disabled");
        CHECK(text("1") >= 0);
        press("advance");
        CHECK(EQ(style(find("faded"), "opacity"), "0.5"));
        int i = ex_parent(text("Valleys"));
        CHECK(ex_event(i, EX_HOVER, "true") && text("Lake") >= 0);
        CHECK(ex_event(i, EX_HOVER, "false") && text("Water") >= 0);
        CHECK(!ex_event(i, EX_HOVER, "1"));
    } else if (EQ(app, "process-identity")) {
        CHECK(!strcmp(ex_request_url(0), "local:processIdentity"));
        CHECK(find("identity") < 0);
        int old = ex_request_token(0);
        press("refresh");
        CHECK(!ex_respond(0, old, "\"stale\"", 7));
        CHECK(ex_respond(0, ex_request_token(0), "\"id-1\"", 6));
        CHECK(text("id-1") == find("identity") && find("identity") >= 0);
        press("refresh");
        CHECK(find("identity") < 0);
        CHECK(ex_respond(0, ex_request_token(0), "[]", 2));
        CHECK(text("Could not read the identifier") >= 0);
        press("refresh");
        CHECK(ex_respond(0, ex_request_token(0), "\"id-1\"", 6));
        CHECK(text("id-1") >= 0);
    } else if (EQ(app, "apple-images")) {
        CHECK(EQ(ex_request_url(0), "http://127.0.0.1:1/rows"));
        char data[2048] = "[";
        int at = 1;
        for (int i = 0; i < 12; ++i)
            at +=
                snprintf(data + at, sizeof data - at, "%s{\"id\":%d,\"url\":\"http://127.0.0.1:1/%s\"}",
                         i ? "," : "", i, i == 11 ? "slow" : "image");
        data[at++] = ']';
        data[at] = 0;
        CHECK(ex_respond(0, ex_request_token(0), data, at));
        CHECK(find("photo-11") >= 0 && find("photo-12") < 0);
        CHECK(EQ(ex_text(find("photo-11")), "http://127.0.0.1:1/slow"));
        CHECK(EQ(style(find("photo-4"), "object-fit"), "scale-down"));
        press("repoint");
        CHECK(EQ(ex_text(find("photo-11")), "http://127.0.0.1:1/fast"));
        press("cache");
        CHECK(EQ(style(find("photo-0"), "-exact-tint-color"), "red"));
        int img = find("asset");
        CHECK(ex_asset_size(img) > 8 && !memcmp(ex_asset_data(img), "\x89PNG", 4));
        CHECK(ex_event(img, EX_IMAGE_LOAD, "") && text("Bundled image loaded") > 0);
        CHECK(ex_event(find("failed"), EX_IMAGE_ERROR, "unavailable") &&
              text("Remote image: unavailable") > 0);
        press("retire");
        CHECK(find("photo-0") < 0);
    } else if (EQ(app, "apple-navigation")) {
        CHECK(EQ(ex_location(),"/") && !ex_can_back());
        CHECK(EQ(style(find("external"),"href"),"https://example.com"));
        CHECK(!ex_press(find("external")));
        press("detail");
        CHECK(EQ(ex_location(),"/detail") && text("1 move")>=0 && text("Home")<0);
        CHECK(EQ(ex_role(find("detail-ready")),"status"));
        CHECK(ex_back() && text("1")>=0 && !ex_can_back());
        press("chrome");
        CHECK(EQ(style(ex_parent(find("home-body")),"navigationBar"),"transparent"));
        press("chrome");
        CHECK(EQ(style(ex_parent(find("home-body")),"navigationBar"),"none"));
        press("pad");
        CHECK(EQ(style(find("home-body"),"padding-top"),"env(safe-area-inset-top)"));
        press("sheet");
        CHECK(ex_modal()>=0 && EQ(ex_detents(),"medium large"));
        CHECK(text("Home")>=0 && !ex_press(find("detail")));
        press("sheet-bar");
        CHECK(EQ(style(ex_modal(),"navigationBar"),"transparent"));
        press("sheet-reload");
        CHECK(find("sheet-body")<0);
        press("sheet-load");
        CHECK(EQ(style(find("sheet-body"),"padding-top"),"max(96px, var(--exact-safe-area-inset-top, 0px))"));
        CHECK(ex_back() && !*ex_detents());
        press("reset");
        press("fit");
        CHECK(ex_modal()>=0 && EQ(ex_detents(),"fit-content large"));
        int pane=ex_parent(text("Resize sheet"));
        CHECK(ex_height(pane)==240);
        tap("Resize sheet");
        CHECK(ex_height(pane)==288);
        tap("Close sheet");
        CHECK(!ex_can_back() && ex_modal()<0);
    } else if (EQ(app, "apple-list")) {
        int list=find("rows"), search=find("search");
        CHECK(ex_request_count()==3 && EQ(ex_request_url(0),"https://list.example/rows/1"));
        CHECK(ex_event(list,EX_REACHEND,"") && !ex_request_token(1));
        CHECK(ex_input(search,"bl") && ex_timer_delay(0)==300);
        int generation=ex_timer_token(0);
        CHECK(generation && ex_input(search,"blue") && ex_timer_token(0)!=generation);
        CHECK(ex_timer_fire(0) && !ex_timer_fire(0));
        CHECK(EQ(ex_request_url(2),"https://list.example/search/blue"));
        int previous=ex_request_token(2);
        CHECK(ex_input(search,"a/b ?") && ex_timer_fire(0));
        CHECK(EQ(ex_request_url(2),"https://list.example/search/a%2Fb%20%3F"));
        CHECK(!ex_respond(2,previous,"{}",2));
        CHECK(ex_respond(2,ex_request_token(2),"{\"rows\":[]}",11));
        CHECK(ex_input(search,"cancel"));
        press("close-search");
        CHECK(!ex_timer_token(0) && !ex_timer_fire(0) && !ex_request_token(2));
        deliver_page(0,0,0);
        CHECK(ex_list_count(list)==30 && ex_list_offset(list,30)==30*44);
        CHECK(ex_list_bind(list,29) && EQ(ex_text(list+1),"Tile 29"));
        CHECK(ex_event(list,EX_REACHEND,"") && EQ(ex_request_url(1),"https://list.example/rows/2"));
        int token=ex_request_token(1);
        CHECK(ex_event(list,EX_REACHEND,"") && ex_request_token(1)==token);
        CHECK(ex_respond(1,token,"{}",2) && ex_list_count(list)==30);
        CHECK(ex_event(list,EX_REACHEND,"") && ex_request_token(1)!=token);
        deliver_page(1,30,0);
        CHECK(ex_list_count(list)==60);
        CHECK(ex_event(list,EX_REACHEND,"") && EQ(ex_request_url(1),"https://list.example/rows/3"));
        deliver_page(1,60,1);
        CHECK(ex_event(list,EX_REACHEND,"") && !ex_request_token(1));
        CHECK(text("90|4|true|6")>=0 && ex_list_count(list)==90);
        for(int j=0;j<90;++j){
            char expected[40];
            snprintf(expected,sizeof expected,"Tile %d",j);
            CHECK(ex_list_bind(list,j) && EQ(ex_text(list+1),expected));
        }
        ex_init();
        CHECK(ex_list_count(list)==0 && !ex_timer_token(0));
    } else if (EQ(app, "surface-meter")) {
        int i = find("meter");
        CHECK(i >= 0 && EQ(style(i, "surface"), "meter") && EQ(style(i, "level"), "0.4"));
        CHECK(text("Zoom 1") >= 0 && ex_meter_fraction(i) == (float)0.4);
        press("low");
        CHECK(ex_meter_fraction(i) == .25 && text("Level 0.25") >= 0);
        CHECK(ex_message(i, "tap") && text("Taps 1") >= 0);
        CHECK(!ex_message(find("high"), "tap") && !ex_meter_pinch(i, -1));
        for (int k = 0; k < 3; ++k) CHECK(ex_meter_pinch(i, 1.5));
        CHECK(text("Zoom 3.4") >= 0 && ex_meter_fraction(i) == .84375);
        press("high");
        CHECK(ex_meter_fraction(i) == 1);
        CHECK(ex_meter_pinch(i, 9) && text("Zoom 8") >= 0);
        CHECK(ex_meter_pinch(i, .001) && text("Zoom 1") >= 0 && ex_meter_fraction(i) == .75);
        CHECK(ex_event(i, EX_IMAGE_ERROR, "failed") && text("failed") >= 0);
    } else if (EQ(app, "apple-tabs")) {
        CHECK(ex_request_count() == 1);
        const char *data = "[{\"id\":12,\"title\":\"Bottle\"}]";
        CHECK(ex_respond(0, ex_request_token(0), data, (int)strlen(data)));
        CHECK(text("Bottle") >= 0);
        press("row-12");
        CHECK(find("detail-title") >= 0);
        CHECK(ex_back());
        press("tab-search");
        CHECK(find("search-title") >= 0);
        press("tab-saved");
        CHECK(find("saved-title") >= 0);
        press("cover");
        CHECK(find("cover-panel") >= 0);
        press("uncover");
        CHECK(find("cover-panel") < 0);
        ex_init();
        data = "[{\"id\":\"12\",\"title\":\"bad\"}]";
        CHECK(ex_respond(0, ex_request_token(0), data, (int)strlen(data)));
        CHECK(text("bad") < 0);
    } else if (EQ(app, "apple-vectors")) {
        CHECK(find("search") > 0 && find("row-icon-7") > 0);
        press("icon-button");
        CHECK(text("Pressed") >= 0 && EQ(style(find("search"), "stroke"), "red"));
        press("disable");
        CHECK(!ex_press(find("disabled-button")));
        press("unrelated");
        CHECK(EQ(ex_text(find("ticks")), "1"));
    } else if (EQ(app, "apple-fields")) {
        int field = find("name");
        CHECK(EQ(style(field, "inputmode"), "text"));
        CHECK(EQ(ex_placeholder(field), "Your name"));
        press("advance");
        CHECK(EQ(ex_placeholder(field), "Full name"));
        CHECK(EQ(style(find("tinted"), "placeholder-color"), "#0000ffff"));
        press("advance");
        CHECK(!*ex_placeholder(field));
        CHECK(!*style(find("tinted"), "placeholder-color"));
    } else if (EQ(app, "apple-text")) {
        CHECK(EQ(style(find("title"), "line-clamp"), "2"));
        CHECK(EQ(style(find("old-price"), "text-decoration-line"), "line-through"));
        CHECK(EQ(style(find("definition"), "min-height"), "2lh"));
        CHECK(EQ(style(find("strip"), "scroll-snap-type"), "x mandatory"));
    } else if (EQ(app, "product-tabs")) {
        tap("Stock");
        CHECK(text("12 in stock.") >= 0);
        tap("Reviews");
        CHECK(text("4.8 from 210 reviews.") >= 0);
        tap("Reload");
        CHECK(EQ(style(ex_parent(text("4.8 from 210 reviews.")), "aria-busy"), "false"));
        tap("Delete item");
        CHECK(text("Cancel") >= 0);
        tap("Cancel");
        CHECK(text("Cancel") < 0);
    } else if (EQ(app, "tier2-text")) {
        CHECK(text("bold") >= 0 && EQ(ex_tag(text("bold")), "strong"));
        CHECK(text("serif italic") >= 0);
        tap("190 pt");
        tap("330 pt");
        CHECK(text("Contract → CoreLayout → exact-text · 330 pt · Long-press text to select & copy") >=
              0);
    } else
        return 2;
    printf("%s: %d failures\n", app, errors);
    return errors != 0;
}
