// Parse each proposed durable state into a separate image, so a refused
// change cannot invalidate any pointer borrowed by a visible row.
#ifdef EX_ORIGIN
enum { ORIGIN_LIMIT=512, ORIGIN_VALUES=4+(1+EX_ORIGIN_FIELDS)*ORIGIN_LIMIT };
typedef struct {
    char bytes[EX_ORIGIN_BYTES];
    Json values[ORIGIN_VALUES], rows;
} OriginImage;
static const struct { const char *name; int kind; } origin_schema[]=EX_ORIGIN_SCHEMA;
enum OriginOp { ORIGIN_ADD, ORIGIN_PUT, ORIGIN_SET, ORIGIN_REMOVE };
typedef struct {
    bool present;
    char text[CAP];
    double number;
} OriginValue;
typedef struct {
    int slot;
    enum OriginOp op;
    char key[CAP];
    OriginValue fields[EX_ORIGIN_FIELDS];
} OriginChange;
enum { ORIGIN_BATCH=8 };
typedef struct {
    int count;
    OriginChange changes[ORIGIN_BATCH];
    Result receipts[EX_ORIGIN_RECEIPTS];
} OriginWrite;
static bool (*origin_generate)(char[33]);
void ex_origin_generator(bool (*fresh)(char[33])) { origin_generate=fresh; }
static OriginImage origin_images[2];
static const Json *origin_rows;
static int origin_revision, origin_current;
static bool origin_opened, origin_failed, origin_staged;

static void origin_reset(void) {
    origin_generate=NULL;
    origin_rows=NULL;
    origin_current=origin_revision=0;
    origin_opened=origin_failed=origin_staged=false;
}

// Expressions can borrow from the current list binding or edit buffers.
// Copy scalar values into the action snapshot before the host recycles them.
static bool origin_id(const char *key);
[[maybe_unused]] static const char *origin_write(OriginWrite *batch,int busy,int slot,enum OriginOp op,
                                                  const char *key,const Json *fields,int count) {
    if (!origin_opened || busy || batch->count>=ORIGIN_BATCH) { overflow=1; return ""; }
    OriginChange *w=&batch->changes[batch->count++];
    w->slot=slot;
    w->op=op;
    copy_text(w->key,key?key:"");
    if (op==ORIGIN_ADD && origin_generate && (!origin_generate(w->key) || !origin_id(w->key))) {
        overflow=1;
        return "";
    }
    for (int i=0;i<EX_ORIGIN_FIELDS;++i) {
        OriginValue *v=&w->fields[i];
        v->present=false;
        for (int j=0;j<count;++j) {
            if (!equal(origin_schema[i].name,fields[j].key)) continue;
            v->present=true;
            if (fields[j].kind==J_STRING) copy_text(v->text,fields[j].text);
            else v->number=fields[j].number;
        }
    }
    batch->receipts[slot-1]=(Result){.pending=1};
    return w->key;
}

static bool origin_id(const char *key) {
    if (!key) return false;
    for (int i=0;i<32;++i)
        if (!(key[i]>='a' && key[i]<='f') && !(key[i]>='0' && key[i]<='9')) return false;
    return !key[32];
}
static const char *origin_key(const Json *row) {
    return json_text(json_member(row,EX_ORIGIN_KEY));
}

// The store orders text by encoded UTF-8 bytes. Contract comparisons
// outside a store use UTF-16 code units, which can differ for emoji.
static int origin_compare(const char *a,const char *b) {
    while (*a && *a==*b) { ++a; ++b; }
    return (unsigned char)*a-(unsigned char)*b;
}

static int origin_length(const char *s) {
    int n=0;
    while (n<CAP && s[n]) ++n;
    return n;
}

static bool origin_record(const Json *row) {
    if (row->kind!=J_OBJECT || row->count!=EX_ORIGIN_FIELDS) return false;
    for (int i=0;i<EX_ORIGIN_FIELDS;++i) {
        const Json *v=json_member(row,origin_schema[i].name);
        if (!v || v->kind!=origin_schema[i].kind) return false;
        if (v->kind==J_STRING && origin_length(v->text)==CAP) return false;
    }
    // store/collection-api/src/descriptor.rs: 19 bytes of prefix, two
    // tags, then the order and primary key. Each string ends in two
    // zero bytes. JSON input here cannot contain embedded NULs.
    const Json *sort=json_member(row,EX_ORIGIN_ORDER);
    int order_bytes=sort->kind==J_STRING ? origin_length(sort->text)+2 : 8;
    return 19+2+order_bytes+origin_length(origin_key(row))+2<=1024;
}

static bool origin_decode(OriginImage *image,const char *bytes,int length) {
    image->rows=(Json){.kind=J_ARRAY};
    if (!bytes) return !length;
    const Json *doc=json_read_into(image->bytes,EX_ORIGIN_BYTES,image->values,ORIGIN_VALUES,bytes,length);
    const Json *version=json_member(doc,"version"), *rows=json_member(doc,"rows");
    if (!doc || doc->count!=3 || !version || version->kind!=J_NUMBER || version->number!=1 ||
        !equal(json_text(json_member(doc,"collection")),EX_ORIGIN_NAME) ||
        !rows || rows->kind!=J_ARRAY || rows->count>ORIGIN_LIMIT) return false;
    for (Json *row=rows->first,*next;row;row=next) {
        next=row->next;
        if (!origin_record(row)) return false;
        const char *key=origin_key(row);
        const Json *sort=json_member(row,EX_ORIGIN_ORDER);
        // Reject duplicate keys even if the corresponding sort fields differ.
        Json **at=&image->rows.first;
        for (Json *prior=*at;prior;prior=prior->next) {
            int cmp=origin_compare(origin_key(prior),key);
            if (!cmp) return false;
            const Json *prev=json_member(prior,EX_ORIGIN_ORDER);
            int by=sort->kind==J_STRING ? origin_compare(prev->text,sort->text) :
                   (prev->number>sort->number)-(prev->number<sort->number);
            if (!by ? cmp<0 : EX_ORIGIN_DESC ? by>0 : by<0) at=&prior->next;
        }
        row->next=*at;
        *at=row;
        ++image->rows.count;
    }
    return true;
}
#endif
