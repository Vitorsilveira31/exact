// Replay editor visits and restore a tabbed history through the model API.
#include "exact.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(test) do { if (!(test)) { \
    fprintf(stderr,"%s:%d at '%s': %s\n",__FILE__,__LINE__,ex_location(),#test); \
    exit(1); \
} } while (0)

static void location(const char *expected) {
    CHECK(ex_ready());
    if (strcmp(ex_location(),expected)) {
        fprintf(stderr,"expected '%s', got '%s'\n",expected,ex_location());
        exit(1);
    }
}

static int visible(const char *text) {
    int found=-1;
    for (int i=0;i<ex_count();++i) {
        if (!ex_visible(i) || strcmp(ex_text(i),text)) continue;
        CHECK(found<0);
        found=i;
    }
    if (found<0) {
        fprintf(stderr,"missing '%s' at '%s'\n",text,ex_location());
        exit(1);
    }
    return found;
}

#ifdef TEST_ROUTE_HISTORY
// Exercise the Web history entry points with the same native C test runner.
#include "../exact.c"
#include "../web-navigation.h"

static void refused(const char *path, int tab, int depth, int id) {
    unsigned char before[sizeof model];
    memcpy(before, &model, sizeof model);
    CHECK(!ex_query_arrive(path, tab, depth, id));
    CHECK(ex_ready() && !memcmp(before, &model, sizeof model));
}

int main(void) {
    const char *first = "/stories/first%20story?edition=one&page=2#chapter";
    const char *later = "/stories/first%20story?edition=one&page=3#next";
    ex_init();
    CHECK(ex_query_arrive(first, 0, 0, 0));
    int story = ex_history_id(0, 1);
    CHECK(ex_query_arrive("/desk#notes", 0, 0, 0));
    int desk = ex_history_id(1, 0), next = ex_history_next();
    CHECK(ex_history_selected() == 1 && story >= 0 && desk >= 0 && story != desk);
    refused("/stories/other?edition=one", 0, 2, story);
    refused("/stories/first%20story?edition=two", 0, 2, story);
    refused("/desk", 0, 2, story);
    refused(first, 0, 2, desk);
    refused(first, 0, 2, next);
    location("/desk#notes");
    CHECK(ex_query_arrive(later, 0, 2, story));
    location(later);
    visible("first story/first story");
    CHECK(ex_back());
    location("/");
    // The departed child can be restored by Forward only at a valid location.
    refused("/stories/.%2E", 0, 2, story);
    refused("/stories/invalid?", 0, 2, story);
    refused("/stories/invalid?page=01", 0, 2, story);
    refused("/desk", 0, 1, story);
    CHECK(ex_query_arrive(first, 0, 2, story));
    location(first);
    CHECK(ex_history_id(0, 1) == story && ex_history_next() == next);
    CHECK(ex_history_id(1, 0) == desk && !strcmp(ex_history_field(1, 0, 3), "notes"));
    return 0;
}
#else
static void press(const char *caption) {
    int button=visible(caption);
    while (button>=0 && !ex_pressable(button)) button=ex_parent(button);
    CHECK(button>=0 && ex_press(button));
}

static const char *href(int node) {
    for (int i=0;i<ex_style_count(node);++i)
        if (!strcmp(ex_style_key(node,i),"href")) return ex_style_value(node,i);
    return "";
}

// The fixture exposes top(nav).id as the main element's navigationKey.
static const char *visit_key(void) {
    for (int i=0;i<ex_count();++i)
        if (ex_visible(i) && !strcmp(ex_tag(i),"main") && *ex_nav_key(i)) return ex_nav_key(i);
    CHECK(0);
    return "";
}

static void visit(const char *list,const char *title,const char *id) {
    char editor[80],sentence[96],picker[96],label[80];
    snprintf(editor,sizeof editor,"%s/%s/edit",list,id);
    snprintf(sentence,sizeof sentence,"%s/sentence",editor);
    snprintf(picker,sizeof picker,"%s/picker",editor);
    snprintf(label,sizeof label,"Sentence %s",id);

    // A direct child URL must reconstruct its parents without earlier visits.
    ex_init();
    CHECK(ex_ready() && ex_go(sentence));
    location(sentence);
    visible(label);
    CHECK(ex_can_back());
    press("Back");
    location(editor);
    char key[64];
    snprintf(key,sizeof key,"%s",visit_key());
    int link=visible("Sentence");
    CHECK(!strcmp(ex_tag(link),"link"));
    CHECK(!strcmp(href(link),sentence));
    CHECK(ex_press(link));
    location(sentence);
    CHECK(strcmp(visit_key(),key));
    visible(label);
    press("Back");
    location(editor);
    CHECK(!strcmp(visit_key(),key));
    press("Pick");
    location(picker);
    CHECK(strcmp(visit_key(),key));
    press("Done");
    location(editor);
    CHECK(!strcmp(visit_key(),key));
    press("Close");
    location(list);
    visible(title);
    CHECK(!ex_can_back());

    // The model's back action must also preserve the editor's uint capture.
    ex_init();
    CHECK(ex_ready() && ex_go(picker));
    location(picker);
    visible("Done");
    CHECK(ex_back());
    location(editor);
    CHECK(!strcmp(href(visible("Sentence")),sentence));
    CHECK(ex_back());
    location(list);
    visible(title);
}

int main(void) {
    visit("/cards","Cards","7");
    visit("/archive","Archive","7");
    visit("/cards","Cards","0");
    visit("/archive","Archive","9007199254740991");
    CHECK(!ex_go("/cards/-1/edit/sentence"));
    CHECK(!ex_go("/archive/01/edit/picker"));
    CHECK(!ex_go("/archive/9007199254740992/edit/sentence"));
    location("/archive");
    visible("Archive");
    ex_init();
    CHECK(ex_go("/edit/42?source=old#summary"));
    location("/cards/42/edit/sentence?source=old#summary");
    visible("Sentence 42");
    CHECK(ex_back());
    location("/cards/42/edit");
    CHECK(!ex_go("/edit/0042"));
    location("/cards/42/edit");
    CHECK(ex_press(visible("History")));
    location("/archive");
    visible("Archive");
    return 0;
}
#endif
