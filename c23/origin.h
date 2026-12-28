// A single device collection owns two immutable row images. Parsing or
// staging a replacement never borrows data from a bound widget or edits
// the currently published rows. Both the row and byte limits are checked.
#ifdef EX_ORIGIN
enum { ORIGIN_LIMIT=512 };
typedef struct {
    char bytes[EX_ORIGIN_BYTES];
    Json values[4+4*ORIGIN_LIMIT], rows;
} OriginImage;
typedef struct {
    int slot;
    bool add;
    char key[CAP], label[CAP];
    double order;
    Result receipts[EX_ORIGIN_RECEIPTS];
} OriginWrite;
static OriginImage origin_images[2];
static const Json *origin_rows;
static int origin_revision, origin_current;
static bool origin_opened, origin_failed, origin_staged;

static void origin_reset(void) {
    origin_rows=NULL;
    origin_current=origin_revision=0;
    origin_opened=origin_failed=origin_staged=false;
}

[[maybe_unused]] static void origin_write(OriginWrite *w,int slot,const char *key,
                                           const char *label,double order) {
    if (!origin_opened || w->slot || !(order>=-9007199254740991. && order<=9007199254740991.)) {
        overflow=1;
        return;
    }
    w->slot=slot;
    w->add=!key;
    copy_text(w->key,key?key:"");
    copy_text(w->label,label);
    w->order=order;
    w->receipts[slot-1]=(Result){.pending=1};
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

static bool origin_decode(OriginImage *image,const char *bytes,int length) {
    image->rows=(Json){.kind=J_ARRAY};
    if (!bytes) return !length;
    const Json *doc=json_read_into(image->bytes,EX_ORIGIN_BYTES,image->values,
                                  4+4*ORIGIN_LIMIT,bytes,length);
    const Json *version=json_member(doc,"version"), *rows=json_member(doc,"rows");
    if (!doc || doc->count!=3 || !version || version->kind!=J_NUMBER || version->number!=1 ||
        !equal(json_text(json_member(doc,"collection")),EX_ORIGIN_NAME) ||
        !rows || rows->kind!=J_ARRAY || rows->count>ORIGIN_LIMIT) return false;
    for (Json *row=rows->first,*next;row;row=next) {
        next=row->next;
        const char *key=origin_key(row);
        const Json *label=json_member(row,EX_ORIGIN_LABEL), *sort=json_member(row,EX_ORIGIN_ORDER);
        if (row->kind!=J_OBJECT || row->count!=3 || !origin_id(key) ||
            !label || label->kind!=J_STRING || !sort || sort->kind!=J_NUMBER ||
            !(sort->number>=-9007199254740991. && sort->number<=9007199254740991.)) return false;
        int n=0;
        while (n<CAP && label->text[n]) ++n;
        if (n==CAP) return false;
        // Keep insertion order deterministic for equal sort values. Reject
        // repeated keys even if their order values are different.
        Json **at=&image->rows.first;
        for (Json *prior=*at;prior;prior=prior->next) {
            int cmp=compare(origin_key(prior),key);
            if (!cmp) return false;
            double order=json_num(json_member(prior,EX_ORIGIN_ORDER));
            if (order==sort->number ? cmp<0 : EX_ORIGIN_DESC ? order>sort->number : order<sort->number)
                at=&prior->next;
        }
        row->next=*at;
        *at=row;
        ++image->rows.count;
    }
    return true;
}
#endif
