// Values constructed in a Contract expression last until that site runs again.
// Calls serialize their arguments immediately, before control returns to the host.
#ifndef EX_OBJECT_FIELDS
#define EX_OBJECT_FIELDS 24
#endif
typedef struct {
    Json root, cells[EX_OBJECT_FIELDS];
} ObjectStorage;
[[maybe_unused]] static const Json empty_record = {.kind=J_OBJECT};
[[maybe_unused]] static const Json *build_object(ObjectStorage *o, const Json *fields, int count) {
    for (int i = 0; i < count; ++i)
        o->cells[i] = fields[i];
    o->root = provider_object(count ? o->cells : NULL, count);
    return &o->root;
}
[[maybe_unused]] static const Json *update_record(ObjectStorage *o,const Json *base,const Json *changes,int n) {
    int j=0;
    for(const Json *v=base?base->first:NULL;v;v=v->next) {
        if (j==EX_OBJECT_FIELDS){overflow=1;return NULL;}
        o->cells[j]=*v;
        for(int k=0;k<n;++k)if(equal(changes[k].key,v->key))o->cells[j]=changes[k];
        o->cells[j++].next=NULL;
    }
    o->root=provider_object(j?o->cells:NULL,j);
    return &o->root;
}
static const Json *record_cells(Json *root, Json *cells, const Json **items, int n) {
    for (int i=0;i<n;++i) {
        if (!items[i]) { overflow=1; return NULL; }
        cells[i]=*items[i];
        cells[i].next=i+1<n ? cells+i+1 : NULL;
    }
    *root=(Json){.kind=J_ARRAY,.first=n ? cells : NULL,.count=n};
    return root;
}
[[maybe_unused]] static const Json *record_list(ObjectStorage *o, const Json **items, int n) {
    if (n>(int)(sizeof o->cells/sizeof *o->cells)) { overflow=1; return NULL; }
    return record_cells(&o->root,o->cells,items,n);
}
[[maybe_unused]] static Json nested_object(const char *key, const Json *record) {
    Json obj = record ? *record : (Json){0};
    obj.key = key;
    obj.next = NULL;
    return obj;
}
[[maybe_unused]] static Json string_cells(const char *key, Json *cells, int capacity, const List *list) {
    int n = list ? list->count : 0;
    if (n<0 || n>capacity) {
        overflow=1;
        return (Json){0};
    }
    for (int i = 0; i < n; ++i) {
        cells[i] = (Json){.kind = J_STRING, .text = list_text(list,i), .next = i + 1 < n ? cells+i+1 : NULL};
    }
    return (Json){.kind = J_ARRAY, .key = key, .first = n ? cells : NULL, .count = n};
}
[[maybe_unused]] static Json strings_field(const char *key, ObjectStorage *o, const List *list) {
    return string_cells(key, o->cells, sizeof o->cells/sizeof *o->cells, list);
}
static int append_text(char *out, int capacity, int n, const char *text) {
    while (*text && n < capacity - 1)
        out[n++] = *text++;
    if (*text) {
        while (n > 0 && ((unsigned char)*text & 0xc0) == 0x80) {
            --text;
            --n;
        }
        overflow = 1;
    }
    out[n] = 0;
    return n;
}
[[maybe_unused]] static const char *join_strings(char *out, const List *list, const char *sep) {
    int n = 0;
    for (int i = 0; i < list->count; ++i) {
        if (i) n = append_text(out, CAP, n, sep);
        n = append_text(out, CAP, n, list_text(list,i));
    }
    out[n] = 0;
    return out;
}

typedef struct {
    char *out;
    int n, cap;
#ifdef EX_HTTP_PAYLOAD
    bool canonical;
#endif
} JsonWriter;
static void json_emit(JsonWriter *w, char c) {
    if (w->n >= w->cap - 1) {
        overflow = 1;
        return;
    }
    w->out[w->n++] = c;
}
static void json_raw(JsonWriter *w, const char *s) {
    while (*s)
        json_emit(w, *s++);
}
static void json_quote(JsonWriter *w, const char *s) {
    static const char hex[] = "0123456789abcdef";
    json_emit(w, '"');
    for (; *s; ++s) {
        unsigned char c = *s;
#ifdef EX_HTTP_PAYLOAD
        if (w->canonical && c>=8 && c<=13 && c!=11) {
            json_emit(w,'\\');
            json_emit(w,"btn fr"[c-8]);
            continue;
        }
#endif
        if (c < 32) {
            json_raw(w, "\\u00");
            json_emit(w, hex[c >> 4]);
            json_emit(w, hex[c & 15]);
        } else {
            if (c == '"' || c == '\\') json_emit(w, '\\');
            json_emit(w, c);
        }
    }
    json_emit(w, '"');
}
// Structured HTTP bodies order record keys lexically, recursively, without
// rearranging the expression's shared records or sorting any arrays.
static const Json *json_next(const JsonWriter *w,const Json *container,const Json *previous) {
#ifdef EX_HTTP_PAYLOAD
    if(w->canonical && container->kind==J_OBJECT) {
        const Json *best=NULL;
        for(const Json *v=container->first;v;v=v->next) {
            if (previous && compare(v->key,previous->key)<=0) continue;
            if (!best || compare(v->key,best->key)<0) best=v;
        }
        return best;
    }
#else
    (void)w;
#endif
    return previous ? previous->next : container->first;
}
static void json_encode(JsonWriter *w, const Json *value, int depth) {
    if (depth > JSON_DEPTH) {
        overflow = 1;
        return;
    }
    char buf[32];
    switch (value ? value->kind : J_NULL) {
#ifdef EX_PERSIST_ID
    // save_rows copies a validated persisted record to the model. Print
    // its IDs here, while the serializer already owns temporary storage.
    case EX_PERSIST_ID:
        json_quote(w, decimal(buf, value->number));
        break;
#endif
    case J_STRING:
        json_quote(w, value->text);
        break;
    case J_NUMBER:
        json_raw(w, decimal(buf, value->number));
        break;
    case J_BOOL:
        json_raw(w, value->number ? "true" : "false");
        break;
    case J_OBJECT:
    case J_ARRAY: {
        bool record = value->kind == J_OBJECT;
        json_emit(w, record ? '{' : '[');
        const Json *first=json_next(w,value,NULL);
        for (const Json *v=first;v;v=json_next(w,value,v)) {
            if (v!=first) json_emit(w, ',');
            if (record) {
                json_quote(w, v->key);
                json_emit(w, ':');
            }
            json_encode(w, v, depth + 1);
            if (overflow) return;
        }
        json_emit(w, record ? '}' : ']');
        break;
    }
    default:
        json_raw(w, "null");
    }
}
static const char *encoded(char *dst, int capacity, const Json *v) {
    JsonWriter w = {.out = dst, .cap = capacity};
    json_encode(&w, v, 0);
    dst[w.n] = 0;
    return dst;
}

typedef struct {
    const char *name;
    int mutation;
    Document doc, *active;
    const Json *value;
} Service;
typedef struct {
    int token;
    bool started, failed;
    char args[4096];
} ServiceCall;
static int service_sequence;
static int next_service(void) {
    if (service_sequence == 2147483647) service_sequence = 0;
    return ++service_sequence;
}
[[maybe_unused]] static void service_init(Service *s, const char *name, int mutation) {
    s->name = name;
    s->mutation = mutation;
    if (!s->active) s->active = &s->doc;
    s->value = NULL;
}
[[maybe_unused]] static void service_start(ServiceCall *call, const Json *params) {
    encoded(call->args, sizeof call->args, params);
    call->started=true;
    call->failed=false;
    call->token = next_service();
}
[[maybe_unused]] static const Json *service_value(Service *s) {
    if (s->value) return s->value;
    if (!equal(s->name, "contactsStatus") && !equal(s->name, "calendarStatus")) return NULL;
    static Json fields[] = {{.key = "state", .kind = J_STRING, .text = "unknown"},
                            {.key = "access", .kind = J_STRING, .text = "unknown"}};
    static Json status;
    status = provider_object(fields, 2);
    return &status;
}
