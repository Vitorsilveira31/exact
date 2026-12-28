// Select the same language tables through the native entry points as on Web.
#include "exact.h"
#include <stdio.h>
#include <string.h>

int main(int argc,char **argv) {
    for (int arg=1;arg<argc;++arg) {
        if (!ex_language(argv[arg])) return 1;
        ex_init();
        if (!ex_ready()) return 1;
        for (int i=0;i<ex_count();++i)
            if (ex_visible(i) && !strncmp(ex_id(i),"probe-",6))
                printf("%s\t%s\t%s\n",ex_language_tag(),ex_id(i),ex_text(i));
    }
}
