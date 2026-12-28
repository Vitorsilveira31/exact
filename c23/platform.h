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
[[maybe_unused]] static const Json *word_at(Json *dst,const Words *w,double position) {
    int i = list_position(position);
    if (i<0) i+=w->count;
    if (i<0 || i>=w->count) return NULL;
    *dst=(Json){.kind=J_STRING,.text=w->word[i]};
    return dst;
}
[[maybe_unused]] static const Words *words_from_list(Words *w,const List *l) {
    w->count=l->count;
    for (int i=0;i<l->count;++i) w->word[i]=list_text(l,i);
    return words_done(w);
}
[[maybe_unused]] static const Words *slice_words(Words *w,const Words *xs,double start,double end) {
    w->count=0;
    int limit=offset(end,xs->count);
    for(int i=offset(start,xs->count);i<limit;++i) w->word[w->count++]=xs->word[i];
    return words_done(w);
}
[[maybe_unused]] static const char *join_words(char *out,const Words *w,const char *sep) {
    int n=0;
    for (int i=0;i<w->count;++i) {
        if(i)n=append_text(out,CAP,n,sep);
        n=append_text(out,CAP,n,w->word[i]);
        if(overflow)break;
    }
    out[n]=0;
    return out;
}
[[maybe_unused]] static int word_index(const Words *w, const char *term) {
    for (int i = 0; i < w->count; ++i)
        if (equal(w->word[i], term)) return i;
    return -1;
}

// A byte match is a valid scalar boundary because both strings are UTF-8.
// Expose positions in UTF-16 code units, as in String.prototype.indexOf.
static int prefix_bytes(const char *s, const char *needle) {
    int k = 0;
    while (needle[k] && needle[k] == s[k]) ++k;
    return needle[k] ? -1 : k;
}
[[maybe_unused]] static int text_index(const char *s, const char *needle) {
    if (!*needle) return 0;
    int position = 0;
    while (*s) {
        if (prefix_bytes(s, needle) >= 0) return position;
        position += 1 + (next_character(&s) > 0xffff);
    }
    return -1;
}

// replaceAll with an empty pattern inserts at every UTF-16 boundary.
// Keep surrogate halves until substitution is complete. Adjacent halves
// may form a scalar again, even if a substitution supplied one of them.
typedef struct {
    const char *p;
    unsigned low;
} UnitCursor;
typedef struct {
    char *out;
    int n;
    unsigned high;
} UnitWriter;

static unsigned read_unit(UnitCursor *s) {
    if (s->low) {
        unsigned u = s->low;
        s->low = 0;
        return u;
    }
    unsigned u = next_character(&s->p);
    if (u <= 0xffff) return u;
    u -= 0x10000;
    s->low = 0xdc00 + (u & 1023);
    return 0xd800 + (u >> 10);
}
static int append_scalar(char *out, int n, unsigned u) {
    int bytes = u < 0x80 ? 1 : u < 0x800 ? 2 : u < 0x10000 ? 3 : 4;
    if (n > CAP - 1 - bytes) {
        overflow = 1;
        return n;
    }
    for (int i = bytes - 1; i > 0; --i) {
        out[n + i] = (char)(0x80 | (u & 63));
        u >>= 6;
    }
    unsigned lead = bytes == 1 ? 0 : bytes == 2 ? 0xc0 : bytes == 3 ? 0xe0 : 0xf0;
    out[n] = (char)(lead | u);
    return n + bytes;
}
static void write_unit(UnitWriter *w, unsigned u) {
    if (w->high) {
        if (u >= 0xdc00 && u <= 0xdfff)
            u = 0x10000 + (w->high - 0xd800) * 1024 + u - 0xdc00;
        else w->n = append_scalar(w->out, w->n, 0xfffd);
        w->high = 0;
    }
    if (u >= 0xd800 && u <= 0xdbff) w->high = u;
    else {
        if (u >= 0xdc00 && u <= 0xdfff) u = 0xfffd;
        w->n = append_scalar(w->out, w->n, u);
    }
}
static void write_span(UnitWriter *w, UnitCursor from, UnitCursor to) {
    while (!overflow && (from.p != to.p || from.low != to.low))
        write_unit(w, read_unit(&from));
}
[[maybe_unused]] static const char *replace_text(char *out, const char *s, const char *needle,
                                                 const char *replacement) {
    UnitWriter w = {.out = out};
    UnitCursor start = {.p = s}, at = start, end = start;
    while (*end.p) ++end.p;
    while (!overflow) {
        int bytes = !*needle ? 0 : at.low ? -1 : prefix_bytes(at.p, needle);
        if (bytes >= 0) {
            UnitCursor after = at;
            after.p += bytes;
            for (const char *r = replacement; *r && !overflow;) {
                if (*r == '$' && r[1] == '$') write_unit(&w, '$');
                else if (*r == '$' && r[1] == '&') write_span(&w, at, after);
                else if (*r == '$' && r[1] == '`') write_span(&w, start, at);
                else if (*r == '$' && r[1] == '\'') write_span(&w, after, end);
                else {
                    write_unit(&w, next_character(&r));
                    continue;
                }
                r += 2;
            }
            if (bytes) {
                at = after;
                continue;
            }
        }
        if (!at.low && !*at.p) break;
        write_unit(&w, read_unit(&at));
    }
    if (w.high) w.n = append_scalar(out, w.n, 0xfffd);
    out[w.n] = 0;
    return out;
}

[[maybe_unused]] static const Words *split_words(Words *w, const char *s, const char *delimiter) {
    w->count = 0;
    int at = 0;
    if (!*delimiter) {
        // Splitting on the empty string separates UTF-16 code units. Each
        // isolated half of a surrogate pair becomes U+FFFD in its own word.
        while (*s) {
            const char *start = s;
            if (next_character(&s) > 0xffff) {
                if (w->count > WORD_LIMIT - 2) { overflow = 1; break; }
                w->word[w->count++] = "\xef\xbf\xbd";
                w->word[w->count++] = "\xef\xbf\xbd";
            } else {
                if (w->count == WORD_LIMIT || s - start >= CAP - at) { overflow = 1; break; }
                w->word[w->count++] = w->bytes + at;
                while (start < s) w->bytes[at++] = *start++;
                w->bytes[at++] = 0;
            }
        }
        return words_done(w);
    }
    for (;;) {
        if (at == CAP || w->count == WORD_LIMIT) {
            overflow = 1;
            break;
        }
        w->word[w->count++] = w->bytes + at;
        int skip = 0;
        while (*s) {
            skip = prefix_bytes(s, delimiter);
            if (skip >= 0) break;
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
// Unicode's default lowercase mapping has a single context-sensitive
// rule for Greek sigma. Only scan neighboring scalars at a capital sigma.
#include "lowercase-data.h"
static unsigned mapped_case(unsigned u, const CaseMap *maps, int hi) {
    int lo = 0;
    while (lo < hi) {
        int mid = (lo + hi) / 2;
        if (u < maps[mid].first) hi = mid;
        else if (u > maps[mid].end) lo = mid + 1;
        else {
            if ((u - maps[mid].first) % maps[mid].step) return u;
            return (unsigned)((int)u + maps[mid].delta);
        }
    }
    return u;
}
// Unicode default uppercase has no language-independent context rules.
// Full mappings can expand one scalar to two or three letters.
[[maybe_unused]] static const char *upper_text(char *out, const char *s) {
    int n = 0;
    while (*s && !overflow) {
        unsigned u = next_character(&s);
        if (u < 128) {
            if (u >= 'a' && u <= 'z') u -= 32;
        } else {
            int lo = 0, hi = (int)(sizeof upper_expansions / sizeof upper_expansions[0]);
            while (lo < hi) {
                int mid = (lo + hi) / 2;
                const uint16_t *entry = upper_expansions[mid];
                if (u < entry[0]) hi = mid;
                else if (u > entry[0]) lo = mid + 1;
                else {
                    for (int j = 1; j < 4 && entry[j]; ++j) n = append_scalar(out, n, entry[j]);
                    break;
                }
            }
            if (lo < hi) continue;
            u = mapped_case(u, upper_maps, sizeof upper_maps / sizeof upper_maps[0]);
        }
        n = append_scalar(out, n, u);
    }
    out[n] = 0;
    return out;
}
static unsigned case_class(unsigned u) {
    int lo = 0, hi = (int)(sizeof lower_context / sizeof lower_context[0]);
    while (lo + 1 < hi) {
        int mid = (lo + hi) / 2;
        if ((lower_context[mid] >> 2) <= u) lo = mid;
        else hi = mid;
    }
    return lower_context[lo] & 3u;
}
static bool preceding_cased(const char *start, const char *p) {
    while (p > start) {
        do --p; while (p > start && (*p & 0xc0) == 0x80);
        const char *cursor = p;
        unsigned kind = case_class(next_character(&cursor));
        if (kind != 2) return kind == 1;
    }
    return false;
}
static bool following_cased(const char *p) {
    while (*p) {
        unsigned kind = case_class(next_character(&p));
        if (kind != 2) return kind == 1;
    }
    return false;
}
[[maybe_unused]] static const char *lower_text(char *out, const char *s) {
    int n = 0;
    const char *start = s;
    while (*s && !overflow) {
        const char *p = s;
        unsigned u = next_character(&s);
        if (u < 128) {
            if (n == CAP - 1) { overflow = 1; break; }
            out[n++] = (char)(u >= 'A' && u <= 'Z' ? u + 32 : u);
            continue;
        }
        if (u == 0x130) {
            n = append_scalar(out, n, 'i');
            u = 0x307;
        } else if (u == 0x3a3 && preceding_cased(start, p) && !following_cased(s))
            u = 0x3c2;
        else u = mapped_case(u, lower_maps, sizeof lower_maps / sizeof lower_maps[0]);
        n = append_scalar(out, n, u);
    }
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

#ifdef EX_WINDOW_COMMANDS
static void route_window(EffectQueue *q,RouteTable table,const int *modes,const char *address,int reuse) {
    Visit target={0};
    nav_url(&target,address);
    int i=nav_match(table,target.url);
    if (i<0 || overflow || target.url[1]=='/') {overflow=1;return;}
    int policy=modes[i];
    if (reuse<0) reuse=policy==1 || policy==2;
    Json fields[]={
        {.key="url",.kind=J_STRING,.text=target.location},
        {.key="name",.kind=J_STRING,.text=table.routes[i].name},
        {.key="reuse",.kind=J_BOOL,.number=reuse},
        {.key="single",.kind=J_BOOL,.number=policy==2},
#ifdef EX_WINDOW_KEYS
        {.key="identity",.kind=J_OBJECT},
#endif
    };
#ifdef EX_WINDOW_KEYS
    Json defaults[EX_WINDOW_KEYS];
    int count=0;
    for (const char *const *key=table.routes[i].identity;key && *key;key+=2)
        defaults[count++]=(Json){.key=key[0],.kind=J_STRING,.text=key[1]};
    fields[4]=provider_object(count ? defaults : NULL,count);
    fields[4].key="identity";
#endif
    Json record=provider_object(fields,sizeof fields/sizeof fields[0]);
    emit_effect(q,"openWindow",&record);
}
#endif
[[maybe_unused]] static double range_value(const char *s) {
    static Document d;
    int n=0;
    while(s[n] && n<CAP)++n;
    const Json *v=json_read(&d,s,n);
    if(!v || v->kind!=J_NUMBER){overflow=1;return 0;}
    return number(v->number);
}
