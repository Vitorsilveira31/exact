// The compiler assigns one destination to each string operation. The
// native and browser builds use the same runtime without a heap or libc.
#include "exact.h"
#include <stddef.h>

#define EX_CONFIG
#include <app.h>
#undef EX_CONFIG
#if defined(EX_SHEET)
enum { CAP = 65537 };
#elif defined(EX_FILES) || defined(EX_LOCAL_CHAT) || defined(EX_CHAT_HISTORY) || defined(EX_EVENT_STREAMS)
enum { CAP = 65536 };
#elif defined(EX_FIELDBOOK)
enum { CAP = 16385 };
#elif defined(EX_PLAYER) || defined(EX_STOCK)
 enum { CAP = 16384 };
#elif defined(EX_HISTORY) || defined(EX_LIVE_LIST)
enum { CAP = 4096 };
#elif defined(EX_WIDE_ROUTES)
// A route can use a large literal in both its path and its query.
// Preserve the external input bound while allowing the internal join.
#define EX_WIDE_URL 1
enum { CAP = 2048 };
#else
enum { CAP = 1024 };
#endif
typedef struct {
    unsigned delay, elapsed;
    int done;
#if defined(EX_LIVE_LIST) || defined(EX_MODERN)
char key[CAP];
int token;
#endif
} Timer;
typedef struct { const char *key, *value; } Style;
typedef struct { const char *name, *key, *value; int percent; } Frame;
typedef struct { const char *name, *initial; int scheme; } ThemeAxis;
typedef struct { const char *name, *light, *dark; } Token;
typedef struct { int token, axis; const char *variant, *light, *dark; } Override;
typedef struct {
    int parent, kind, padding, gap, flex, heading;
    const char *text, *label, *placeholder, *id;
    int disabled, checked, visible, start, width, toggle, commit, full_width, top;
    const char *button_style, *label_id, *role, *name, *icon;
    int radio, pressed;
    int height, full_height, font_size, margin_top, min_zero;
    const char *tag, *dom_id, *option;
    int absolute, relative, selected;
    int rich, list_rows, tabular, padding_x;
    const char *font, *color;
    const Style *styles;
    const char *row_key;
    int release_mask, text_size;
    int style_count, layer, asset_size, svg, pressable, mask, inset;
#ifdef EX_SCROLL_KEYS
    int row_key_type;
#endif
    const unsigned char *asset;
    const char *controls, *nav_key, *nav_back;
} Node;

#ifdef __wasm__
void *memcpy(void *restrict dst, const void *restrict src, size_t n) {
    for (size_t i = 0; i < n; ++i)
        ((char *)dst)[i] = ((const char *)src)[i];
    return dst;
}
void *memset(void *dst, int c, size_t n) {
    for (size_t i = 0; i < n; ++i)
        ((char *)dst)[i] = (char)c;
    return dst;
}
static char input[CAP];
char *ex_buffer(void) { return input; }
#endif

static int overflow;
static bool booting, boot_refused;
static double clock_ms;
#ifdef EX_TEST
static double test_committed_ms;
static int test_clock_failures;
static void test_clock_start(void);
static void test_advance(double);
static void test_data_clock(void);
static void test_land(void);
static void test_settle(void);
static void test_press(int);
static void test_input(int, const char *);
[[maybe_unused]] static bool test_text_is(int i,const char *expected,int size) {
    if (!ex_visible(i) || ex_text_length(i)!=size) return false;
    const char *found=ex_text(i);
    for (int j=0;j<size;++j) if (found[j]!=expected[j]) return false;
    return true;
}
#endif
[[maybe_unused]] static double number(double n) {
    if (!(n <= 2147483647.0 && n >= -2147483648.0)) {
        overflow = 1;
        return 0;
    }
    return n;
}
[[maybe_unused]] static int equal(const char *a, const char *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
static char *join(char *dst, const char *a, const char *b) {
    int n = 0;
    while (*a && n < CAP - 1)
        dst[n++] = *a++;
    // For an in-place append, b will overwrite a's terminating NUL.
    if (*a) overflow = 1;
    while (*b && n < CAP - 1)
        dst[n++] = *b++;
    dst[n] = 0;
    if (*b) overflow = 1;
    return dst;
}
[[maybe_unused]] static void copy_text(char *dst, const char *s) { join(dst, s, ""); }

// Bounded rows use unrolled Model fields. Match the nth occurrence of each
// key to the nth old occurrence, then move its slots and mount bits together.
typedef struct { bool present; char text[CAP]; } RowIdentity;
typedef struct { void *field; size_t bytes; } RowField;
[[maybe_unused]] static void match_rows(RowIdentity *old, const char *const *keys, int count,
                                        const RowField *fields, int width) {
    int source[EX_KEYED_ROWS];
    bool taken[EX_KEYED_ROWS]={0}, keep[EX_KEYED_ROWS]={0};
    for (int i=0;i<count;++i) {
        source[i]=-1;
        if (!keys[i]) continue;
        for (int j=0;j<count;++j) {
            if (taken[j] || !old[j].present || !equal(old[j].text,keys[i])) continue;
            source[i]=j;
            taken[j]=keep[i]=true;
            break;
        }
    }
    // Fill unmatched destinations from retired rows, making a permutation.
    for (int i=0,j=0;i<count;++i) if (source[i]<0) {
        while (taken[j]) ++j;
        source[i]=j++;
    }
    for (int i=0;i<count;++i) {
        int j=source[i];
        if (j!=i || (!keep[i] && (keys[i] || old[i].present))) {
            for (int k=0;k<width;++k) {
                const RowField *dst=&fields[i*width+k], *src=&fields[j*width+k];
                if (dst->bytes!=src->bytes) {overflow=1;return;}
                unsigned char *a=dst->field, *b=src->field;
                for (size_t n=0;n<dst->bytes;++n) {
                    unsigned char saved=a[n];
                    a[n]=keep[i] ? b[n] : 0;
                    if (i!=j) b[n]=saved;
                }
            }
            for (int k=i+1;k<count;++k) if (source[k]==i) source[k]=j;
        }
        old[i].present=keys[i]!=NULL;
        if (keys[i]) copy_text(old[i].text,keys[i]);
    }
}
static bool html_space(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}
// An option without an explicit value reports its text with ASCII
// whitespace trimmed and collapsed. NBSP and other UTF-8 bytes survive.
[[maybe_unused]] static const char *option_value(char *out, const char *text) {
    int n = 0;
    bool space = false;
    for (; *text; ++text) {
        if (html_space(*text)) {
            space = n != 0;
            continue;
        }
        if (n + space >= CAP - 1) { overflow = 1; break; }
        if (space) out[n++] = ' ';
        space = false;
        out[n++] = *text;
    }
    out[n] = 0;
    return out;
}
// Resolve a space-separated list of text IDs in the order given. The
// per-control buffer remains valid until the next document projection.
[[maybe_unused]] static void resolve_label(Node *tree, int count, int i, char *out, const char *ids) {
    int n = 0;
    while (*ids) {
        while (html_space(*ids)) ++ids;
        const char *start = ids;
        while (*ids && !html_space(*ids)) ++ids;
        if (ids == start) break;
        for (int j = 0; j < count; ++j) {
            const char *id = tree[j].dom_id;
            if (!id || !tree[j].visible || !tree[j].text || !*tree[j].text) continue;
            const char *p = start;
            while (p != ids && *id == *p) { ++id; ++p; }
            if (*id || p != ids) continue;
            if (n && n < CAP - 1) out[n++] = ' ';
            for (const char *t = tree[j].text; *t; ++t) {
                if (n >= CAP - 1) { overflow = 1; return; }
                out[n++] = *t;
            }
            break;
        }
    }
    out[n] = 0;
    if (n) tree[i].label = out;
}
#include "languages.h"
#include "language-format.h"
#include "decimal.h"
#include "number-format.h"
#ifdef EX_TRIG
#include "trig.h"
#endif
// Intermediate expressions may print and compare non-finite values.
// Reject them when the expression writes to state or a numeric derive.
[[maybe_unused]] static double slot_number(double value) {
    if (value <= DBL_MAX && value >= -DBL_MAX) return value;
    if (booting) boot_refused = true;
    overflow = 1;
    return 0;
}
[[maybe_unused]] static unsigned timer_period(double value, bool once) {
    // An expired one-shot still takes a separate commit. A repeating
    // timer requires a positive interval, and must never run early.
    if (!(value >= -DBL_MAX && value <= 4294967295.0) || (!once && value < 1)) {
        if (booting) boot_refused = true;
        overflow = 1;
        return 0;
    }
    if (value <= 1) return 1;
    unsigned whole = (unsigned)value;
    return whole + (value > whole);
}
[[maybe_unused]] static double nearest(double n) {
    // Integer conversion below is exact for all nonintegral binary64s.
    // Comparing the fractional part avoids rounding 0.49999999999999994 up.
    if (!(n > -0x1p52 && n < 0x1p52) || n == 0) return n;
    double whole = (long long)n;
    double tail = n - whole;
    if (tail >= .5) return whole + 1;
    if (tail < -.5) return whole - 1;
    return !whole && n < 0 ? -0.0 : whole;
}
[[maybe_unused]] static double modulo(double a, double b) {
    if (!b || !(a >= -DBL_MAX && a <= DBL_MAX) || b != b)
        return (Binary64){.bits = 0x7ff8000000000000ull}.value;
    double left = a < 0 ? -a : a;
    double divisor = b < 0 ? -b : b;
    if (left < divisor) return a;
    // Binary long division keeps each subtraction exact even if the
    // quotient cannot fit in a double. All scaling is by powers of two.
    double step = divisor;
    while (step <= left / 2) step *= 2;
    for (;;) {
        if (left >= step) left -= step;
        if (!left || step == divisor) break;
        step /= 2;
    }
    return a < 0 ? -left : left;
}

// Array.from(text).length counts Unicode scalars without allocating an array.
[[maybe_unused]] static double scalar_count(const char *s) {
    int n=0;
    while (*s) if (((unsigned char)*s++&0xc0)!=0x80) ++n;
    return n;
}
// Like Exact's web host, count UTF-16 code units, including surrogate pairs.
[[maybe_unused]] static int units(const char *s) {
    int n = 0;
    for (; *s; ++s) {
        unsigned char c = *s;
        if ((c & 0xc0) != 0x80) n += 1 + (c >= 0xf0);
    }
    return n;
}
static int whitespace(unsigned u) {
    return (u >= 9 && u <= 13) || u == 32 || u == 0xa0 || u == 0x1680 || (u >= 0x2000 && u <= 0x200a) ||
           u == 0x2028 || u == 0x2029 || u == 0x202f || u == 0x205f || u == 0x3000 || u == 0xfeff;
}
static unsigned next_character(const char **cursor) {
    const char *s = *cursor;
    unsigned u = (unsigned char)*s++;
    if (u >= 0xc0) {
        u &= u < 0xe0 ? 31 : u < 0xf0 ? 15 : 7;
        while ((*s & 0xc0) == 0x80) u = u * 64 + (*s++ & 63);
    }
    *cursor = s;
    return u;
}
[[maybe_unused]] static const char *trim(char *dst, const char *s) {
    int n = 0, keep = 0;
    while (*s) {
        const char *start = s;
        int space = whitespace(next_character(&s));
        if (!space || n)
            while (start < s && n < CAP - 1)
                dst[n++] = *start++;
        if (!space) keep = n;
    }
    dst[keep] = 0;
    return dst;
}
[[maybe_unused]] static int search(const char *s, const char *part, int mode) {
    for (;;) {
        const char *a = s, *b = part;
        while (*b && *a == *b) {
            ++a;
            ++b;
        }
        if (!*b && (mode != 2 || !*a)) return 1;
        if (!*s || mode == 1) return 0;
        ++s;
    }
}

// UTF-8 otherwise sorts in code point order. In UTF-16 all astral values
// sort between the BMP ranges ending at D7FF and starting at E000.
static int order(unsigned char byte) { return byte == 0xee || byte == 0xef ? byte + 16 : byte; }
[[maybe_unused]] static int compare(const char *a, const char *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return order(*a) - order(*b);
}
[[maybe_unused]] static double choose(double a, double b, int minimum) {
    if (a != a) return a;
    if (b != b) return b;
    if (a == 0 && b == 0) {
        // min prefers -0 and max prefers +0, independent of argument order.
        bool negative = (Binary64){.value = a}.bits >> 63;
        return negative == minimum ? a : b;
    }
    return (a < b) == minimum ? a : b;
}
#include "text-list.h"
[[maybe_unused]] static const List *concat_list(List *dst, const List *a, const List *b) {
    dst->count = 0;
    append_list(dst, a, 0, a->count);
    append_list(dst, b, 0, b->count);
    return dst;
}
[[maybe_unused]] static int list_index(const List *src, const char *value) {
    for (int j=0; j<src->count; ++j) if (equal(list_text(src,j),value)) return j;
    return -1;
}
[[maybe_unused]] static const List *except_value(List *dst, const List *src, const char *value) {
    dst->count=0;
    for (int j=0; j<src->count; ++j)
        if (!equal(list_text(src,j),value)) append_list(dst,src,j,j+1);
    return dst;
}
// ToIntegerOrInfinity for list access. Clamp before converting to int so
// infinities and large finite values remain outside all list bounds.
static int list_position(double index) {
    if (index != index) return 0;
    if (index >= 2147483647.) return 2147483647;
    if (index <= -2147483647.) return -2147483647;
    return (int)index;
}
static int offset(double index, int n) {
    int v = list_position(index);
    if (v < 0) return v < -n ? 0 : v + n;
    return v > n ? n : v;
}
[[maybe_unused]] static const List *slice_list(List *dst, const List *src, double start, double end) {
    dst->count = 0;
    append_list(dst, src, offset(start, src->count), offset(end, src->count));
    return dst;
}
static int append_text(char *out, int capacity, int n, const char *text);
#include "navigation.h"
#include "sources.h"
#ifdef EX_PAGINATION
#include "pagination.h"
#endif
#include "providers.h"
#include "fences.h"
#include "results.h"
#include "activities.h"
#include "wall-time.h"
#include "storm.h"
#include "services.h"
#include "record-arrays.h"
typedef struct { const char *name, *value; bool numeric; } BodyArg;
[[maybe_unused]] static void source_body(char *out, const BodyArg *args) {
    JsonWriter w={.out=out,.cap=4*CAP};
    json_emit(&w,'{');
    for (int k=0;args[k].name;++k) {
        if (k) json_emit(&w,',');
        json_quote(&w,args[k].name);
        json_emit(&w,':');
        if (args[k].numeric) {
            for (const char *s=args[k].value; *s; ++s) json_emit(&w, *s);
        } else json_quote(&w,args[k].value);
    }
    json_emit(&w,'}');
    out[w.n]=0;
}
#ifdef EX_HTTP_PAYLOAD
typedef struct {
    const Json *values;
#ifdef EX_HEADER_TEMPLATES
    HeaderValues *headers;
    const char *const *patterns;
    unsigned omit;
#endif
#ifdef EX_GRAPHQL
    const char *query;
#endif
} RequestFields;
// Project URL, headers and canonical body from one argument evaluation.
static void source_payload(char *url,char *body,const char *pattern,RequestFields request) {
    const Json *params=request.values;
    enum { max_fields=sizeof ((ObjectStorage *)0)->cells/sizeof(Json) };
    SourceArg args[max_fields+1]={0};
    char numbers[max_fields][32];
    int count=0;
    for(const Json *v=params->first;v;v=v->next) {
        if(count==max_fields) {overflow=1;return;}
        const char *s=v->kind==J_STRING ? v->text : v->kind==J_NUMBER ? decimal(numbers[count],v->number) :
                      v->kind==J_BOOL ? (v->number?"true":"false") : NULL;
        if (s) args[count++]=(SourceArg){v->key,s};
    }
    source_url(url,pattern,args);
#ifdef EX_HEADER_TEMPLATES
    if (request.patterns) {
        request.headers->invalid=0;
        for (int j=0;request.patterns[j];++j)
            if (!source_expand(request.headers->value[j],request.patterns[j],args,true))
                request.headers->invalid=j+1;
    }
    // plan/src/fetch_body.rs: a parameter used only by a header must
    // not leak into the JSON document. Do not relink shared record fields.
    Json kept[max_fields],filtered;
    if (request.omit) {
        int i=0,n=0;
        for (const Json *v=params->first;v;v=v->next,++i) {
            if (i==max_fields) { overflow=1; return; }
            if (request.omit & (1u<<i)) continue;
            kept[n]=*v;
            kept[n++].next=NULL;
        }
        filtered=provider_object(n ? kept : NULL,n);
        params=&filtered;
    }
#endif
#ifdef EX_GRAPHQL
    Json fields[2],document;
    if (request.query) {
        fields[0]=(Json){.key="query",.kind=J_STRING,.text=request.query};
        fields[1]=nested_object("variables",params);
        document=provider_object(fields,2);
        params=&document;
    }
#endif
    JsonWriter writer={.out=body,.cap=4*CAP,.canonical=true};
    json_encode(&writer,params,0);
    body[writer.n]=0;
}
#endif
#ifdef EX_HTTP_READS
static void source_post(Resource *r,QueryBody *query,const char *pattern,RequestFields params,bool refresh) {
    r->post=query;
    if (*pattern) source_payload(r->desired,query->staged,pattern,params);
    else r->desired[0]=query->staged[0]=0;
    r->changed=refresh || !source_same(r);
}
#endif
#include "platform.h"
#ifdef EX_CANONICAL_LOCALE
#include "canonical-locale.h"
#endif
#ifdef EX_ELEMENT_LANG
#include "element-lang.h"
#endif
#ifdef EX_GRAPHEMES
#include "grapheme.h"
#endif
#ifdef EX_GRAPHEME_LISTS
#include "grapheme-rows.h"
#endif
#ifdef EX_ACCENTS
#include "accent.h"
#endif
#ifdef EX_NORMALIZE
#include "normalize.h"
#endif
#include "capture.h"
#include "layout.h"
#if defined(EX_VIEWPORT_SEGMENTS) || defined(EX_VIEWPORT_POSTURE) || defined(EX_VIEWPORT_DENSITY)
#include "viewport-segments.h"
#endif
typedef struct { const char *family; const unsigned char *data; int size,weight,italic; } Face;
#include "coins.h"
#include "live-store.h"
#include "live-socket.h"
#include "shared.h"
#include "cards.h"
#include "feed.h"
#include "geometry.h"
#include "reflow.h"
[[maybe_unused]] static void project_layers(Node *tree, int count, int *dialog);
[[maybe_unused]] static int dialog_target(const char *id) {
    for(int i=0;i<ex_count();++i)
        if(equal(ex_tag(i),"dialog") && equal(ex_dom_id(i),id) && ex_visible(ex_parent(i))) return i+1;
    return 0;
}
#ifdef EX_METER
// apps/surface-meter publishes the zoom to one decimal place, but draws
// with the original unrounded f32. Midpoints use ties to even.
static const Json *meter_record(float zoom) {
    static Json field, record;
    double scaled = (double)zoom * 10;
    int n = (int)scaled;
    if (scaled - n > .5 || (scaled - n == .5 && (n & 1))) ++n;
    field = (Json){.kind=J_NUMBER, .key="zoom", .number=n / 10.0};
    record = provider_object(&field, 1);
    return &record;
}
static float meter_arg;
static const char *meter_level(char *dst,double value) {
    meter_arg = (float)value;
    return decimal(dst,value);
}
#endif
#if defined(EX_MODERN) && !defined(EX_LIVE_LIST)
[[maybe_unused]] static void task_key(Timer *timer, const char *key) {
    static int generation;
    if (!timer->token || !equal(key, timer->key)) {
        copy_text(timer->key, key);
        timer->done = 0;
        timer->delay = timer->elapsed = 0;
        if (generation == 2147483647) generation = 0;
        timer->token = ++generation;
    }
}
#endif
#include "chat-history.h"
#include "playlist.h"
#include "sdui.h"
#include "fieldbook.h"
#include "dates.h"
#include "elapsed.h"
#include "tab-panels.h"
#include "files.h"
#include "sheet.h"
#include "shop.h"
#include "caltrain.h"
#if defined(EX_TEST) && defined(EX_ORACLE_MUTATIONS)
#include "test-sends.h"
#endif
#include "duo.h"
#if defined(EX_TEST) && defined(EX_ORACLE_SOURCES)
#include "oracle.h"
#endif
#ifdef EX_LOCAL_CHAT
static const Json *chat_transcript(const Json *, int);
#endif
#include <app.h>

#ifdef EX_TEST
#include "test-clock.h"
#endif
static const char *property(int i, const char *key);
#include "terminal.h"
#ifdef EX_SAMPLE_DATA
static int sample_bytes(const char *s) {
    int n=0;
    while (s && s[n]) ++n;
    return n;
}

#ifdef EX_SAMPLE_NOTES
// Only the two titles can change. Re-encode the original records on
// demand, preserving numeric identifiers and all other response fields.
static char sample_titles[2][CAP];
static bool sample_edited[2];
static const char *sample_reply(int slot, const char *url) {
    int index=equal(url,"https://notes.example/notes/1") ? 0 :
              equal(url,"https://notes.example/notes/2") ? 1 : -1;
    if (index < 0 && !equal(url,"https://notes.example/notes")) return NULL;
    Document *doc=source_document(&resources[slot]);
    if (equal(ex_request_method(slot),"PATCH")) {
        const char *body=ex_request_body(slot);
        const Json *update=json_read(doc,body,sample_bytes(body));
        const Json *title=json_member(update,"title");
        if (index<0 || !title || title->kind!=J_STRING || sample_bytes(title->text)>=CAP ||
            !equal(json_text(json_member(update,"id")),index==0?"1":"2")) return NULL;
        copy_text(sample_titles[index],title->text);
        sample_edited[index]=true;
    }
    const char *original=index<0 ? sample_notes : index==0 ? sample_first : sample_second;
    if (!sample_edited[0] && !sample_edited[1]) return original;
    const Json *input=json_read(doc,original,sample_bytes(original));
    if (!input) return NULL;
    for (const Json *note=index<0 ? input->first : input; note; note=note->next) {
        double id=json_num(json_member(note,"id"));
        int n=id==1 ? 0 : id==2 ? 1 : -1;
        if (n<0 || !sample_edited[n]) continue;
        for (Json *field=note->first; field; field=field->next)
            if (equal(field->key,"title")) field->text=sample_titles[n];
    }
    static char reply[16*CAP];
    return encoded(reply,sizeof reply,input);
}
#elif defined(EX_SAMPLE_LIST)
static const char *sample_reply(int slot, const char *url) {
    (void)slot;
    if (equal(url,"https://list.example/rows/1")) return sample_page1;
    if (equal(url,"https://list.example/rows/2")) return sample_page2;
    if (equal(url,"https://list.example/rows/3")) return sample_page3;
    if (equal(url,"https://list.example/rows/4")) return sample_page4;
    const char *prefix="https://list.example/search/";
    while (*prefix && *prefix==*url) { ++prefix; ++url; }
    return !*prefix && *url ? sample_search : NULL;
}
#else
static const char *sample_reply(int slot, const char *url) {
    (void)slot;
    return equal(url,"https://products.example/items") ? "[{\"id\":1,\"title\":\"Canvas tote\"}]" : NULL;
}
#endif

// Finish each published request through the same decoder as a host
// response. A mutation can publish a subsequent list refresh. Drain it
// here rather than reentering the delivery loop from the nested commit.
static void sample_deliver(void) {
    static bool busy;
    if (busy || overflow) return;
    busy=true;
    // A PATCH can refresh the list once. A changed contract that keeps
    // queueing requests must not spin indefinitely or fall back to HTTP.
    for (int pass=0; pass<2 && !overflow; ++pass) {
        bool delivered=false;
        for (int i=0; i<EX_SOURCES; ++i) {
            int token=ex_request_token(i);
            if (token<=0) continue;
            const char *body=sample_reply(i,ex_request_url(i));
            ex_respond(i,token,body,sample_bytes(body));
            delivered=true;
        }
        if (!delivered) break;
    }
    for (int i=0; i<EX_SOURCES; ++i)
        if (ex_request_token(i)>0) overflow=1;
    busy=false;
}
#endif

void ex_init(void) {
    booting = true;
    boot_refused = false;
#ifdef EX_DERIVE_BUDGET
    call_limit = false;
#endif
#ifdef EX_TERMINAL
    for (int i=0; i<MAX_PANES; ++i) panes[i].name[0]=0;
#endif
    clock_ms=0;
#ifdef EX_TEST
    test_committed_ms=0;
#endif
#ifdef EX_SDUI
    demo_init();
#endif
    overflow = 0;
#ifdef EX_SAMPLE_DATA
    for (int i=0; i<EX_SOURCES; ++i) {
        resources[i].url[0]=resources[i].desired[0]=0;
        resources[i].token=0;
        resources[i].changed=resources[i].failed=false;
        resources[i].value=NULL;
    }
#ifdef EX_SAMPLE_NOTES
    sample_edited[0]=sample_edited[1]=false;
#endif
#endif
#ifdef EX_LIVE_LIST
    store_reset();
#endif
    // Initialize in place. A compound literal can consume multiple MiB
    // of stack space on small JNI and native UI threads at -O0.
    for (size_t j = 0; j < sizeof model; ++j)
        ((unsigned char *)&model)[j] = 0;
    initial();
#ifdef EX_FIELDBOOK
    book_init();
#endif
#ifdef EX_FILES
    files_init();
#endif
#ifdef EX_SHEET
    sheet_init();
#endif
#ifdef EX_PLAYER
    player_queue=NULL;
    emit_effect(&model.effects,"openPlaylist",&(Json){.kind=J_OBJECT});
#endif
#ifdef EX_CHAT_HISTORY
    document_valid=0;
    emit_effect(&model.effects,"openDocument",&(Json){.kind=J_OBJECT});
#endif
    render();
#ifdef EX_SAMPLE_DATA
    sample_deliver();
#endif
    // A non-finite state or derive refuses the entire initial publication.
    // Keep diagnostics for unrelated capacity failures.
    booting = false;
    if (overflow && !boot_refused) {
        nodes[0] = (Node){.parent = -1,
                          .kind = EX_TEXT,
                          .visible = 1,
                          .text = "Exact: invalid arithmetic or oversized text at startup"};
#ifdef EX_DERIVE_BUDGET
        if (call_limit) nodes[0].text = "Exact: CallLimit (more than 65536 derive calls in one binding)";
#endif
    }
}
int ex_ready(void) { return !overflow; }
int ex_modern(void) {
#ifdef EX_MODERN
    return 1;
#else
    return 0;
#endif
}
int ex_count(void) {
    if (boot_refused) return 0;
    return overflow ? 1 : (int)(sizeof nodes / sizeof nodes[0]);
}
static int valid(int i) { return i >= 0 && i < ex_count(); }
#include "forma.h"
#ifdef EX_FRAMES
int ex_frame_count(void) { return EX_FRAMES; }
int ex_frame_percent(int j) { return j>=0 && j<EX_FRAMES ? frames[j].percent : -1; }
const char *ex_frame_name(int j) { return j>=0 && j<EX_FRAMES ? frames[j].name : ""; }
const char *ex_frame_key(int j) { return j>=0 && j<EX_FRAMES ? frames[j].key : ""; }
const char *ex_frame_value(int j) { return j>=0 && j<EX_FRAMES ? frames[j].value : ""; }
#else
int ex_frame_count(void) { return 0; }
int ex_frame_percent(int j) { (void)j; return -1; }
const char *ex_frame_name(int j) { (void)j; return ""; }
const char *ex_frame_key(int j) { (void)j; return ""; }
const char *ex_frame_value(int j) { (void)j; return ""; }
#endif
int ex_parent(int i) { return valid(i) ? nodes[i].parent : -1; }
int ex_kind(int i) { return valid(i) ? nodes[i].kind : -1; }
int ex_svg(int i) { return valid(i) && nodes[i].svg; }
int ex_pressable(int i) { return valid(i) && nodes[i].pressable; }
int ex_commit_only(int i) { return valid(i) && nodes[i].commit; }
int ex_start(int i) { return valid(i) && nodes[i].start; }
int ex_width(int i) { return valid(i) ? nodes[i].width : 0; }
int ex_height(int i) { return valid(i) ? nodes[i].height : 0; }
int ex_full_height(int i) { return valid(i) && nodes[i].full_height; }
int ex_font_size(int i) { return valid(i) ? nodes[i].font_size : 0; }
const char *ex_font(int i) { return valid(i) && nodes[i].font ? nodes[i].font : ""; }
const char *ex_color(int i) { return valid(i) && nodes[i].color ? nodes[i].color : ""; }
int ex_tabular(int i) { return valid(i) && nodes[i].tabular; }
int ex_rich_button(int i) { return valid(i) && nodes[i].rich; }
int ex_list_rows(int i) { return valid(i) && nodes[i].list_rows; }
int ex_padding_x(int i) { return valid(i) ? nodes[i].padding_x : 0; }
int ex_margin_top(int i) { return valid(i) ? nodes[i].margin_top : 0; }
int ex_min_zero(int i) { return valid(i) ? nodes[i].min_zero : 0; }
const char *ex_tag(int i) { return valid(i) && nodes[i].tag ? nodes[i].tag : ""; }
int ex_absolute(int i) { return valid(i) && nodes[i].absolute; }
int ex_relative(int i) { return valid(i) && nodes[i].relative; }
int ex_selected(int i) { return valid(i) && nodes[i].selected; }
const char *ex_controls(int i) { return valid(i) && nodes[i].controls ? nodes[i].controls : ""; }
const char *ex_nav_key(int i) { return valid(i) && nodes[i].nav_key ? nodes[i].nav_key : ""; }
const char *ex_nav_back(int i) { return valid(i) && nodes[i].nav_back ? nodes[i].nav_back : ""; }
const char *ex_dom_id(int i) { return valid(i) && nodes[i].dom_id ? nodes[i].dom_id : ""; }
const char *ex_option(int i) { return valid(i) && nodes[i].option ? nodes[i].option : ""; }
int ex_switch(int i) { return valid(i) && nodes[i].toggle; }
int ex_radio(int i) { return valid(i) && nodes[i].radio; }
const char *ex_role(int i) { return valid(i) && nodes[i].role ? nodes[i].role : ""; }
const char *ex_name(int i) { return valid(i) && nodes[i].name ? nodes[i].name : ""; }
const char *ex_icon(int i) { return valid(i) && nodes[i].icon ? nodes[i].icon : ""; }
int ex_pressed(int i) { return valid(i) ? nodes[i].pressed - 1 : -1; }
int ex_explicit_style(int i) { return valid(i) && nodes[i].button_style; }
const char *ex_button_style(int i) {
    if (ex_explicit_style(i)) return nodes[i].button_style;
    return *ex_icon(i) && !*ex_text(i) ? "plain" : "bordered";
}
const char *ex_label_id(int i) { return valid(i) && nodes[i].label_id ? nodes[i].label_id : ""; }
int ex_gap(int i) { return valid(i) ? nodes[i].gap : 0; }
int ex_padding_top(int i) { return valid(i) ? nodes[i].top : 0; }
int ex_full_width(int i) { return valid(i) && nodes[i].full_width; }
int ex_padding(int i) { return valid(i) ? nodes[i].padding : 0; }
int ex_flex(int i) { return valid(i) ? nodes[i].flex : 0; }
int ex_heading(int i) { return valid(i) ? nodes[i].heading : 0; }
int ex_disabled(int i) { return !valid(i) || nodes[i].disabled; }
int ex_checked(int i) { return valid(i) && nodes[i].checked; }
const char *ex_text(int i) { return valid(i) && nodes[i].text ? nodes[i].text : ""; }
int ex_has_text(int i) { return valid(i) && nodes[i].text != NULL; }
int ex_text_length(int i) {
    if (valid(i) && nodes[i].text_size) return nodes[i].text_size;
    const char *s=ex_text(i);
    int length=0;
    while (s[length]) ++length;
    return length;
}
const char *ex_label(int i) { return valid(i) && nodes[i].label ? nodes[i].label : ""; }
int ex_has_label(int i) { return valid(i) && nodes[i].label != NULL; }
const char *ex_placeholder(int i) {
    return valid(i) && nodes[i].placeholder ? nodes[i].placeholder : "";
}
const char *ex_id(int i) { return valid(i) && nodes[i].id ? nodes[i].id : ""; }
int ex_visible(int i) { return valid(i) && nodes[i].visible; }

static int commit(void);
#ifdef EX_HTTP_PARALLEL
// Each outstanding send has a stable transport index. All sends from the
// same source share its method, response schema and header declarations.
static const HttpCall *parallel_call(int i) {
    int offset=i-EX_SOURCES;
    return &parallel_calls[offset/PARALLEL_LIMIT][offset%PARALLEL_LIMIT];
}
#endif
[[maybe_unused]] static int request_slot(int i) {
#ifdef EX_HTTP_PARALLEL
    if (i>=EX_SOURCES && i<ex_request_count()) return parallel_call(i)->slot;
#endif
    return i;
}
#ifdef EX_HEADER_TEMPLATES
static const HeaderValues *request_fields_at(int i) {
#ifdef EX_HTTP_PARALLEL
    if (i>=EX_SOURCES) return &parallel_call(i)->headers;
#endif
#ifdef EX_HTTP_READS
    if (resources[i].post) return &resources[i].post->headers;
#endif
#ifdef EX_REMOTE_MUTATIONS
    return &model.headers[i];
#else
    (void)i;
    return NULL;
#endif
}
static const char *invalid_header(int i) {
    const HeaderValues *fields=request_fields_at(i);
    return fields && fields->invalid ? request_headers[request_slot(i)][fields->invalid-1][0] : NULL;
}
#endif
#include "http-queue.h"
#if defined(EX_HTTP_HEADERS) || !defined(__wasm__)
EX_API(ex_request_header) const char *ex_request_header(int i, int pair, int value) {
#ifdef EX_HTTP_HEADERS
    if (ex_request_token(i) && pair>=0 && pair<EX_HTTP_HEADERS) {
        int slot=request_slot(i);
        const char *s=request_headers[slot][pair][!!value];
        if (s) return s;
#ifdef EX_HEADER_TEMPLATES
        if (value && pair<EX_HEADER_TEMPLATES && request_headers[slot][pair][0]) {
            const HeaderValues *fields=request_fields_at(i);
            if (fields && !fields->invalid) return fields->value[pair];
        }
#endif
    }
#else
    (void)i; (void)pair; (void)value;
#endif
    return "";
}
#endif
const char *ex_request_body(int i) {
#ifdef EX_HTTP_PARALLEL
    if (i>=EX_SOURCES) return ex_request_token(i)>0 ? parallel_call(i)->body : "";
#endif
#ifdef EX_HTTP_READS
    if (ex_request_token(i) && resources[i].post) return resources[i].post->body;
#endif
#ifdef EX_REMOTE_MUTATIONS
    if (ex_request_token(i) && posts[i]) return model.bodies[i];
#else
    (void)i;
#endif
    return "";
}
#ifndef EX_STORM
const char *ex_request_method(int i) {
    i=request_slot(i);
#ifdef EX_HTTP_READS
    if (i>=0 && i<EX_SOURCES && resources[i].post) return "POST";
#endif
#ifdef EX_REMOTE_MUTATIONS
    if (i>=0 && i<EX_SOURCES && posts[i]) return posts[i] == 2 ? "PATCH" : "POST";
#else
    (void)i;
#endif
    return "GET";
}
#ifdef EX_SOURCES
int ex_respond(int i,int token,const char *bytes,int length) {
    return ex_respond_status(i,token,200,bytes,length);
}
#else
int ex_respond_status(int i,int token,int status,const char *bytes,int length) {
    return ex_respond(i,token,bytes,status==200?length:0);
}
#endif
#endif
#ifdef EX_STORM
#include "storm-http.h"
#elif defined(EX_SOURCES)
#include "event-streams.h"
#ifdef EX_TIMEOUTS
EX_API(ex_request_timeout) unsigned ex_request_timeout(int i) {
    i=request_slot(i);
    return i>=0 && i<EX_SOURCES ? request_timeout_ms[i] : 0;
}
#endif
#ifdef EX_LIVE_READS
// Poll in the background. Keep the accepted answer visible through
// refreshes and the first transient failure, as in web/src/live_reads.js.
EX_API(ex_live_state) int ex_live_state(int i) {
    if (i<0 || i>=EX_SOURCES || !request_live[i] || !*resources[i].url) return 0;
    return resources[i].failed ? -1 : resources[i].value ? 2 : 1;
}
EX_API(ex_live_poll) int ex_live_poll(int i) {
    if (!ex_live_state(i) || ex_request_token(i)) return 0;
    if (sequence==2147483647) sequence=0;
    resources[i].quiet=true;
    return resources[i].token=++sequence;
}
EX_API(ex_live_skip) int ex_live_skip(int i,int token) {
    if (!ex_live_state(i) || !resources[i].quiet || ex_request_token(i)!=token) return 0;
    resources[i].quiet=false;
    resources[i].token=0;
    return 1;
}
#endif
int ex_request_count(void) {
#ifdef EX_HTTP_PARALLEL
    return EX_SOURCES+EX_HTTP_PARALLEL*PARALLEL_LIMIT;
#else
    return EX_SOURCES;
#endif
}
#ifdef EX_WEB_SNAPSHOTS
#ifdef EX_ROUTES
EX_API(ex_snapshot_path) const char *ex_snapshot_path(int i) {
    return i>=0 && i<route_table.count ? route_table.routes[i].pattern : NULL;
}
#endif
// A normal HTTP completion can accept an error and repaint a retry UI.
// Build-time data must instead yield a successful, validated resource.
EX_API(ex_snapshot) int ex_snapshot(int slot,int token,const char *bytes,int size) {
    return slot>=0 && slot<EX_SOURCES && size>0 && size<JSON_BYTES && ex_respond(slot,token,bytes,size) &&
           !resources[slot].failed && !overflow;
}
#endif
#ifdef EX_VISIT_READS
EX_API(ex_request_visit) int ex_request_visit(int i) {
    return i>=0 && i<EX_SOURCES ? resources[i].visit : 0;
}
EX_API(ex_visit_alive) int ex_visit_alive(int visit) {
    for (int i=0;i<route_table.tabs;++i)
        for (int j=0;j<model.tabs[i].count;++j)
            if (model.tabs[i].entries[j].id+1==visit) return 1;
    return 0;
}
#endif
int ex_request_token(int i) {
#ifdef EX_HTTP_PARALLEL
    if (!overflow && i>=EX_SOURCES && i<ex_request_count()) {
        int offset=i-EX_SOURCES;
        return model.parallel[offset/PARALLEL_LIMIT].token[offset%PARALLEL_LIMIT];
    }
#endif
    return !overflow && i >= 0 && i < EX_SOURCES ? resources[i].token : 0;
}
const char *ex_request_url(int i) {
    if (!ex_request_token(i)) return "";
#ifdef EX_HEADER_TEMPLATES
    // Invalid header values must not leave the device. An empty URL
    // follows the host's ordinary failure path without invoking fetch.
    if (invalid_header(i)) return "";
#endif
#ifdef EX_HTTP_PARALLEL
    if (i>=EX_SOURCES) return parallel_call(i)->url;
#endif
    return resources[i].url;
}
int ex_respond_status(int i, int token, int status, const char *bytes, int length) {
    if (token <= 0 || token != ex_request_token(i)) return 0;
#ifdef EX_HTTP_PARALLEL
    if (i>=EX_SOURCES) return parallel_finish(i,status,bytes,length);
#endif
    Resource *r = &resources[i];
    r->token = 0;
#ifdef EX_LIVE_READS
    r->quiet=false;
#endif
    bool ok=status>=200 && status<300;
#ifdef EX_HTTP_MEMBERS
    const Json *retained=r->member ? r->value : NULL;
#endif
    r->value = ok ? source_read(r, sources[i], bytes, length) : NULL;
    r->failed = !r->value;
#ifdef EX_HTTP_MEMBERS
    if (r->failed) r->value=retained;
#endif
#ifdef EX_SOURCE_PROBLEMS
    if (r->failed) http_problem(&request_failures[i], i, status, bytes, length);
#endif
#ifdef EX_REMOTE_MUTATIONS
    int action = completion[i];
    if (action) {
#ifdef EX_HTTP_QUEUES
        if (queue_ids[i] >= 0) return http_finish(i, status, bytes, length);
#endif
        Result *reply=&model.replies[action-1];
        reply->pending=0;
        if (r->failed) http_problem(reply,i,status,bytes,length);
        else {
#ifdef EX_HTTP_MEMBERS
            source_accept(r);
#endif
            *reply=(Result){.external=r->value};
        }
        pending=model;
        http_refresh(i,!r->failed);
        if (!r->failed) complete_action(action);
#ifdef EX_FAILURE_HANDLERS
        else complete_action(-action);
#endif
        return commit();
    }
#endif
    render();
    if (overflow) {
        // A bad response must leave the retry UI usable.
#ifdef EX_HTTP_MEMBERS
        r->value = retained;
#else
        r->value = NULL;
#endif
        r->failed = true;
        overflow = 0;
        render();
    }
#ifdef EX_HTTP_MEMBERS
    else source_accept(r);
#endif
    return 1;
}
#ifdef __wasm__
static char response[JSON_BYTES];
char *ex_response_buffer(void) { return response; }
#endif
#else
int ex_request_count(void) { return 0; }
int ex_request_token(int i) { (void)i; return 0; }
const char *ex_request_url(int i) { (void)i; return ""; }
int ex_respond(int i, int token, const char *bytes, int length) {
    (void)i; (void)token; (void)bytes; (void)length;
    return 0;
}
#ifdef __wasm__
#if defined(EX_SHEET) || defined(EX_FILES) || defined(EX_FIELDBOOK) || defined(EX_PLAYER) || defined(EX_CHAT_HISTORY) || defined(EX_SERVICES) || defined(EX_HISTORY) || defined(EX_LIVE_LIST)
char *ex_response_buffer(void) { static char response[JSON_BYTES];return response; }
#else
char *ex_response_buffer(void) { return NULL; }
#endif
#endif
#endif

int ex_timer_token(int j) {
#if defined(EX_TIMERS) && (defined(EX_LIVE_LIST) || defined(EX_MODERN))
    return ex_timer_delay(j) > 0 ? model.timers[j].token : 0;
#else
    (void)j;
    return 0;
#endif
}
static int commit(void) {
#ifdef EX_HTTP_QUEUES
    http_prepare();
#endif
#ifdef EX_ORACLE_MUTATIONS
    test_answer_sends();
#endif
#ifdef EX_SHEET
    sheet_revision=sheet_revision==2147483647?1:sheet_revision+1;
#endif
#ifdef EX_FILES
    files_revision=files_revision==2147483647?1:files_revision+1;
#endif
#ifdef EX_CHAT_HISTORY
    document_revision = document_revision==2147483647 ? 1 : document_revision+1;
#endif
#ifdef EX_PLAYER
    if (queue_changed(&pending))
        playlist_version=playlist_version==2147483647?1:playlist_version+1;
#endif
    previous = model;
    model = pending;
#ifdef EX_LOCAL_CHAT
    if (CHAT_STREAMED && !CHAT_RECEIVING && resources[CHAT_SLOT].token) {
        resources[CHAT_SLOT].token=0;
        model.replies[completion[CHAT_SLOT]-1]=(Result){.failed=1};
    }
#endif
#ifdef EX_FIELDBOOK
    const Json *old_book=book;
    if(book_next)book=book_next;
    book_next=NULL;
    if (old_book!=book || book_selection_changed(&previous))
        book_rows_version=book_rows_version==2147483647?1:book_rows_version+1;
    if(model.completed)render();
#endif
#if defined(EX_LIVE_LIST) || defined(EX_SERVICES) || defined(EX_FIELDBOOK)
    if(model.completed) {
        int n=model.completed;
        model.completed=0;
        pending=model;
        complete_action(n);
        model=pending;
    }
#endif
    render();
#ifdef EX_SAMPLE_DATA
    sample_deliver();
#endif
#ifdef EX_FIELDBOOK
    if (overflow)book=old_book;
    else if(book!=old_book)book_revision=book_revision==2147483647?1:book_revision+1;
#endif
#ifdef EX_TEST
    if (!overflow) test_committed_ms = clock_ms;
#endif
    if (!overflow) return 1;
    model = previous;
    overflow = 0;
#ifdef EX_TEST
    // A refused turn does not change the time visible to committed
    // derives and nodes. The next input still arrives at the advanced time.
    double attempted = clock_ms;
    clock_ms = test_committed_ms;
    render();
    clock_ms = attempted;
#else
    render();
#endif
    return 0;
}
#include "presentation.h"
#include "provider-events.h"
#include "device.h"
#include "releases.h"
#include "video.h"
#include "store-events.h"
#include "persist.h"
#include "row-templates.h"
#include "exclusions.h"
#include "fence-events.h"
#include "live-events.h"
#include "service-events.h"
#include "report.h"
#include "local-chat.h"
#ifndef EX_WEBVIEW
const char *ex_page_html(const char *path) { (void)path; return ""; }
#endif
#include "stock.h"
#include "effects.h"
#include "component-events.h"
#include "capture-events.h"
#include "stream.h"
const unsigned char *ex_asset_data(int i) { return valid(i) ? nodes[i].asset : NULL; }
int ex_asset_size(int i) { return valid(i) ? nodes[i].asset_size : 0; }
#ifdef EX_TIMERS
int ex_timer_count(void) { return EX_TIMERS; }
int ex_timer_delay(int j) {
    if (overflow || j < 0 || j >= EX_TIMERS) return -1;
    const Timer *timer = &model.timers[j];
    if (timer->done || !timer->delay) return -1;
    unsigned remaining = timer->delay - timer->elapsed;
    return remaining > 2147483647u ? 2147483647 : (int)remaining;
}
int ex_timer_fire(int j) {
    if (ex_timer_delay(j) <= 0) return 0;
#ifndef EX_TEST
    // The host delay is signed. Split longer unsigned Contract intervals
    // across wakes without running the action before its deadline.
    Timer *timer = &model.timers[j];
    if (timer->delay - timer->elapsed > 2147483647u) {
        timer->elapsed += 2147483647u;
        return 1;
    }
    timer->elapsed = 0;
#endif
    pending = model;
    fire_timer(j);
    return commit();
}
#else
int ex_timer_count(void) { return 0; }
int ex_timer_delay(int j) { (void)j; return -1; }
int ex_timer_fire(int j) { (void)j; return 0; }
#endif

static int dispatch_event(int i, const char *value, bool check_disabled) {
#if defined(__wasm__) && defined(EX_PRESENTATION)
    if (!scripted_dialog_click && !active_node(i)) return 0;
#elif defined(EX_PRESENTATION)
    if (!active_node(i)) return 0;
#endif
    if (overflow || !ex_visible(i) || (check_disabled && ex_disabled(i))) return 0;
    pending = model;
    if (!dispatch(i, value)) return 0;
#ifdef EX_TEST_REFUSALS
    int action = pending.property_action;
    int ok = commit();
    property_ran(action,ok,"handler");
    return ok;
#else
    return commit();
#endif
}
static int event(int i, const char *value) {
    return dispatch_event(i, value, true);
}
static bool input_text_ok(const char *s) {
#ifdef EX_WIDE_URL
    const int limit=1024;
#else
    const int limit=CAP;
#endif
    if (s) for (int j=0;j<limit;++j) if (!s[j]) return true;
    return false;
}
#ifdef EX_ROUTES
static const NavStack *selected_stack(void) { return &model.tabs[model.nav.selected]; }
#if defined(__wasm__) && defined(EX_ROUTE_SPLIT)
EX_API(ex_split_path) const char *ex_split_path(void) {
    int level=nodes[EX_ROUTE_SPLIT].layer;
    return level>0 ? nav_frame(selected_stack(),level-1)->url : "";
}
#endif
#if defined(__wasm__) && defined(EX_ROUTE_GUARD)
// A synthetic blur may cause another action before history accepts the
// first change. Keep the last published state across both model commits.
static struct Model guard_saved;
// A rejected navigation may have changed unrelated GET arguments as
// well. Restore their published addresses without copying JSON buffers.
static struct {
    char url[CAP];
    int token;
    bool failed;
    const Json *value;
#ifdef EX_VISIT_READS
    int visit;
#endif
} guard_reads[EX_SOURCES];
EX_API(ex_guard_reset) int ex_guard_reset(void) { return model.guard_reset!=guard_saved.guard_reset; }
EX_API(ex_guard_depth) int ex_guard_depth(void) { return selected_stack()->count; }
EX_API(ex_guard_commit) void ex_guard_commit(int accept) {
    if (accept) {
        guard_saved=model;
        for (int i=0;i<EX_SOURCES;++i) {
            Resource *r=&resources[i];
            copy_text(guard_reads[i].url,r->url);
            guard_reads[i].token=r->token;
            guard_reads[i].failed=r->failed;
            guard_reads[i].value=r->value;
#ifdef EX_VISIT_READS
            guard_reads[i].visit=r->visit;
#endif
        }
    } else {
        model=guard_saved;
        for (int i=0;i<EX_SOURCES;++i) {
            Resource *r=&resources[i];
            copy_text(r->url,guard_reads[i].url);
            r->token=guard_reads[i].token;
            r->failed=guard_reads[i].failed;
            r->value=guard_reads[i].value;
#ifdef EX_VISIT_READS
            r->visit=guard_reads[i].visit;
#endif
        }
        render();
    }
}
#endif
#if defined(__wasm__) && defined(EX_SAVED_ROUTES)
// Publish the committed stack, including inactive tabs. A URL alone cannot
// distinguish two visits opened from the same saved router.
EX_API(ex_history_tabs) int ex_history_tabs(void) { return route_table.tabbed ? route_table.tabs : 0; }
EX_API(ex_history_selected) int ex_history_selected(void) { return model.nav.selected; }
EX_API(ex_history_next) int ex_history_next(void) { return model.nav.next; }
EX_API(ex_history_pattern) const char *ex_history_pattern(int i) {
    return i>=0 && i<route_table.count ? route_table.routes[i].pattern : "";
}
static const Visit *history_visit(int tab,int i) {
    if (tab<0 || tab>=route_table.tabs || i<0 || i>=model.tabs[tab].count) return NULL;
    return model.tabs[tab].entries+i;
}
EX_API(ex_history_id) int ex_history_id(int tab,int i) {
    const Visit *v=history_visit(tab,i);
    return v ? v->id : -1;
}
EX_API(ex_history_field) const char *ex_history_field(int tab,int i,int field) {
    const Visit *v=history_visit(tab,i);
    if (!v) return "";
    switch (field) {
    case 0: return v->name;
    case 1: return v->url;
    case 2: return v->tab;
    case 3: return v->fragment;
    default: return v->pattern;
    }
}
#endif
#if defined(__wasm__) && (defined(EX_QUERY_ROUTES) || defined(EX_ROUTE_GUARD))
// An initial URL opens its parent chain. A history traversal restores
// only the destination visit over the matching prefix checked by the host.
// Neither is an authored link, so neither should run navigate handlers.
EX_API(ex_query_arrive) int ex_query_arrive(const char *path,int tab,int depth,int id) {
    if (overflow || !input_text_ok(path) || !*path) return 0;
    pending=model;
    if (!depth) {
        if (!nav_apply(route_table,&pending.nav,pending.tabs,NAV_OPEN,path)) {
            overflow=0;
            return 0;
        }
        return commit();
    }
    if (tab<0 || tab>=route_table.tabs || depth<1 || depth>EX_ROWS || id<0 || id>=model.nav.next)
        return 0;
    NavStack *s=&pending.tabs[tab];
    if (depth>s->count+1) return 0;
    Visit page={.id=id,.tab=s->name};
    nav_url(&page,path);
    if (overflow) { overflow=0;return 0; }
    int index=nav_match(route_table,page.url);
    if (index<0 || !equal(page.location,path)) return 0;
    page.name=route_table.routes[index].name;
    page.pattern=route_table.routes[index].pattern;
    if (depth<s->count && s->entries[depth-1].id!=id) return 0;
    for (int i=0;i<route_table.tabs;++i)
        for (int j=0;j<model.tabs[i].count;++j)
            if (model.tabs[i].entries[j].id==id && (i!=tab || j!=depth-1)) return 0;
    pending.nav.selected=tab;
    s->entries[depth-1]=page;
    s->count=depth;
    return commit();
}
#endif
#if defined(__wasm__) && (defined(EX_QUERY_ROUTES) || defined(EX_LIVE_PAGES))
// The Web shell distinguishes a replacement from a push on the same path.
EX_API(ex_route_level) int ex_route_level(void) {
    return model.nav.selected*EX_ROWS+selected_stack()->count;
}
#endif
int ex_can_back(void) { return !overflow && (ex_dialog() >= 0 || selected_stack()->count > 1); }
int ex_back(void) {
    if (ex_dialog() >= 0) return ex_dismiss();
    if (!ex_can_back()) return 0;
    for (int k=0; k<ex_count(); ++k) {
        if (!ex_visible(k) || !nodes[k].nav_back || !*nodes[k].nav_back) continue;
        for (int j=0; j<ex_count(); ++j) {
            if (ex_visible(j) && equal(ex_dom_id(j),nodes[k].nav_back)) return ex_press(j);
        }
    }
    pending = model;
    dispatch(-1, "");
    return commit();
}
const char *ex_location(void) {
    if (overflow) return "";
    return nav_top(selected_stack())->location;
}
int ex_go(const char *path) {
    if (overflow || !path || !*path) return 0;
#ifdef EX_WIDE_URL
    if (!input_text_ok(path)) return 0;
#endif
#ifdef EX_SHOP
    static char target[CAP];
    if(search(path,"/products/",1))path=join(target,"/product/",path+10);
    else if(search(path,"/collections/",1))path=join(target,"/collection/",path+13);
#endif
    pending = model;
    if (!dispatch(-2, path) && !overflow) return 0;
    return commit();
}
#else
int ex_can_back(void) { return ex_dialog() >= 0; }
int ex_back(void) { return ex_dismiss(); }
const char *ex_location(void) { return ""; }
int ex_go(const char *path) { (void)path; return 0; }
#endif
const char *ex_detents(void) {
    int i=ex_modal();
    return i>=0 ? property(i,"detents") : "";
}
int ex_press(int i) {
    if (ex_kind(i) != EX_BUTTON && ex_kind(i) != EX_TOGGLE && !ex_pressable(i)) return 0;
#ifdef EX_PRESENTATION
    if (*property(i, "commandfor")) return dialog_command(i);
#endif
    return event(i, ex_radio(i) ? ex_option(i) : "");
}
static int text_event(int i, const char *s) {
    return input_text_ok(s) && event(i, s);
}
#include "input-time.h"
int ex_input(int i, const char *s) {
    if (!input_text_ok(s) || !ex_visible(i) || equal(property(i, "readonly"), "true")) return 0;
    if (ex_radio(i)) return equal(s, ex_option(i)) && ex_press(i);
#ifdef __wasm__
    if (ex_kind(i)==EX_TOGGLE) return (equal(s,"true") || equal(s,"false")) && event(i,s);
#endif
    if (ex_kind(i)==EX_INPUT && !input_time_ok(i,s)) return 0;
    const char *tag = ex_tag(i);
    if (equal(tag, "select")) {
        for (int j=i+1; j<ex_count(); ++j) {
            if (!ex_visible(j) || ex_disabled(j) || !equal(ex_tag(j),"option") || !equal(ex_option(j),s)) continue;
            int group=ex_parent(j);
            if (group==i || (ex_parent(group)==i && equal(ex_tag(group),"optgroup")))
                return event(i,s);
        }
        return 0;
    }
    return (ex_kind(i) == EX_INPUT || equal(tag, "item-entry") || equal(tag, "guide-query") ||
            equal(tag, "guide-segments") || equal(tag, "guide-list")) && event(i, s);
}
static bool is_meter(int i) {
#ifdef EX_METER
    return ex_visible(i) && equal(ex_tag(i), "canvas");
#else
    (void)i;
    return false;
#endif
}
double ex_meter_fraction(int i) {
    if (!is_meter(i)) return 0;
#ifdef EX_METER
    float width = meter_arg * model.zoom;
    return width > 1 ? 1 : width < 0 ? 0 : width;
#else
    return 0;
#endif
}
int ex_meter_pinch(int i, double scale) {
    if (!is_meter(i) || !(scale > 0 && scale <= 3.4e38)) return 0;
#ifdef EX_METER
    float zoom = model.zoom * (float)scale;
    pending = model;
    pending.zoom = zoom > 8 ? 8 : zoom < 1 ? 1 : zoom;
    return commit();
#else
    return 0;
#endif
}
int ex_message(int i, const char *s) {
#ifdef EX_CALTRAIN
    if (equal(ex_tag(i), "iframe")) return text_event(i, s);
#endif
    return (equal(ex_tag(i), "exact-swatch") || is_meter(i) || equal(property(i,"surface"),"terminal")) && text_event(i, s);
}
#include "chat-events.h"
#include "fieldbook-events.h"
#include "files-events.h"
#include "sheet-events.h"
#include "shop-events.h"
#include "caltrain-events.h"
#include "duo-events.h"
