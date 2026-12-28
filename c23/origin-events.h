#ifdef EX_ORIGIN
// A stored string can fit the value buffer while an expression like
// "open-${row.title}" overflows when the virtual row is first bound.
// Exercise the real template before publishing or committing new data.
// Even a single insertion can make a different row's index wider.
static bool origin_view_fits(const Json *rows) {
    RecordWindow *w=window_at(EX_ORIGIN_LIST);
    if (!w) return false;
    const Json *before=w->list;
    int selected=w->row;
    w->list=rows;
    card_at(w,-1);
    bool valid=true;
    for (int index=0;index<rows->count;++index) {
        if (!ex_list_bind(EX_ORIGIN_LIST,index)) { valid=false; break; }
    }
    w->list=before;
    card_at(w,-1);
    return ex_list_bind(EX_ORIGIN_LIST,selected) && valid;
}

int ex_origin_open(const char *bytes,int length,double epoch) {
#ifdef EX_ACCOUNT
    if (!*account_identity.subject) return 0;
#endif
    if (origin_opened || overflow) return 0;
    if (!(epoch>=0 && epoch<=9007199254740991.) || !origin_decode(&origin_images[0],bytes,length) ||
        !origin_view_fits(&origin_images[0].rows)) {
        origin_failed=true;
        render();
        return 0;
    }
    origin_rows=&origin_images[0].rows;
    origin_failed=false;
    origin_opened=true;
    origin_revision=1;
#ifdef EX_CLOCK
    model.epoch=epoch;
#endif
    render();
    return !overflow;
}

int ex_origin_pending(void) {
    return origin_opened && model.origin.count!=0;
}

// Resolve a transaction in statement order. Each touched key gets one
// replacement, so set() sees earlier writes to the same key and a late
// refusal can discard everything without undoing changes to live rows.
typedef struct {
    const char *id;
    bool present;
    Json fields[EX_ORIGIN_FIELDS], row;
} OriginEdit;
static OriginEdit *origin_find(OriginEdit *edits,int n,const char *id) {
    for (int i=0;i<n;++i) if (equal(edits[i].id,id)) return &edits[i];
    return NULL;
}

static bool origin_apply(OriginEdit *edits,int *n,const OriginChange *w,const char *fresh) {
    const char *id=w->key;
    if (w->op==ORIGIN_ADD) {
        if (!*id) id=fresh;
        if (!origin_id(id)) return false;
    }
    OriginEdit *edit=origin_find(edits,*n,id);
    if (!edit) {
        edit=&edits[(*n)++];
        edit->id=id;
        for (const Json *r=origin_rows->first;r;r=r->next) {
            if (!equal(origin_key(r),id)) continue;
            edit->present=true;
            for (int i=0;i<EX_ORIGIN_FIELDS;++i)
                edit->fields[i]=*json_member(r,origin_schema[i].name);
            break;
        }
    }
    if (w->op==ORIGIN_REMOVE) { edit->present=false; return true; }
    if (w->op==ORIGIN_ADD && edit->present) return false;
    if (w->op==ORIGIN_SET && !edit->present) return false;
    for (int i=0;i<EX_ORIGIN_FIELDS;++i) {
        const char *key=origin_schema[i].name;
        const OriginValue *v=&w->fields[i];
        Json *f=&edit->fields[i];
        if (equal(key,EX_ORIGIN_KEY)) *f=(Json){.kind=J_STRING,.key=key,.text=id};
        else if (v->present) *f=(Json){.kind=origin_schema[i].kind,.key=key,.text=v->text,.number=v->number};
        else if (w->op!=ORIGIN_SET) return false;
        f->next=NULL;
    }
    edit->row=provider_object(edit->fields,EX_ORIGIN_FIELDS);
    edit->present=true;
    return origin_record(&edit->row);
}

static char origin_bytes[EX_ORIGIN_BYTES];
const char *ex_origin_stage(const char *fresh_id) {
    char *bytes=origin_bytes;
    if (!ex_origin_pending() || overflow) return NULL;
    if (origin_staged) return bytes;
    OriginEdit edits[ORIGIN_BATCH]={0};
    int n=0;
    for (int j=0;j<model.origin.count;++j)
        if (!origin_apply(edits,&n,&model.origin.changes[j],fresh_id)) return NULL;
    JsonWriter out={.out=bytes,.cap=EX_ORIGIN_BYTES};
    json_raw(&out,"{\"version\":1,\"collection\":");
    json_quote(&out,EX_ORIGIN_NAME);
    json_raw(&out,",\"rows\":[");
    bool comma=false;
    for (const Json *row=origin_rows->first;row;row=row->next) {
        if (origin_find(edits,n,origin_key(row))) continue;
        if (comma) json_emit(&out,',');
        json_encode(&out,row,0);
        comma=true;
    }
    for (int j=0;j<n;++j) if (edits[j].present) {
        if (comma) json_emit(&out,',');
        json_encode(&out,&edits[j].row,0);
        comma=true;
    }
    json_raw(&out,"]}");
    if (overflow) { overflow=0; return NULL; }
    bytes[out.n]=0;
    // Validate the exact bytes the host will save, including the combined
    // extent of escaped strings and all existing rows.
    OriginImage *next=&origin_images[1-origin_current];
    if (!origin_decode(next,bytes,out.n) || !origin_view_fits(&next->rows)) return NULL;
    origin_staged=true;
    return bytes;
}

int ex_origin_finish(int success) {
    if (!ex_origin_pending() || (success && !origin_staged)) return 0;
    pending=model;
    for (int j=0;j<pending.origin.count;++j) {
        Result *receipt=&pending.origin.receipts[pending.origin.changes[j].slot-1];
        *receipt=(Result){.failed=!success};
        if (!success) copy_text(receipt->message,"The collection could not save this change.");
    }
    pending.origin.count=0;
    if (success) {
        origin_current=1-origin_current;
        origin_rows=&origin_images[origin_current].rows;
        origin_revision=origin_revision==2147483647 ? 1 : origin_revision+1;
    }
    origin_staged=false;
    return commit();
}
#endif
