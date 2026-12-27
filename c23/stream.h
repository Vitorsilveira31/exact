// Parse fixed-size headers across arbitrary delivery boundaries. Skip
// frame bodies as they arrive so a length word never controls allocation.
#ifdef EX_STREAMS
int ex_stream_count(void) { return EX_STREAMS; }
static Feed *feed_at(int i) { return i >= 0 && i < EX_STREAMS ? &model.feeds[i] : NULL; }
int ex_stream_token(int i) {
    Feed *f = feed_at(i);
    return f ? f->token : 0;
}
int ex_stream_frames(int i) {
    Feed *f = feed_at(i);
    return f ? f->frames : 0;
}
double ex_stream_timestamp(int i) {
    Feed *f = feed_at(i);
    return f ? f->timestamp : 0;
}
const char *ex_stream_url(int i) {
    if (!ex_stream_token(i)) return "";
    switch (model.feeds[i].mode) {
    case FEED_AVCC:
        return "http://127.0.0.1:4340/ios/stream.avcc";
    case FEED_SPLIT:
        return "http://127.0.0.1:4340/ios/stream.avcc?split=1024";
    case FEED_SEMU:
        return "ws://127.0.0.1:4340/android";
    default:
        return "";
    }
}
static unsigned read_be32(const unsigned char *b) {
    return (unsigned)b[0] << 24 | (unsigned)b[1] << 16 | (unsigned)b[2] << 8 | b[3];
}
static void accepted_frame(Feed *f, double timestamp) {
    f->timestamp = timestamp;
    if (f->frames < 2147483647) ++f->frames;
}
static void parse_avcc(Feed *f, const unsigned char *p, unsigned n) {
    while (n) {
        while (f->used < 4 && n) {
            f->head[f->used++] = *p++;
            --n;
        }
        if (f->used < 4) return;
        if (f->used == 4) {
            f->remaining = read_be32(f->head);
            if (!f->remaining) {
                f->used = 0;
                continue;
            }
            if (!n) return;
            f->tag = *p++;
            --n;
            --f->remaining;
            ++f->used;
        }
        unsigned skip = f->remaining < n ? f->remaining : n;
        p += skip;
        n -= skip;
        f->remaining -= skip;
        if (f->remaining) return;
        if (f->tag == 1) f->configured = 1;
        if (f->tag == 2 && f->configured) f->keyed = 1;
        if ((f->tag == 2 || f->tag == 3) && f->keyed) accepted_frame(f, f->frames * 16667.0);
        f->used = 0;
    }
}
static void parse_semu(Feed *f, const unsigned char *p, unsigned n, int final) {
    while (f->used < 16 && n) {
        f->head[f->used++] = *p++;
        --n;
    }
    const unsigned char *b = f->head;
    if (f->used == 16 && read_be32(b) == 0x53454d55 && b[4] == 1) {
        bool key = b[5] & 1;
        if (n) f->body = true;
        // Annex B SPS NAL after a three- or four-byte start code.
        if (key && !f->configured)
            for (unsigned i = 0; i < n; ++i) {
                if (f->sps && (p[i] & 31) == 7) {
                    f->configured = 1;
                    break;
                }
                f->sps = f->zeros >= 2 && p[i] == 1;
                f->zeros = p[i] ? 0 : f->zeros < 2 ? f->zeros + 1 : 2;
            }
        if (final && f->body && f->configured)
            accepted_frame(f, read_be32(b + 8) * 4294967296.0 + read_be32(b + 12));
    }
    if (final) {
        f->used = f->zeros = 0;
        f->body = f->sps = false;
    }
}
int ex_stream_data(int i, int token, const unsigned char *data, int size, int final) {
    if (!token || token != ex_stream_token(i) || size < 0 || (size && !data)) return 0;
    Feed *f = feed_at(i);
    if (f->mode == FEED_SEMU)
        parse_semu(f, data, (unsigned)size, final);
    else
        parse_avcc(f, data, (unsigned)size);
    if (f->live) return 1;
    f->live = 1;
    render();
    return 2;
}
int ex_stream_error(int i, int token, const char *reason) {
    if (!token || token != ex_stream_token(i)) return 0;
    Feed *f = feed_at(i);
    if (!reason || !*reason) reason = f->mode == FEED_SEMU ? "closed" : "ended";
    int n = 0;
    while (n < CAP && reason[n])
        ++n;
    copy_text(f->failed, n == CAP || !utf8_valid(reason, n) ? "stream error" : reason);
    f->token = f->live = 0;
    render();
    return 2;
}
#ifdef __wasm__
unsigned char *ex_stream_buffer(void) {
    static unsigned char data[65536];
    return data;
}
#endif
#else
int ex_stream_count(void) { return 0; }
int ex_stream_token(int i) {
    (void)i;
    return 0;
}
int ex_stream_frames(int i) {
    (void)i;
    return 0;
}
double ex_stream_timestamp(int i) {
    (void)i;
    return 0;
}
const char *ex_stream_url(int i) {
    (void)i;
    return "";
}
int ex_stream_data(int i, int token, const unsigned char *data, int size, int final) {
    (void)i;
    (void)token;
    (void)data;
    (void)size;
    (void) final;
    return 0;
}
int ex_stream_error(int i, int token, const char *reason) {
    (void)i;
    (void)token;
    (void)reason;
    return 0;
}
#ifdef __wasm__
unsigned char *ex_stream_buffer(void) { return NULL; }
#endif
#endif
