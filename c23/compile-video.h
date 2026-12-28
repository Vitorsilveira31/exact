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
    static const char *events[] = {"play",       "pause",          "error",
                                   "timeupdate", "durationchange", "fullscreenchange","loadedmetadata","ended","ratechange"};
    for (int j = 0; j < 9; ++j) {
        if (!eq(key, events[j])) continue;
        if (n->media[j]) fail("duplicate media event");
        need("=");
        char *id = name();
        Action *a = find_action(id);
        Type t = j == 2 ? STRING : j == 5 ? BOOL : NUMBER;
        if (!a || a->count != ((j < 2 || j>=6) ? 0 : 1) || (j >= 2 && j<6 && a->types[0] != t))
            fail("wrong argument type for video event %s", key);
        n->media[j] = format("act%td(%s);", a - actions,
                             (j < 2 || j>=6) ? ""
                             : j == 2 ? "text"
                             : j == 5 ? "!!value"
                                      : "value");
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
            for (int j = 0; j < 9; ++j)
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
