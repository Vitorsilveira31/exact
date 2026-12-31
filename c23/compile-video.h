// Media decoding lives in the host. Playback events update the same model
// as button presses, derived time labels, source selection and timers.
static bool has_video, has_remote, has_submit, default_button;
static bool media_attr(Node *n, char *key) {
    if (eq(key, "submit")) {
        if (n->kind != EX_INPUT || n->submit) fail("expected one submit handler on an input");
        need("=");
        n->submit = handler(PRESS);
        has_submit = true;
        return true;
    }
    if (!n->tag || (!eq(n->tag, "video") && !eq(n->tag,"audio"))) return false;
    if (web_target && !player && eq(n->tag,"video") &&
        (eq(key,"startTime") || eq(key,"endTime") || eq(key,"playbackVisibilityThreshold"))) {
        for (int j = 0; j < n->style_count; ++j)
            if (eq(n->styles[j].key, key)) fail("duplicate property '%s'", key);
        if (n->style_count == 64) fail("too many video properties");
        need("=");
        char *value=as(atom(), NUMBER);
        int j=n->style_count++;
        n->styles[j].key=key;
        n->styles[j].value=format("decimal(%s,%s)",buffer(),value);
        return true;
    }
    static const struct { const char *name, *payload; Type type; } events[] = {
        [EX_PLAY-1]={"play",NULL,0}, [EX_PAUSE-1]={"pause",NULL,0},
        [EX_MEDIA_ERROR-1]={"error","text",STRING},
        [EX_TIMEUPDATE-1]={"timeupdate","value",NUMBER},
        [EX_DURATIONCHANGE-1]={"durationchange","value",NUMBER},
        [EX_FULLSCREENCHANGE-1]={"fullscreenchange","!!value",BOOL},
        [EX_LOADEDMETADATA-1]={"loadedmetadata",NULL,0},
        [EX_ENDED-1]={"ended",NULL,0}, [EX_RATECHANGE-1]={"ratechange",NULL,0}
    };
    for (int j = 0; j < EX_RATECHANGE; ++j) {
        if (!eq(key, events[j].name)) continue;
        if (n->media[j]) fail("duplicate media event");
        need("=");
        char *id = name();
        ActionCall call={find_action(id),0,""};
        if (!call.action) {
            Binding *callback=lookup(id);
            if (!callback || callback->value.type!=CALLBACK) fail("unknown media action '%s'",id);
            call=callback_call(callback->value);
        }
        if (take("(")) action_arguments(&call,true);
        Action *a=call.action;
        const char *payload=events[j].payload;
        if (call.count+(payload!=NULL)!=a->count)
            fail("[analyze-handler-arity] wrong argument count for %s=%s",key,id);
        if (payload) {
            if (a->types[call.count]!=events[j].type)
                fail("[type-handler-payload] wrong event parameter for %s=%s",key,id);
            call.args=format("%s%s%s",call.args,call.count ? "," : "",payload);
        }
        action_link(NULL,a);
        n->media[j]=format("act%td(%s);",a-actions,call.args);
        return true;
    }
    return false;
}
static void emit_media_events(void) {
    if (has_video) {
        puts("#define EX_VIDEO 1");
        if (has_remote) puts("#define EX_REMOTE_VIDEO 1");
        puts("static int send_media(int i,int kind,double value,const char *text){"
             "(void)value;(void)text;switch(i){");
        for (int i = 0; i < count; ++i) {
            if (!nodes[i].tag || (!eq(nodes[i].tag, "video") && !eq(nodes[i].tag,"audio"))) continue;
            printf("case %d:switch(kind){\n", i);
            for (int j = 0; j < EX_RATECHANGE; ++j)
                if (nodes[i].media[j]) printf("case %d:%s return 1;\n", j + 1, nodes[i].media[j]);
            puts("}break;");
        }
        puts("}return 0;}");
    }
    if (has_submit) {
        puts("#define EX_SUBMIT 1\nstatic int submit_input(int i){switch(i){");
        for (int i = 0; i < count; ++i)
            if (nodes[i].submit) printf("case %d:%s return 1;\n", i, nodes[i].submit);
        puts("}return 0;}");
    }
}
