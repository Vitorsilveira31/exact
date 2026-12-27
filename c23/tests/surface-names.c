// The surface identifier is a name in its own namespace. An argument
// can read a state, loop binding or match binding with that very name.
#define main run_script
#include "../headless.c"
#undef main

static const char *argument(int i, const char *name) {
    for (int j=0;j<ex_style_count(i);++j)
        if (!strcmp(ex_style_key(i,j),name)) return ex_style_value(i,j);
    return "";
}
int main(void) {
    ex_init();
    const char *seeds[]={"","9","","1","","2"};
    int count=0;
    for (int i=0;i<ex_count();++i) {
        if (!ex_visible(i) || strcmp(ex_tag(i),"canvas")) continue;
        if (count>=6 || strcmp(argument(i,"surface"),"world") ||
            strcmp(argument(i,"seed"),seeds[count])) return 1;
        ++count;
    }
    if (!ex_ready() || count!=6) return 1;
    puts("Surface names and the six scoped argument sets passed");
    return 0;
}
