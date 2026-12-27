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
static const Json *sheet_save(SheetSmall storage[2],const Json *current,const Json *next) {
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
static int sheet_pending(int i) {return sheet_requests[i].token!=0;}
static int sheet_failed(int i) {return sheet_requests[i].failed;}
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
static const char *sheet_calculation(const char *text,const Json *edits,int csv,
                                     const Json *boundary,double replay) {
    Json params[]={{.kind=J_STRING,.text=text},nested_object(NULL,edits),
                   {.kind=J_BOOL,.number=csv},nested_object(NULL,boundary),
                   {.kind=J_NUMBER,.number=replay}};
    for(int i=0;i<4;++i)params[i].next=&params[i+1];
    return encoded(sheet_args,sizeof sheet_args,&(Json){.kind=J_ARRAY,.count=5,.first=params});
}
static const char *sheet_order(const Json *rows,int first,int last,int col) {
    JsonWriter w={.out=sheet_args,.cap=sizeof sheet_args};
    int index=0;
    json_raw(&w,"[[");
    for(const Json *row=rows?rows->first:NULL;row && index<last;row=row->next,++index) {
        if(index<first)continue;
        if(index!=first)json_emit(&w,',');
        json_quote(&w,json_text(json_member(json_item(json_member(row,"cells"),col),"source")));
    }
    json_raw(&w,"]]");
    sheet_args[w.n]=0;
    return sheet_args;
}
static const Json *sheet_cell(const Json *rows,int r,int c) {
    return json_at(json_member(json_at(rows,r),"cells"),c);
}
static const char *sheet_display(const Json *cell) {
    const char *v=json_text(json_member(cell,"result"));
    return *v?v:json_text(json_member(cell,"source"));
}
static const char *sheet_upper(char *out,const char *s) {
    copy_text(out,s);
    for(int i=0;out[i];++i)if(out[i]>='a' && out[i]<='z')out[i]-=32;
    return out;
}
static int sheet_jump(Numbers flags,int start,int dir) {
    int end=dir>0?flags.count-1:0, next=start+dir;
    bool within=start>=0 && start<flags.count && next>=0 && next<flags.count &&
        flags.items[start] && flags.items[next];
    for(int j=next;j>=0 && j<flags.count;j+=dir)
        if(!!flags.items[j]!=within)return within?j-dir:j;
    return end;
}
static Numbers sheet_find(const Json *rows,int stride,int formulas,const char *term) {
    Numbers found={0};
    static char lower[CAP];
    for(const Json *row=rows?rows->first:NULL;row;row=row->next) {
        const Json *cells=json_member(row,"cells");
        int i=0;
        for(const Json *c=cells?cells->first:NULL;c;c=c->next,++i) {
            const char *value=formulas?json_text(json_member(c,"source")):sheet_display(c);
            if(search(lower_text(lower,value),term,0)) {
                if(found.count==SHEET_CELLS){overflow=1;return found;}
                found.items[found.count++]=json_num(json_member(row,"index"))*stride+i;
            }
        }
    }
    return found;
}
static const char *sheet_short(char *s,double x) {
    double scaled=x*10000;
    if (scaled>=-9e18 && scaled<=9e18) {
        double rounded=(long long)(scaled+(scaled<0?-.5:.5))/10000.;
        if(rounded!=0)x=rounded;
    }
    return decimal(s,x);
}
static const char *sheet_summary(char *out,const Json *rows,int left,int right) {
    int n=0,errors=0,numbers=0;
    bool limited=false;
    double total=0;
    for(const Json *row=rows?rows->first:NULL;row;row=row->next) {
        const Json *cells=json_member(row,"cells");
        int i=0;
        for(const Json *c=cells?cells->first:NULL;c && i<=right;c=c->next,++i) {
            if(i<left)continue;
            ++n;
            if(json_num(json_member(c,"issue")))++errors;
            if(!json_num(json_member(c,"numeric")))continue;
            const Json *value=parse_numeric(sheet_display(c));
            if(!value)limited=true;
            else {total+=json_num(value);++numbers;}
        }
    }
    char value[48];
    int at=0;
    limited=limited || !(total>=-2147483648. && total<=2147483647.);
    if(errors || !numbers || limited) {
        at=append_text(out,CAP,at,integer_text(value,n));
        at=append_text(out,CAP,at," cells selected");
        if(errors) {
            at=append_text(out,CAP,at," · ");
            at=append_text(out,CAP,at,integer_text(value,errors));
            append_text(out,CAP,at,errors==1?" error":" errors");
        } else if(limited)append_text(out,CAP,at," · Sum out of range");
    } else {
        at=append_text(out,CAP,at,"Sum ");
        at=append_text(out,CAP,at,sheet_short(value,total));
        at=append_text(out,CAP,at," · Avg ");
        at=append_text(out,CAP,at,sheet_short(value,total/numbers));
        at=append_text(out,CAP,at," · ");
        at=append_text(out,CAP,at,integer_text(value,numbers));
        append_text(out,CAP,at,numbers==1?" number":" numbers");
    }
    return out;
}
#endif
