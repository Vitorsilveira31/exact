// The host holds an exclusive lock from read to atomic persistence. Only
// publish the new Count after it confirms the write. No platform reimplements
// the tally operation or reorders the summary.
#ifdef EX_STOCK
enum { STOCK_ROWS=256 };
typedef struct {
    const char *code;
    int quantity;
} ProductCount;
static int stock_token;
static char stock_reply[JSON_BYTES],stock_store[JSON_BYTES];

static bool valid_code(const char *code) {
    int n=0;
    while(code[n]) {
        char c=code[n++];
        if(n>48 || !((c>='A' && c<='Z') || (c>='a' && c<='z') || (c>='0' && c<='9') ||
                     c=='_' || c=='-' || c=='.'))return false;
    }
    return n>0;
}
static bool insert_count(ProductCount *items,int *size,const char *code,int quantity) {
    if (*size==STOCK_ROWS || !valid_code(code)) return false;
    int j=*size;
    while (j>0 && compare(items[j-1].code,code)>0) {
        items[j]=items[j-1];
        --j;
    }
    if (j && equal(items[j-1].code,code))return false;
    items[j]=(ProductCount){code,quantity};
    ++*size;
    return true;
}
const char *ex_stock_update(int i,int token,const char *bytes,int length) {
    static Document doc,params;
    static ProductCount items[STOCK_ROWS];
    static char summary[CAP];
    if(token<=0 || ex_service_token(i)!=token || !equal(ex_service_name(i),"tally")) return "";
    stock_token=0;
    const char *args=ex_service_args(i);
    int n=0;
    while(args[n])++n;
    const Json *request=json_read(&params,args,n);
    const char *code=json_text(json_member(request,"code"));
    const char *op=json_text(json_member(request,"change"));
    bool listing=equal(op,"list");
    if(!listing && (!valid_code(code) || (!equal(op,"add") && !equal(op,"remove"))))return "";
    const Json *saved=json_read(&doc,bytes,length);
    if(!saved || saved->kind!=J_ARRAY || saved->count>STOCK_ROWS)return "";
    int size=0;
    for (const Json *row=saved->first;row;row=row->next) {
        if(row->kind!=J_ARRAY || row->count!=2) return "";
        const Json *label=row->first, *quantity=label->next;
        if(label->kind!=J_STRING || quantity->kind!=J_NUMBER || quantity->number<1 ||
           quantity->number>2147483647 || quantity->number!=(int)quantity->number ||
           !insert_count(items,&size,label->text,(int)quantity->number))return "";
    }
    int current=0;
    if(!listing) {
        int row=0;
        while(row<size && !equal(code,items[row].code))++row;
        if(equal(op,"add")){
            if (row==size) {
                if(!insert_count(items,&size,code,1))return "";
                current=1;
            }else{
                if(items[row].quantity==2147483647) return "";
                current=++items[row].quantity;
            }
        } else if(row<size) current=--items[row].quantity;
    }
    JsonWriter w={.out=stock_store,.cap=sizeof stock_store};
    json_emit(&w,'[');
    int at=0,total=0;
    summary[0]=0;
    char number[24];
    for(int j=0;j<size;++j) {
        ProductCount item=items[j];
        if(!item.quantity)continue;
        if(item.quantity>2147483647-total) return "";
        total+=item.quantity;
        if(at) {
            at=append_text(summary,CAP,at,"\n");
            json_emit(&w,',');
        }
        integer_text(number,item.quantity);
        at=append_text(summary,CAP,at,item.code);
        at=append_text(summary,CAP,at,"  ·  ");
        at=append_text(summary,CAP,at,number);
        json_emit(&w,'[');
        json_quote(&w,item.code);
        json_emit(&w,',');
        json_raw(&w,number);
        json_emit(&w,']');
    }
    json_emit(&w,']');
    stock_store[w.n]=0;
    w=(JsonWriter){.out=stock_reply,.cap=sizeof stock_reply};
    json_raw(&w,"{\"code\":");
    json_quote(&w,listing?"":code);
    json_raw(&w,",\"quantity\":");
    json_quote(&w,integer_text(number,current));
    json_raw(&w,",\"total\":");
    json_quote(&w,integer_text(number,total));
    json_raw(&w,",\"summary\":");
    json_quote(&w,summary);
    json_emit(&w,'}');
    stock_reply[w.n]=0;
    if(overflow) { overflow=0;return ""; }
    stock_token=token;
    return stock_store;
}
int ex_stock_commit(int i,int token,int saved) {
    if(token<=0 || ex_service_token(i)!=token || !equal(ex_service_name(i),"tally"))return 0;
    int n=0;
    if(saved && stock_token==token) while(stock_reply[n])++n;
    stock_token=0;
    return ex_service_reply(i,token,stock_reply,n);
}
#else
const char *ex_stock_update(int i,int token,const char *bytes,int length) {
    (void)i;(void)token;(void)bytes;(void)length;
    return "";
}
int ex_stock_commit(int i,int token,int saved) {
    (void)i;(void)token;(void)saved;
    return 0;
}
#endif
