// Resolve stream callbacks on the root component. Reject unsupported
// protocol options before publishing the app.
static int stream_idle[MAX_REQUESTS];
static unsigned stream_mask;
static Action *stream_action[MAX_REQUESTS][3];
static void check_event_streams(void) {
    if (!web_target) return;
    const Json *streams=json_member(manifest,"event_streams");
    if (!streams) return;
    if (streams->kind!=J_OBJECT || !streams->count) fail("expected a map of event streams");
    int total=0;
    for (int i=0;i<resource_count;++i) {
        const Json *spec=resources[i].events;
        if (!spec) continue;
        if (spec->kind!=J_OBJECT || resources[i].family) fail("expected a single stream resource");
        const char *names[]={"on_open","on_event","on_end"};
        for (const Json *key=spec->first;key;key=key->next) {
            if (eq(key->key,"idle_ms")) continue;
            int j=0;
            while (j<3 && !eq(key->key,names[j])) ++j;
            if (j==3) fail("unsupported stream option '%s'",key->key);
            Action *a=find_action((char *)json_text(key));
            if (!a || a->count || a->refreshes)
                fail("expected a zero-argument stream action without refresh for '%s'",names[j]);
            a->web_reachable=true;
            stream_action[i][j]=a;
        }
        if (!stream_action[i][1]) fail("missing on_event handler");
        const Json *idle=json_member(spec,"idle_ms");
        if (idle && (idle->kind!=J_NUMBER || idle->number<100 || idle->number>3600000 ||
            (int)idle->number!=idle->number)) fail("expected stream idle_ms from 100 to 3600000");
        stream_idle[i]=idle ? (int)idle->number : 60000;
        ++total;
        stream_mask|=1u<<i;
    }
    if (total!=streams->count) fail("expected each stream to bind one resource");
}
static void emit_event_streams(void) {
    if (!stream_mask) return;
    printf("#define EX_EVENT_MASK %uu\n#define EX_EVENT_STREAMS [",stream_mask);
    for (int i=0;i<resource_count;++i) printf("%s%d",i?",":"",stream_idle[i]);
    puts("]");
}
static void emit_stream_actions(void) {
    if (!stream_mask) return;
    puts("static void stream_action(int i,int event){ switch(i*3+event){");
    for (int i=0;i<resource_count;++i)
        for (int j=0;j<3;++j) if (stream_action[i][j])
            printf("case %d: act%td(); break;\n",i*3+j,stream_action[i][j]-actions);
    puts("}}");
}
