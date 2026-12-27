// The two capture providers share the same platform request. Read the
// target after the action's state changes have updated the mounted node.
// Only flat file names in the granted virtual tmp directory are accepted.
#ifdef EX_CANVAS
typedef struct {
    int token, node, mutation, jpeg;
    char path[128];
} Capture;
static int capture_serial;
static void capture_publish(Result *r, const char *record, const char *path) {
    static ObjectStorage result;
    static char label[CAP], file[CAP];
    copy_text(label, record);
    copy_text(file, path);
    *r = (Result){.external = build_object(&result,
                                           (Json[]){{.key = "record", .kind = J_STRING, .text = label},
                                                    {.key = "path", .kind = J_STRING, .text = file}},
                                           2)};
}
static int capture_file(const char *path) {
    const char *prefix = "app:/tmp/";
    while (*prefix)
        if (*path++ != *prefix++) return 0;
    int n = 0;
    while (path[n] && n < 110) {
        unsigned char c = path[n];
        if (!(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && !(c >= '0' && c <= '9') && c != '_' &&
            c != '-')
            break;
        ++n;
    }
    return !n ? 0 : equal(path + n, ".png") ? 1 : equal(path + n, ".jpg") ? 2 : 0;
}
static void capture_start(Capture *job, Result *r, int index, const char *surface, const char *path) {
    *job = (Capture){.node = -1, .mutation = index};
    int format = capture_file(path);
    if (!format) {
        capture_publish(r, "NotAllowedError: write access requires app:/tmp/", "");
        return;
    }
    for (int i = 0; i < ex_count(); ++i) {
        if (!ex_visible(i) || !equal(ex_tag(i), "canvas")) continue;
        for (int j = 0; j < ex_style_count(i); ++j) {
            if (!equal(ex_style_key(i, j), "surface") || !equal(ex_style_value(i, j), surface)) continue;
            if (job->node >= 0) {
                capture_publish(r, "InvalidStateError: several canvases are mounted", "");
                return;
            }
            job->node = i;
        }
    }
    if (job->node < 0) {
        capture_publish(r, "NotFoundError: no canvas of this surface is mounted", "");
        return;
    }
    int j = 0;
    while (path[j]) {
        job->path[j] = path[j];
        ++j;
    }
    job->path[j] = 0;
    job->jpeg = format == 2;
    if (capture_serial == 2147483647) capture_serial = 0;
    job->token = ++capture_serial;
    *r = (Result){.pending = 1};
}
#endif
