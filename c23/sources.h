// HTTPS source bindings. Hosts supply bytes asynchronously. The same
// completion protocol is used by native hosts, Wasm and headless tests.
#include "json.h"
#ifdef EX_HEADER_TEMPLATES
typedef struct { char value[EX_HEADER_TEMPLATES][CAP]; int invalid; } HeaderValues;
#endif
#ifdef EX_HTTP_READS
typedef struct {
    char body[4*CAP], staged[4*CAP];
#ifdef EX_HEADER_TEMPLATES
    HeaderValues headers, staged_headers;
#endif
} QueryBody;
static QueryBody query_bodies[EX_HTTP_READS];
#endif
typedef struct {
    char url[CAP], desired[CAP];
    int token;
#ifdef EX_VISIT_READS
    int visit, next_visit;
#endif
    bool changed, failed;
#ifdef EX_LIVE_READS
    bool quiet;
#endif
#ifdef EX_EVENT_STREAMS
    bool stream,received;
#endif
    const Json *value;
    Document doc;
#ifdef EX_HTTP_READS
    QueryBody *post;
#endif
#ifdef EX_HTTP_MEMBERS
    Document *accepted;
    bool member;
#endif
} Resource;
typedef struct {
    const char *pointer;
    const Schema *shape;
    bool array;
    int kind;
    bool optional,graphql;
} Source;
typedef struct {
    const char *name, *value;
} SourceArg;

#if defined(EX_HTTP_QUEUES) || defined(EX_HTTP_PARALLEL)
// A turn writes only unused entries. Tracking their ownership in the
// model lets a refused turn roll back without copying request bodies.
typedef struct {
    int slot;
    char url[CAP], body[4*CAP];
#ifdef EX_HEADER_TEMPLATES
    HeaderValues headers;
#endif
} HttpCall;
#endif
#ifdef EX_HTTP_PARALLEL
enum { PARALLEL_LIMIT = 64 };
typedef struct {
    unsigned long long issued, concluded, order[PARALLEL_LIMIT];
    int token[PARALLEL_LIMIT];
} HttpParallel;
static HttpCall parallel_calls[EX_HTTP_PARALLEL][PARALLEL_LIMIT];
[[maybe_unused]] static void parallel_detach(HttpParallel *group) {
    for (int j=0; j<PARALLEL_LIMIT; ++j)
        if (group->token[j]>0) group->token[j]=-1;
}
static HttpCall *parallel_reserve(HttpParallel *group, int q, int slot) {
    for (int j=0; j<PARALLEL_LIMIT; ++j) {
        if (group->token[j]>0) continue;
        group->order[j]=++group->issued;
        group->token[j]=(int)((group->issued-1)%2147483647)+1;
        HttpCall *call=&parallel_calls[q][j];
        call->slot=slot;
        call->body[0]=0;
        return call;
    }
    overflow=1;
    return NULL;
}
#endif
#ifdef EX_HTTP_QUEUES
// One request may be in flight and 64 may wait.
enum { HTTP_CAPACITY = 65 };
typedef struct { int head, count; bool active, landing; } HttpQueue;
static HttpCall http_calls[EX_HTTP_QUEUES][HTTP_CAPACITY];
static HttpCall *http_reserve(HttpQueue *queue, int q, int slot) {
    if (queue->count >= HTTP_CAPACITY - queue->landing) {
        overflow = 1;
        return NULL;
    }
    int at = (queue->head + queue->count++) % HTTP_CAPACITY;
    HttpCall *call = &http_calls[q][at];
    call->slot = slot;
    call->body[0] = 0;
    return call;
}
#endif

static bool unreserved(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
           c == '-' || c == '_' || c == '.' || c == '~';
}
static bool source_expand(char *out, const char *pattern, const SourceArg *args, bool header) {
    int at = 0;
    out[0] = 0;
    while (*pattern) {
        if (*pattern != '{') {
            at = nav_write(out, at, *pattern++);
            continue;
        }
        ++pattern;
        char field[CAP] = {0};
        int n = 0;
        while (*pattern && *pattern != '}') n = nav_write(field, n, *pattern++);
        const SourceArg *arg = args;
        while (arg->name && !equal(arg->name, field)) ++arg;
        if (!arg->name || !*pattern) { overflow = 1; return false; }
        ++pattern;
        for (const char *s = arg->value; *s; ++s) {
            // Header values use plain text. Never let an interpolated
            // control byte introduce another field on the wire.
            if (header && ((unsigned char)*s<32 || (unsigned char)*s==127)) return false;
            at = header || unreserved(*s) ? nav_write(out, at, *s) : nav_encode(out, at, *s);
        }
    }
    return true;
}
static void source_url(char *out, const char *pattern, const SourceArg *args) {
    source_expand(out,pattern,args,false);
}
// Decode a replacement away from the displayed document. The first
// successful refresh swaps the two documents in source_accept.
[[maybe_unused]] static bool source_refresh(Resource *r, bool refresh) {
#ifdef EX_HTTP_MEMBERS
    if (refresh && r->value) r->member=true;
#else
    (void)r;
#endif
    return refresh;
}
[[maybe_unused]] static void source_prepare(Resource *r, const char *pattern, const SourceArg *args,
                                            bool refresh) {
    source_url(r->desired, pattern, args);
    r->changed = refresh || !equal(r->desired, r->url);
}
[[maybe_unused]] static void publish_url(Resource *r,const char *url) {
    copy_text(r->desired,url);
    r->changed=true;
}
[[maybe_unused]] static bool source_same(const Resource *r) {
#ifdef EX_VISIT_READS
    if (r->visit!=r->next_visit) return false;
#endif
#ifdef EX_HTTP_READS
    if (r->post && !equal(r->post->body,r->post->staged)) return false;
#ifdef EX_HEADER_TEMPLATES
    if (r->post && r->post->headers.invalid!=r->post->staged_headers.invalid) return false;
    if (r->post) for (int j=0;j<EX_HEADER_TEMPLATES;++j)
        if (!equal(r->post->headers.value[j],r->post->staged_headers.value[j])) return false;
#endif
#endif
    return equal(r->url,r->desired);
}
[[maybe_unused]] static const Json *source_value(const Resource *r) {
    if (!r->value || r->value->kind==J_NULL) return NULL;
#ifdef EX_EVENT_STREAMS
    if (r->stream && source_same(r)) return r->value;
#endif
#ifdef EX_HTTP_MEMBERS
    if (r->member && source_same(r)) return r->value;
#endif
    return r->changed ? NULL : r->value;
}
[[maybe_unused]] static bool source_current(const Resource *r) {
    return !r->changed && !r->token && !r->failed && r->value;
}
// A gate closes before publication retires its outstanding token.
[[maybe_unused]] static bool source_pending(const Resource *r) {
    return r->changed ? *r->desired!=0 : r->token!=0;
}
// current() compares the displayed answer with the requested inputs.
// A failed refresh can still show the answer to those inputs.
[[maybe_unused]] static bool source_answer_current(const Resource *r) {
    return r->value && (!r->changed || source_same(r));
}
[[maybe_unused]] static bool source_failed(const Resource *r) { return !r->changed && r->failed; }

#ifdef EX_VISIT_READS
// Re-entering the same URL with push() owns a distinct GET. Keep the
// pending owner separate until the render commits successfully.
static void source_visit(Resource *r,int visit) {
    r->next_visit=visit;
    if (visit!=r->visit) r->changed=true;
}
#endif
// Publish intents only after all UI expressions complete successfully.
[[maybe_unused]] static void source_publish(Resource *r, int *sequence) {
    if (!r->changed) return;
    if (*sequence == 2147483647) *sequence = 0;
    r->token = *r->desired ? ++*sequence : 0;
#ifdef EX_LIVE_READS
    r->quiet=false;
#endif
    bool retain=false;
#ifdef EX_EVENT_STREAMS
    // Refresh retires the reader. The last accepted event remains current
    // for the same address even if the replacement connection ends empty.
    r->received=false;
    retain=r->stream;
#endif
#ifdef EX_HTTP_MEMBERS
    retain|=r->member;
#endif
    if (!retain || !source_same(r)) r->value=NULL;
#ifdef EX_VISIT_READS
    r->visit=r->next_visit;
#endif
    r->failed = r->changed = false;
    copy_text(r->url, r->desired);
#ifdef EX_HTTP_READS
    if (r->post) {
        int n=0;
        do r->post->body[n]=r->post->staged[n]; while (r->post->staged[n++]);
#ifdef EX_HEADER_TEMPLATES
        r->post->headers=r->post->staged_headers;
#endif
    }
#endif
}
#ifdef EX_HTTP_MEMBERS
// Keep the accepted value while a refresh is pending. Decode its replacement
// in one shared document and exchange storage only on successful publication.
static Document spare_response, *incoming=&spare_response;
static void source_accept(Resource *r) {
    if (!r->member || r->failed || !r->value) return;
    Document *prior=r->accepted ? r->accepted : &r->doc;
    r->accepted=incoming;
    incoming=prior;
}
typedef struct {
    Json value, rows[EX_ROWS];
    bool pending, current;
    int failed;
} SourceFamily;
[[maybe_unused]] static void source_family(SourceFamily *family, Resource *slots, const List *ids,
                          const char *pattern, const char *param, bool refresh) {
    static char urls[EX_ROWS][CAP];
    int order[EX_ROWS], n=ids->count;
    bool used[EX_ROWS]={0};
    if (n>EX_ROWS) {overflow=1;return;}
    // Claim survivors first so an insertion cannot displace a pending key.
    for (int i=0;i<n;++i) {
        source_url(urls[i],pattern,(SourceArg[]){{param,list_text(ids,i)},{0}});
        order[i]=-1;
        for (int j=0;j<EX_ROWS;++j) if (equal(slots[j].url,urls[i])) {
            used[j]=true;
            order[i]=j;
            break;
        }
    }
    for (int i=0;i<n;++i) if (order[i]<0) {
        for (int k=0;k<i;++k) if (equal(urls[k],urls[i])) {order[i]=order[k];break;}
        if (order[i]>=0) continue;
        int j=0;
        while (used[j]) ++j;
        used[j]=true;
        order[i]=j;
    }
    for (int j=0;j<EX_ROWS;++j) {
        Resource *r=&slots[j];
        r->member=true;
        if (!used[j]) source_prepare(r,"",NULL,false);
    }
    family->value=(Json){.kind=J_ARRAY,.count=n,.first=n?family->rows:NULL};
    family->failed=-1;
    family->pending=false;
    family->current=true;
    for (int i=0;i<n;++i) {
        int j=order[i];
        Resource *r=&slots[j];
        copy_text(r->desired,urls[i]);
        bool kept=equal(r->url,r->desired);
        r->changed=refresh || !kept;
        if (r->changed || r->token) family->pending=true;
        if (source_failed(r) && family->failed<0) family->failed=j;
        if (r->changed || r->token || r->failed || !r->value) family->current=false;
        Json *row=&family->rows[i];
        *row=kept && r->value ? *r->value : (Json){.kind=J_OBJECT};
        row->next=i+1<n ? row+1 : NULL;
    }
}
#endif
static Document *source_document(Resource *r) {
#ifdef EX_HTTP_MEMBERS
    if (r->member) return incoming;
#endif
    return &r->doc;
}
static const Json *source_decode(Document *doc, Source source, const char *bytes, int len) {
    const Json *v = json_read(doc, bytes, len);
    // A GraphQL response may have both partial data and a failed
    // operation. Inspect the envelope before following the data pointer.
    if (source.graphql && json_item(json_member(v,"errors"),0)) return NULL;
    const char *p = source.pointer;
    while (v && *p == '/') {
        char key[CAP] = {0};
        int n = 0;
        ++p;
        while (*p && *p != '/') {
            if (*p == '~' && (p[1] == '0' || p[1] == '1')) {
                key[n++] = p[1] == '0' ? '~' : '/';
                p += 2;
            } else key[n++] = *p++;
        }
        v = json_member(v, key);
    }
    if (!v || *p) return NULL;
    if (v->kind==J_NULL && source.optional) return v;
    if (!source.array) {
        bool matches=source.shape ? json_shape(v,source.shape) : v->kind==source.kind;
        return matches ? v : NULL;
    }
    if (v->kind != J_ARRAY) return NULL;
    if (!source.shape && v->count>EX_KEYED_ROWS) return NULL;
    for (const Json *item=v->first;item;item=item->next)
        if (source.shape ? !json_shape(item,source.shape) : item->kind!=source.kind) return NULL;
    return v;
}

[[maybe_unused]] static const Json *source_read(Resource *r, Source source, const char *bytes, int len) {
    return source_decode(source_document(r),source,bytes,len);
}
#include "parse-number.h"
[[maybe_unused]] static const Json *parse_numeric(const char *s) {
    static Json value;
    return parse_numeric_into(&value, s);
}
