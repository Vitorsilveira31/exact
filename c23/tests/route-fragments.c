// Replay the original editor-steps.contract through the public model API.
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
    return 0;
}
