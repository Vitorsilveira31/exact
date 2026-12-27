// Lists built with split and concat are immutable during rendering. Preserve
// slices into the source buffers instead of making 512 copies of each word.
#ifdef EX_SHEET
enum { WORD_LIMIT=65537 };
#elif defined(EX_FILES) || defined(EX_CHAT_HISTORY)
enum { WORD_LIMIT = 16385 };
#else
enum { WORD_LIMIT = 512 };
#endif
typedef struct {
    int count;
    const char *word[WORD_LIMIT];
    char bytes[CAP];
    Json indices;
} Words;
static const Words *words_done(Words *w) {
    w->indices = (Json){.kind = J_ARRAY, .count = w->count, .key = "indices"};
    return w;
}
[[maybe_unused]] static const Words *split_words(Words *w, const char *s, const char *delimiter) {
    w->count = 0;
    if (!*delimiter) {
        overflow = 1;
        return words_done(w);
    }
    int at = 0;
    for (;;) {
        if (at == CAP || w->count == WORD_LIMIT) {
            overflow = 1;
            break;
        }
        w->word[w->count++] = w->bytes + at;
        int skip = 0;
        while (*s) {
            skip = 0;
            while (delimiter[skip] && s[skip] == delimiter[skip])
                ++skip;
            if (!delimiter[skip]) break;
            if (at >= CAP - 1) {
                overflow = 1;
                w->bytes[at] = 0;
                return words_done(w);
            }
            w->bytes[at++] = *s++;
        }
        w->bytes[at++] = 0;
        if (!*s) break;
        s += skip;
    }
    return words_done(w);
}
[[maybe_unused]] static const Words *concat_words(Words *w, const Words *a, const Words *b) {
    w->count = 0;
    if (a->count + b->count > WORD_LIMIT)
        overflow = 1;
    else {
        for (int i = 0; i < a->count; ++i)
            w->word[w->count++] = a->word[i];
        for (int i = 0; i < b->count; ++i)
            w->word[w->count++] = b->word[i];
    }
    return words_done(w);
}
[[maybe_unused]] static const char *lower_text(char *out, const char *s) {
    int n = 0;
    while (*s && n < CAP - 1) {
        unsigned char c = *s++;
        if (c >= 'A' && c <= 'Z')
            c += 32;
        else if (c == 0xc3 && n < CAP - 2 && (unsigned char)*s >= 0x80 && (unsigned char)*s <= 0x9e &&
                 (unsigned char)*s != 0x97) {
            out[n++] = c;
            c = (unsigned char)*s++ + 32;
        }
        out[n++] = c;
    }
    if (*s) overflow = 1;
    out[n] = 0;
    return out;
}
typedef struct {
    int start, count;
    struct {
        const char *kind;
#ifdef EX_SHEET
        const char *args;
#elif defined(EX_FILES) || defined(EX_LOCAL_CHAT) || defined(EX_CHAT_HISTORY) || defined(EX_PLAYER)
        char args[2*CAP+512];
#else
        char args[4096];
#endif
    } items[8];
} EffectQueue;
[[maybe_unused]] static void emit_effect(EffectQueue *q, const char *kind, const Json *args) {
    if (q->count == 8) {
        overflow = 1;
        return;
    }
    int i = (q->start + q->count++) % 8;
    q->items[i].kind = kind;
#ifdef EX_SHEET
    // The producer only appends into free slots. Keep the 64 KiB escaped
    // export buffers out of every copy of the application state.
    static char slots[8][6*CAP+512];
    q->items[i].args=encoded(slots[i],sizeof slots[i],args);
#else
    encoded(q->items[i].args, sizeof q->items[i].args, args);
#endif
}

[[maybe_unused]] static double range_value(const char *s) {
    static Document d;
    int n=0;
    while(s[n] && n<CAP)++n;
    const Json *v=json_read(&d,s,n);
    if(!v || v->kind!=J_NUMBER){overflow=1;return 0;}
    return number(v->number);
}
