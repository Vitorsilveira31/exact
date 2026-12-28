// A canvas invocation belongs to one mounted node. Its published record,
// however, is shared by all exactSurface readers of the same name.
const char *ex_surface_name(int i) {
#ifdef EX_SURFACE_CALLS
    // The host creates views before a conditional branch first appears.
    if (equal(ex_tag(i),"canvas")) return property(i,"surface");
#else
    (void)i;
#endif
    return "";
}

int ex_surface_count(int i) {
#ifdef EX_SURFACE_CALLS
    if (ex_visible(i)) return nodes[i].surface_count;
#else
    (void)i;
#endif
    return 0;
}

static SurfaceArgument surface_argument(int i,int j) {
#ifdef EX_SURFACE_CALLS
    if (j>=0 && j<ex_surface_count(i)) return nodes[i].surface_args[j];
#else
    (void)i; (void)j;
#endif
    return (SurfaceArgument){"","",""};
}
const char *ex_surface_arg_name(int i,int j) { return surface_argument(i,j).name; }
const char *ex_surface_arg_type(int i,int j) { return surface_argument(i,j).type; }
const char *ex_surface_arg_json(int i,int j) { return surface_argument(i,j).json; }

#ifdef EX_SURFACE_RECORDS
// One spare document permits a refused update to leave the old projection
// untouched. Readers of different shapes borrow the same validated record.
static Document *surface_staging(void) {
    static Document records[EX_SURFACE_RECORDS+1];
    bool used[EX_SURFACE_RECORDS+1]={0};
    for (int i=0;i<EX_SURFACE_RECORDS;++i) {
        if (!model.surface[i]) continue;
        for (int j=0;j<=EX_SURFACE_RECORDS;++j)
            if (model.surface[i]==records[j].values) used[j]=true;
    }
    int j=0;
    while (used[j]) ++j;
    return &records[j];
}

#endif

int ex_surface_update(const char *name,const char *json) {
    if (!name) return 0;
#ifdef EX_SURFACE_RECORDS
    int slot=-1;
    for (int i=0;surface_reads[i].name;++i)
        if (equal(name,surface_reads[i].name)) { slot=surface_reads[i].slot; break; }
    if (slot<0) return 1;
    const Json *value=NULL;
    if (json) {
        int n=0;
        while (n<JSON_BYTES && json[n]) ++n;
        value=json_read(surface_staging(),json,n);
        if (!value || !unique_reply_keys(value)) return 0;
        for (int i=0;surface_reads[i].name;++i)
            if (surface_reads[i].slot==slot && !json_shape(value,surface_reads[i].shape)) return 0;
    }
    pending=model;
    pending.surface[slot]=value;
    return commit();
#else
    (void)json;
    return 1;
#endif
}
