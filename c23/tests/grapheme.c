// Compare boundaries on scalars so the UCD rows containing U+0000 also run.
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../exact.c"

static void boundaries(const char *path) {
    FILE *input=fopen(path,"r");
    assert(input);
    char row[4096];
    int lines=0, cases=0;
    while (fgets(row,sizeof row,input)) {
        ++lines;
        row[strcspn(row,"#")]=0;
        const char *space=" \t\r\n";
        const char *marker=strtok(row,space);
        if (!marker) continue;
        GraphemeState state={0};
        int scalars=0;
        for (const char *field;(field=strtok(NULL,space));) {
            char *end;
            unsigned long point=strtoul(field,&end,16);
            assert(!*end && point<=0x10ffff);
            assert(marker && (!strcmp(marker,"÷") || !strcmp(marker,"×")));
            if (grapheme_break(&state,(unsigned)point)!=(!strcmp(marker,"÷"))) {
                fprintf(stderr,"%s:%d unexpected boundary at U+%04lX\n",path,lines,point);
                exit(1);
            }
            ++scalars;
            marker=strtok(NULL,space);
        }
        assert(scalars && marker && !strcmp(marker,"÷"));
        ++cases;
    }
    assert(!ferror(input) && cases);
    fclose(input);
    printf("Passed %d Unicode grapheme break cases\n",cases);
}

int main(int argc,char **argv) {
    assert(argc==2);
    boundaries(argv[1]);
    static const struct { const char *s; double n; const char *expected; } inputs[]={
        {"がく",1,"が"},{"か\u3099く",1,"か\u3099"},{"👩‍💻A",1.9,"👩‍💻"},
        {"🇯🇵🇫🇷🇨",2,"🇯🇵🇫🇷"},{"👨‍👩‍👧‍👦!",1,"👨‍👩‍👧‍👦"},
        {"\u1112\u1161\u11ab글",1,"\u1112\u1161\u11ab"},{"\r\na",1,"\r\n"},
        {"가\u1161!",1,"가\u1161"},{"각\u1161!",1,"각"},
        {"क्षि!",1,"क्षि"},{"क्षि!",0.9,""},{"",1,""},{"ab",0,""},{"ab",-1,""},
        {"abc",NAN,""},{"abc",INFINITY,"abc"},{"abc",2,"ab"},
    };
    char out[CAP];
    for (size_t i=0;i<sizeof inputs/sizeof *inputs;++i) {
        const char *part=first_graphemes(out,inputs[i].s,inputs[i].n);
        assert(!overflow && !strcmp(part,inputs[i].expected));
    }
    const char *s="👩‍💻e\u0301!";
    int units;
    s=grapheme_end(s,&units);
    assert(units==5 && !strcmp(s,"e\u0301!"));
    s=grapheme_end(s,&units);
    assert(units==2 && !strcmp(s,"!"));
    s=grapheme_end(s,&units);
    assert(units==1 && !*s);
    assert(grapheme_end(s,&units)==s && !units);
    char long_text[CAP+1];
    memset(long_text,'a',CAP);
    long_text[CAP]=0;
    assert(strlen(first_graphemes(out,long_text,CAP-1))==CAP-1 && !overflow);
    assert(!*first_graphemes(out,long_text,CAP) && overflow);
}
