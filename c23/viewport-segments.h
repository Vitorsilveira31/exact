// The first projection precedes browser measurements. A flat display
// has one segment per axis, even if neither media feature is available.
typedef struct {
    uint32_t horizontal, vertical;
    bool folded;
#ifdef EX_VIEWPORT_DENSITY
    double density;
#endif
} ViewportSegments;
static const Json *segmented_viewport(const Viewport *viewport,const ViewportSegments *s) {
    static Json fields[4],record;
    const Json *base=viewport_record(viewport);
    fields[0]=(Json){.key="devicePosture",.kind=J_STRING,.text=s->folded?"folded":"continuous"};
    fields[1]=(Json){.key="horizontalViewportSegments",.kind=J_NUMBER,.number=s->horizontal?s->horizontal:1};
    fields[2]=(Json){.key="verticalViewportSegments",.kind=J_NUMBER,.number=s->vertical?s->vertical:1};
    int count=3;
#ifdef EX_VIEWPORT_DENSITY
    fields[count++]=(Json){.key="devicePixelRatio",.kind=J_NUMBER,.number=s->density>0?s->density:1};
#endif
    record=provider_object(fields,count);
    fields[count-1].next=base->first;
    record.count+=base->count;
    return &record;
}
static bool segment_count_valid(double n) {
    return n>=1 && n<=4294967295. && (uint32_t)n==n;
}
