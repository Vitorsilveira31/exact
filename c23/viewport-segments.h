// The first projection precedes browser measurements. A flat display
// has one segment per axis, even if neither media feature is available.
typedef struct {
    uint32_t horizontal, vertical;
    bool folded;
#ifdef EX_VIEWPORT_DENSITY
    double density;
#endif
} ViewportSegments;
typedef struct { ViewportGate base; ViewportSegments last; } SegmentGate;
typedef struct { ViewportFields base; Json fields[4],record; } SegmentFields;
static const Json *segment_record(SegmentFields *out,const Viewport *viewport,const ViewportSegments *s) {
    Json *fields=out->fields;
    const Json *base=viewport_fields(viewport,&out->base);
    fields[0]=(Json){.key="devicePosture",.kind=J_STRING,.text=s->folded?"folded":"continuous"};
    fields[1]=(Json){.key="horizontalViewportSegments",.kind=J_NUMBER,.number=s->horizontal?s->horizontal:1};
    fields[2]=(Json){.key="verticalViewportSegments",.kind=J_NUMBER,.number=s->vertical?s->vertical:1};
    int count=3;
#ifdef EX_VIEWPORT_DENSITY
    fields[count++]=(Json){.key="devicePixelRatio",.kind=J_NUMBER,.number=s->density>0?s->density:1};
#endif
    out->record=provider_object(fields,count);
    fields[count-1].next=base->first;
    out->record.count+=base->count;
    return &out->record;
}
[[maybe_unused]] static const Json *segmented_viewport(const Viewport *viewport,const ViewportSegments *s) {
    static SegmentFields out;
    return segment_record(&out,viewport,s);
}
[[maybe_unused]] static const Json *gated_segments(SegmentGate *gate,SegmentFields *out,
                                                   const Viewport *viewport,const ViewportSegments *s,bool active) {
    if (sample_viewport(&gate->base,viewport,active)) gate->last=*s;
    return gate->base.known ? segment_record(out,&gate->base.last,&gate->last) : NULL;
}
static bool segment_count_valid(double n) {
    return n>=1 && n<=4294967295. && (uint32_t)n==n;
}
