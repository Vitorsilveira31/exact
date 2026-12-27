// Run the upstream script, then inspect the committed queue before
// dispatch. No clipboard operation or other host action is invoked.
#define main run_script
#include "../headless.c"
#undef main

static int effect(const char *kind,const char *args) {
    if (strcmp(ex_effect_kind(),kind) || strcmp(ex_effect_args(),args)) {
        fprintf(stderr,"expected %s %s, got %s %s\n",kind,args,ex_effect_kind(),ex_effect_args());
        return 0;
    }
    ex_effect_pop();
    return 1;
}
int main(void) {
    if (run_script()) return 1;
    ex_init();
    int rows=0;
    for (int i=0;i<ex_count();++i) {
        if (!*ex_row_key(i)) {
            if (ex_row_key_type(i)!=EX_KEY_NONE) return 1;
        } else {
            if (ex_row_key_type(i)!=EX_KEY_STRING || strcmp(ex_row_key(i),ex_text(i))) return 1;
            ++rows;
        }
    }
    if (rows!=3) return 1;
    const char *scroll="scrollIntoView";
    const char *end="{\"id\":\"rows\",\"key\":\"c\",\"block\":\"end\"}";
    const char *nearest="{\"id\":\"go\",\"block\":\"nearest\"}";
    if (!ex_press(find("go")) || !effect(scroll,end) || *ex_effect_kind()) return 1;
    if (!ex_press(find("element")) || !effect(scroll,nearest) || *ex_effect_kind()) return 1;
    for (int pass=0;pass<2;++pass) {
        if (!ex_press(find("mixed")) ||
            !effect("copyText","{\"text\":\"before\"}") ||
            !effect(scroll,"{\"id\":\"rows\",\"key\":\"a\",\"offset\":0}") ||
            !effect(scroll,nearest) ||
            !effect(scroll,end) ||
            !effect("copyText","{\"text\":\"after\"}") ||
            *ex_effect_kind()) return 1;
    }
    puts("scrollIntoView: committed destinations, explicit zero offset and order passed");
    return 0;
}
