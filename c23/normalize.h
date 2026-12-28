// UAX #15, with fully decomposed mappings and a single combining run
// shared across calls. No caller keeps a pointer into scratch storage.
#include "normalize-data.h"
#include "compose-data.h"

static int normal_lookup(const uint32_t *table,int count,unsigned shift,unsigned cp) {
    int lo=0,hi=count;
    while (lo<hi) {
        int mid=(lo+hi)/2;
        if ((table[mid]>>shift)<cp) lo=mid+1;
        else hi=mid;
    }
    if (lo==count || (table[lo]>>shift)!=cp) return -1;
    return (int)(table[lo]&((1u<<shift)-1));
}

static unsigned normal_join(unsigned a,unsigned b) {
    // Hangul leading consonant + vowel, then an optional trailing consonant.
    if (a>=0x1100 && a<0x1113 && b>=0x1161 && b<0x1176)
        return 0xac00+((a-0x1100)*21+b-0x1161)*28;
    if (a>=0xac00 && a<=0xd7a3 && (a-0xac00)%28==0 && b>0x11a7 && b<0x11c3)
        return a+b-0x11a7;
    if (b<128) return 0;
    int lo=0,hi=sizeof normal_joins/sizeof *normal_joins/3;
    while (lo<hi) {
        int mid=(lo+hi)/2;
        const uint32_t *pair=normal_joins+3*mid;
        if (pair[0]==a && pair[1]==b) return pair[2];
        if (pair[0]<a || (pair[0]==a && pair[1]<b)) lo=mid+1;
        else hi=mid;
    }
    return 0;
}

typedef struct {
    char *out;
    bool compose;
    unsigned starter;
    int used,size;
    uint32_t *marks;
} NormalRun;

// Flush one run. A new starter can still combine with the previous one
// when every intervening mark has been composed into it.
static void normal_flush(NormalRun *run,unsigned next) {
    unsigned starter=run->starter;
    int left=0;
    for (int i=0;i<run->used;++i) {
        unsigned mark=run->marks[i], combined=0;
        if (run->compose && starter && (!left || (run->marks[left-1]&255)<(mark&255)))
            combined=normal_join(starter,mark>>8);
        if (combined) starter=combined;
        else run->marks[left++]=mark;
    }
    run->used=0;
    if (run->compose && starter && next && !left) {
        unsigned joined=normal_join(starter,next);
        if (joined) { run->starter=joined; return; }
    }
    if (starter) run->size=append_scalar(run->out,run->size,starter);
    for (int i=0;i<left && !overflow;++i)
        run->size=append_scalar(run->out,run->size,run->marks[i]>>8);
    run->starter=next;
}
static void normal_add(NormalRun *run,unsigned cp) {
    int rank=cp<0x300 ? -1 : normal_lookup(normal_ranks,sizeof normal_ranks/sizeof *normal_ranks,8,cp);
    if (rank<0) { normal_flush(run,cp); return; }
    if (run->used==CAP) { overflow=1; return; }
    int i=run->used++;
    while (i && (run->marks[i-1]&255)>(unsigned)rank) {
        run->marks[i]=run->marks[i-1];
        --i;
    }
    run->marks[i]=(cp<<8)|(unsigned)rank;
}

static const char *normalize_text(char *out,const char *text,int form) {
    static uint32_t marks[CAP];
    NormalRun run={.out=out,.compose=!(form&1),.marks=marks};
    while (*text && !overflow) {
        unsigned cp=next_character(&text);
        if (cp>=0xac00 && cp<=0xd7a3) {
            unsigned index=cp-0xac00;
            normal_flush(&run,0x1100+index/588);
            normal_flush(&run,0x1161+index/28%21);
            if (index%28) normal_flush(&run,0x11a7+index%28);
            continue;
        }
        int offset=-1;
        if (cp>=128 && (form&2))
            offset=normal_lookup(normal_compatibility,sizeof normal_compatibility/sizeof *normal_compatibility,14,cp);
        if (cp>=128 && offset<0)
            offset=normal_lookup(normal_canonical,sizeof normal_canonical/sizeof *normal_canonical,14,cp);
        if (offset<0) normal_add(&run,cp);
        else for (;;) {
            unsigned value=normal_scalars[offset++];
            normal_add(&run,value&0x1fffff);
            if (value&0x200000) break;
        }
    }
    normal_flush(&run,0);
    out[overflow?0:run.size]=0;
    return out;
}
