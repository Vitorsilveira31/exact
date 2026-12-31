// The table selection, revision log and controls belong to the Contract.
// Calculate and sort are asynchronous calls to the original apps/sheet/app.ts.
#ifdef EX_SHEET
enum { SHEET_ROWS=4096, SHEET_COLS=26, SHEET_CELLS=6144 };
static DeviceEvent shortcut_event;
static int sheet_revision,sheet_sequence;
typedef struct {
    int token,failed;
    const Json *value;
    char *args;
} SheetRequest;
static SheetRequest sheet_requests[3];
// Each edit log has at most 128 edits and 65,536 text units. Requests
// additionally include the input (64 KiB) and up to one boundary row.
static char sheet_args[1<<20];
typedef struct { char bytes[524288];Json values[1024]; } SheetSmall;
static const Json *sheet_read(SheetSmall *d,const char *data,int length) {
    return json_read_into(d->bytes,sizeof d->bytes,d->values,1024,data,length);
}
[[maybe_unused]] static const Json *sheet_save(SheetSmall storage[2],const Json *current,const Json *next) {
    if(!next)return NULL;
    SheetSmall *dest=&storage[current==storage[0].values];
    JsonWriter w={.out=dest->bytes,.cap=sizeof dest->bytes};
    json_encode(&w,next,0);
    if(overflow)return NULL;
    const Json *result=sheet_read(dest,dest->bytes,w.n);
    if(!result)overflow=1;
    return result;
}
static void sheet_refresh(int slot) {
    sheet_requests[slot].args[0]=0;
    sheet_requests[slot].token=0;
    sheet_requests[slot].failed=0;
}
static void sheet_init(void) {
    static char input[3],calc[sizeof sheet_args],order[sizeof sheet_args];
    sheet_requests[0].args=input;
    sheet_requests[1].args=calc;
    sheet_requests[2].args=order;
    for(int i=0;i<3;++i) {
        sheet_refresh(i);
        sheet_requests[i].value=NULL;
    }
}
[[maybe_unused]] static int sheet_pending(int i) {return sheet_requests[i].token!=0;}
[[maybe_unused]] static int sheet_failed(int i) {return sheet_requests[i].failed;}
static const Json *sheet_source(int slot,int active,const char *args) {
    SheetRequest *r=&sheet_requests[slot];
    if(!active) {
        sheet_refresh(slot);
        return r->value=NULL;
    }
    if(!overflow && !equal(args,r->args)) {
        for(int j=0;(r->args[j]=args[j]);++j) {}
        sheet_sequence=sheet_sequence==2147483647?1:sheet_sequence+1;
        r->token=sheet_sequence;
        r->failed=0;
    }
    return r->value;
}
[[maybe_unused]] static const char *sheet_calculation(const char *text,const Json *edits,int csv,
                                     const Json *boundary,double replay) {
    // Empty array state may have no storage until its first write.
    if (!edits) edits=&empty_records;
    if (!boundary) boundary=&empty_records;
    Json params[]={{.kind=J_STRING,.text=text},nested_object(NULL,edits),
                   {.kind=J_BOOL,.number=csv},nested_object(NULL,boundary),
                   {.kind=J_NUMBER,.number=replay}};
    for(int i=0;i<4;++i)params[i].next=&params[i+1];
    return encoded(sheet_args,sizeof sheet_args,&(Json){.kind=J_ARRAY,.count=5,.first=params});
}
[[maybe_unused]] static const char *sheet_order(const Json *rows,const char *(*key)(const Json *,int)) {
    JsonWriter w={.out=sheet_args,.cap=sizeof sheet_args};
    int index=0;
    json_raw(&w,"[[");
    for(const Json *row=rows?rows->first:NULL;row && !overflow;row=row->next,++index) {
        if(index)json_emit(&w,',');
        json_quote(&w,key(row,index));
    }
    json_raw(&w,"]]");
    sheet_args[w.n]=0;
    return sheet_args;
}
[[maybe_unused]] static const Json *sheet_cell(const Json *rows,int r,int c) {
    return json_at(json_member(json_at(rows,r),"cells"),c);
}
[[maybe_unused]] static const char *sheet_display(const Json *cell) {
    const char *v=json_text(json_member(cell,"result"));
    return *v?v:json_text(json_member(cell,"source"));
}
#endif
