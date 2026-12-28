// Test the four normalization forms in engine/stdlib/src/tests.rs.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../exact.c"
#ifndef EX_NORMALIZE
#include "../normalize.h"
#endif

static void verify_forms(const char *const row[5],int line) {
    // UAX #15 conformance. Even the normalized columns are inputs.
    static const int expect[4][5]={
        {1,1,1,3,3}, {2,2,2,4,4}, {3,3,3,3,3}, {4,4,4,4,4}
    };
    char out[CAP];
    for (int form=0;form<4;++form) {
        for (int col=0;col<5;++col) {
            const char *got=normalize_text(out,row[col],form);
            if (overflow || strcmp(got,row[expect[form][col]])) {
                fprintf(stderr,"Normalization row %d, column %d, form %d failed\n",line,col+1,form);
                exit(1);
            }
        }
    }
}

static void conformance(const char *path) {
    FILE *file=fopen(path,"r");
    assert(file);
    char line[4096];
    static bool listed[0x110000];
    int part=-1,rows=0,lines=0;
    while (fgets(line,sizeof line,file)) {
        ++lines;
        line[strcspn(line,"#")]=0;
        if (sscanf(line,"@Part%d",&part)==1) continue;
        if (!line[strspn(line," \t\r\n")]) continue;
        char text[5][CAP], *s=line;
        const char *row[5];
        for (int col=0;col<5;++col) {
            int n=0;
            while (*s!=';') {
                char *end;
                unsigned long cp=strtoul(s,&end,16);
                assert(end!=s && cp>0 && cp<=0x10ffff);
                if (part==1 && col==0) listed[cp]=true;
                n=append_scalar(text[col],n,(unsigned)cp);
                assert(!overflow);
                s=end;
            }
            assert(n>0);
            text[col][n]=0;
            row[col]=text[col];
            ++s;
        }
        verify_forms(row,lines);
        ++rows;
    }
    assert(!ferror(file) && rows && part>=1);
    fclose(file);

    // Every scalar absent from Part 1 must be unchanged in isolation.
    // The C string interface reserves U+0000 for the terminator.
    char one[CAP], out[CAP];
    for (unsigned cp=1;cp<=0x10ffff;++cp) {
        if (listed[cp] || (cp>=0xd800 && cp<=0xdfff)) continue;
        one[append_scalar(one,0,cp)]=0;
        for (int form=0;form<4;++form) {
            const char *got=normalize_text(out,one,form);
            if (overflow || strcmp(got,one)) {
                fprintf(stderr,"Unexpected normalization of U+%04X in form %d\n",cp,form);
                exit(1);
            }
        }
    }
    printf("Passed %d normalization rows and single scalar checks\n",rows);
}

int main(int argc,char **argv) {
    static const char *const cases[][5]={
        {"ｶﾞ","ｶﾞ","ｶﾞ","ガ","カ\u3099"},
        {"か\u3099","が","か\u3099","が","か\u3099"},
        {"か","か","か","か","か"},
        {"é","é","e\u0301","é","e\u0301"},
        {"ﬁ１","ﬁ１","ﬁ１","fi1","fi1"},
        {"각","각","\u1100\u1161\u11a8","각","\u1100\u1161\u11a8"},
        {"q\u0307\u0323","q\u0323\u0307","q\u0323\u0307","q\u0323\u0307","q\u0323\u0307"},
        {"\u212b","Å","A\u030a","Å","A\u030a"},
        {"abc","abc","abc","abc","abc"},
        {"","","","",""},
    };
    for (unsigned i=0;i<sizeof cases/sizeof *cases;++i) verify_forms(cases[i],i+1);
    assert(argc==1 || argc==2);
    if (argc==2) conformance(argv[1]);

    // The intermediate decomposition can exceed the final byte count.
    char src[CAP], out[CAP];
    memset(src,'a',CAP);
    strcpy(src+CAP-3,"é");
    assert(!strcmp(normalize_text(out,src,0),src) && !overflow);
    normalize_text(out,src,1);
    assert(overflow);
    overflow=0;
    strcpy(src+CAP-4,"é");
    assert(strlen(normalize_text(out,src,1))==CAP-1 && !overflow);
}
