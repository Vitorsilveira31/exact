// Projection of apps/stream-fixture/app.ts. The standalone app only
// parses the streams. Decoder instrumentation belongs to the agent gate.
enum { FEED_OFF, FEED_AVCC, FEED_SPLIT, FEED_SEMU };
typedef struct {
    int token, mode, live, frames, configured, keyed;
    char track[CAP], failed[CAP];
    double timestamp;
    Json fields[2], record;
    unsigned char head[16], tag;
    unsigned used, remaining, zeros;
    bool sps, body;
} Feed;
[[maybe_unused]] static const Json *feed_record(Feed *f, const char *mode, const char *track) {
    static int sequence;
    int selected = equal(mode, "android")     ? FEED_SEMU
                   : equal(mode, "ios")       ? FEED_AVCC
                   : equal(mode, "ios-split") ? FEED_SPLIT
                                              : FEED_OFF;
    if (selected != f->mode || !equal(f->track, track)) {
        if (sequence == 2147483647) sequence = 0;
        *f = (Feed){.mode = selected, .token = selected ? ++sequence : 0};
        copy_text(f->track, track);
    }
    f->fields[0] = (Json){.key = "live", .kind = J_BOOL, .number = f->live};
    f->fields[1] = (Json){.key = "failed", .kind = J_STRING, .text = f->failed};
    f->record = provider_object(f->fields, 2);
    return &f->record;
}
