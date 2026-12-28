#ifdef EX_ORIGIN
// A stored string can fit the value buffer while an expression like
// "open-${row.title}" overflows when the virtual row is first bound.
// Exercise the real template before publishing or committing new data.
static bool origin_view_fits(const Json *rows,const char *id) {
#if defined(EX_LISTS) && EX_ORIGIN_LIST >= 0
    RecordWindow *w=window_at(EX_ORIGIN_LIST);
    if (!w) return false;
    const Json *before=w->list;
    int selected=w->row;
    w->list=rows;
    card_at(w,-1);
    int index=0;
    bool valid=true;
    for (const Json *r=rows->first;r;r=r->next,++index) {
        if (id && !equal(id,origin_key(r))) continue;
        if (!ex_list_bind(EX_ORIGIN_LIST,index)) { valid=false; break; }
    }
    w->list=before;
    card_at(w,-1);
    return ex_list_bind(EX_ORIGIN_LIST,selected) && valid;
#else
    (void)rows; (void)id;
    return true;
#endif
}

int ex_origin_open(const char *bytes,int length,double epoch) {
    if (origin_opened || overflow) return 0;
    if (!(epoch>=0 && epoch<=9007199254740991.) || !origin_decode(&origin_images[0],bytes,length) ||
        !origin_view_fits(&origin_images[0].rows,NULL)) {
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
    return origin_opened && model.origin.slot!=0;
}

const char *ex_origin_stage(const char *fresh_id) {
    static char bytes[EX_ORIGIN_BYTES];
    if (!ex_origin_pending() || overflow) return NULL;
    if (origin_staged) return bytes;
    OriginWrite *w=&model.origin;
    const char *id=w->add ? fresh_id : w->key;
    if (!origin_id(id)) return NULL;
    JsonWriter out={.out=bytes,.cap=EX_ORIGIN_BYTES};
    json_raw(&out,"{\"version\":1,\"collection\":");
    json_quote(&out,EX_ORIGIN_NAME);
    json_raw(&out,",\"rows\":[");
    bool comma=false;
    for (const Json *row=origin_rows->first;row;row=row->next) {
        if (equal(origin_key(row),id)) {
            if (w->add) return NULL;
            continue;
        }
        if (comma) json_emit(&out,',');
        json_encode(&out,row,0);
        comma=true;
    }
    if (comma) json_emit(&out,',');
    Json fields[]={
        {.kind=J_STRING,.key=EX_ORIGIN_KEY,.text=id},
        {.kind=J_STRING,.key=EX_ORIGIN_LABEL,.text=w->label},
        {.kind=J_NUMBER,.key=EX_ORIGIN_ORDER,.number=w->order}
    };
    Json replacement=provider_object(fields,3);
    json_encode(&out,&replacement,0);
    json_raw(&out,"]}");
    if (overflow) { overflow=0; return NULL; }
    bytes[out.n]=0;
    // Validate the exact bytes the host will save, including the combined
    // extent of escaped strings and all existing rows.
    OriginImage *next=&origin_images[1-origin_current];
    if (!origin_decode(next,bytes,out.n) || !origin_view_fits(&next->rows,id)) return NULL;
    origin_staged=true;
    return bytes;
}

int ex_origin_finish(int success) {
    if (!ex_origin_pending() || (success && !origin_staged)) return 0;
    pending=model;
    Result *receipt=&pending.origin.receipts[pending.origin.slot-1];
    pending.origin.slot=0;
    *receipt=(Result){.failed=!success};
    if (!success) copy_text(receipt->message,"The collection could not save this change.");
    else {
        origin_current=1-origin_current;
        origin_rows=&origin_images[origin_current].rows;
        origin_revision=origin_revision==2147483647 ? 1 : origin_revision+1;
    }
    origin_staged=false;
    return commit();
}
#endif
