// Each keyframe property has its own row. Preserve source order, including
// multiple properties at a stop and duplicate values under different names.
typedef struct {
    char *name, *key, *value;
    int percent;
} FrameDecl;
static FrameDecl frames[1024];
static int frame_count;
static void keyframes_decl(void) {
    char *id = name();
    for (int i = 0; i < frame_count; ++i)
        if (eq(frames[i].name, id)) fail("duplicate keyframe name '%s'", id);
    int level = block(0);
    while (indent == level) {
        int stop;
        if (take("from"))
            stop = 0;
        else if (take("to"))
            stop = 100;
        else {
            stop = integer();
            if (stop > 100) fail("invalid animation stop");
            need("%");
        }
        if (end()) fail("empty animation stop");
        while (!end()) {
            if (frame_count == 1024) fail("too many animation properties");
            char *key = name();
            need("=");
            char *value;
            if (*p == '"')
                value = string();
            else {
                space();
                char *s = p;
                take("-");
                integer();
                if (take(".")) integer();
                value = data_string(s, p - s);
            }
            frames[frame_count++] = (FrameDecl){id, key, value, stop};
        }
        next();
    }
}
static void emit_frames(void) {
    if (!frame_count) return;
    printf("#define EX_FRAMES %d\nstatic const Frame frames[EX_FRAMES]={\n", frame_count);
    for (int i = 0; i < frame_count; ++i) {
        FrameDecl f = frames[i];
        printf("{\"%s\",\"%s\",%s,%d},\n", f.name, f.key, f.value, f.percent);
    }
    puts("};");
}
