// Replay the upstream 100 edits on both original versions of the form.
// Check each section against an independent description of the visible rows.
#include "../exact.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static char drafts[19][32], first[32]="Field 0-0";
static int shown=1, cursor, turn;

static int check(const char *expected) {
    while (cursor<ex_count() && (!ex_visible(cursor) || ex_kind(cursor)!=EX_TEXT)) ++cursor;
    if (cursor>=ex_count() || strcmp(ex_text(cursor),expected)) {
        fprintf(stderr,"turn %d, node %d expected '%s', got '%s'\n",
                turn,cursor,expected,cursor<ex_count()?ex_text(cursor):"<end>");
        return 0;
    }
    ++cursor;
    return 1;
}

static int verify(void) {
    cursor=0;
    for (int i=0;i<19;++i) {
        char row[8][32], labels[256]="", text[320];
        int start=!i && (!shown || strlen(first)<=2);
        for (int j=start;j<8;++j) {
            if (!i && !j) strcpy(row[j],first);
            else snprintf(row[j],sizeof row[j],"Field %d-%d",i,j);
            if (j!=start) strcat(labels,", ");
            strcat(labels,row[j]);
        }
        if (!check(drafts[i])) return 0;
        snprintf(text,sizeof text,"%s: %d",labels,8-start);
        for (int j=0;j<12;++j) if (!check(text)) return 0;
        for (int j=start;j<8;++j) {
            snprintf(text,sizeof text,"%s %s",row[j],labels);
            if (!check(text)) return 0;
        }
    }
    for (;cursor<ex_count();++cursor)
        if (ex_visible(cursor) && ex_kind(cursor)==EX_TEXT) return 0;
    return 1;
}

int main(void) {
    ex_init();
    if (!ex_ready() || !verify()) return 1;
    uint64_t seed=0x63d5;
    for (turn=0;turn<100;++turn) {
        seed=seed*UINT64_C(6364136223846793005)+1;
        char key[24];
        const char *id="field", *input=NULL;
        switch (turn%5) {
        case 0:
            snprintf(first,sizeof first,"label %d",turn);
            input=first;
            break;
        case 1:
            input=strcpy(first,"x");
            break;
        case 2:
            id="toggle";
            shown=!shown;
            break;
        case 3:
            id="rekey";
            break;
        default: {
            int section=seed%19;
            snprintf(key,sizeof key,"edit%d",section);
            id=key;
            snprintf(drafts[section],sizeof drafts[section],"draft %d",turn);
            input=drafts[section];
            break;
        }
        }
        int i=0;
        while (i<ex_count() && (!ex_visible(i) || strcmp(ex_id(i),id))) ++i;
        if (i==ex_count() || !(input ? ex_input(i,input) : ex_press(i)) || !verify()) {
            fprintf(stderr,"failed %s at turn %d\n",id,turn);
            return 1;
        }
    }
    puts("derive form passed all 100 edits");
    return 0;
}
