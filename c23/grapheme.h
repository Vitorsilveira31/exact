// Extended grapheme clusters per UAX #29. Use the same Unicode properties
// and boundary state as text/tables/src/grapheme.rs.
#include "grapheme-data.h"

typedef struct {
    unsigned previous;
    bool odd_flag, linker, pictograph, joined;
} GraphemeState;

static unsigned grapheme_properties(unsigned cp) {
    if (cp>=0xac00 && cp<=0xd7a3)
        return ((cp-0xac00)%28 ? GB_LVT : GB_LV) | (IC_None<<4);
    unsigned low=0, high=sizeof grapheme_transitions/sizeof *grapheme_transitions;
    while (low+1<high) {
        unsigned mid=(low+high)/2;
        if ((grapheme_transitions[mid]>>7)<=cp) low=mid;
        else high=mid;
    }
    return grapheme_transitions[low]&127;
}

static bool grapheme_control(unsigned g) {
    return g==GB_Control || g==GB_CR || g==GB_LF;
}

static bool grapheme_break(GraphemeState *state,unsigned cp) {
    // A leading control forces a break even before an extending mark.
    static_assert(GB_Control==0);
    unsigned prev=state->previous;
    if (cp>=32 && cp<=126) {
        *state=(GraphemeState){.previous=GB_Other};
        return prev!=GB_Prepend;
    }
    unsigned flags=grapheme_properties(cp);
    unsigned g=flags&15, indic=(flags>>4)&3;
    bool pict=flags&64;
    bool split=true;
    if (prev==GB_CR && g==GB_LF) split=false;
    else if (grapheme_control(prev) || grapheme_control(g)) split=true;
    else if (prev==GB_L && (g==GB_L || g==GB_V || g==GB_LV || g==GB_LVT)) split=false;
    else if ((prev==GB_LV || prev==GB_V) && (g==GB_V || g==GB_T)) split=false;
    else if ((prev==GB_LVT || prev==GB_T) && g==GB_T) split=false;
    else if (g==GB_Extend || g==GB_ZWJ || g==GB_SpacingMark || prev==GB_Prepend) split=false;
    else if (state->linker && indic==IC_Consonant) split=false;
    else if (state->joined && pict) split=false;
    else if (prev==GB_RegionalIndicator && g==GB_RegionalIndicator) split=!state->odd_flag;
    state->previous=g;
    state->odd_flag=g==GB_RegionalIndicator && !state->odd_flag;
    state->linker=indic==IC_Linker || (state->linker && indic==IC_Extend);
    state->joined=state->pictograph && g==GB_ZWJ;
    state->pictograph=pict || (state->pictograph && g==GB_Extend);
    return split;
}

// The public index counts UTF-16 code units. Keep the original UTF-8 bytes.
static const char *grapheme_end(const char *s,int *units) {
    GraphemeState state={0};
    int n=0;
    while (*s) {
        const char *next=s;
        unsigned cp=next_character(&next);
        if (grapheme_break(&state,cp) && n) break;
        n+=1+(cp>0xffff);
        s=next;
    }
    if (units) *units=n;
    return s;
}

[[maybe_unused]] static const char *first_graphemes(char *out,const char *s,double count) {
    const char *end=s;
    while (*end && count>=1) {
        end=grapheme_end(end,NULL);
        if (end-s>=CAP) { overflow=1; out[0]=0; return out; }
        --count;
    }
    int n=0;
    while (s<end) out[n++]=*s++;
    out[n]=0;
    return out;
}
