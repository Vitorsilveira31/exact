#ifdef EX_CANVAS
int ex_capture_token(void) { return model.capture.token; }
int ex_capture_node(void) { return ex_capture_token() ? model.capture.node : -1; }
const char *ex_capture_path(void) { return ex_capture_token() ? model.capture.path : ""; }
int ex_capture_done(int token, int width, int height, double scale) {
    if (!token || token != ex_capture_token()) return 0;
    Capture *job = &model.capture;
    pending = model;
    pending.capture.token = 0;
    Result *r = &pending.replies[job->mutation];
    if (!ex_visible(job->node) || width < 1 || height < 1 || !(scale > 0 && scale <= 128)) {
        capture_publish(r, "EncodingError: unable to capture the canvas", "");
    } else {
        char record[CAP], value[32];
        int at = append_text(record, CAP, 0, job->path);
        at = append_text(record, CAP, at, " ");
        at = append_text(record, CAP, at, integer_text(value, width));
        at = append_text(record, CAP, at, "x");
        at = append_text(record, CAP, at, integer_text(value, height));
        at = append_text(record, CAP, at, " @");
        at = append_text(record, CAP, at, decimal(value, scale));
        append_text(record, CAP, at, job->jpeg ? " image/jpeg" : " image/png");
        capture_publish(r, record, job->path);
    }
    return commit();
}
#else
int ex_capture_token(void) { return 0; }
int ex_capture_node(void) { return -1; }
const char *ex_capture_path(void) { return ""; }
int ex_capture_done(int token, int width, int height, double scale) {
    (void)token;
    (void)width;
    (void)height;
    (void)scale;
    return 0;
}
#endif
