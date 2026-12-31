// App resources that have no declared request or built-in service are
// supplied by the Android application. Keep the declared reply schema.
static int worker_read_slot[MAX_PROVIDERS];
static bool worker_sends;

static bool android_worker(void) {
    return target && eq(target,"android");
}

static char *worker_shape(Type t) {
    Type base=t&~(ARRAY|OPTIONAL);
    bool array=(t&ARRAY) || text_list(base) || base==NUMBERS || base==BOOLS;
    if (text_list(base)) base=list_item(base);
    if (base==NUMBERS || numeric_id(base)) base=NUMBER;
    if (base==BOOLS) base=BOOL;
    bool record=base>=RECORD && (int)base<RECORD+shape_count;
    const char *kind=stored_text(base) ? "J_STRING" : base==NUMBER ? "J_NUMBER" :
                     base==BOOL ? "J_BOOL" : record ? "J_OBJECT" : NULL;
    if (!kind) fail("unsupported worker result");
    return format("(Source){\"\",%s,%d,%s,%d,0}",record ? format("shape%d",base-RECORD) : "NULL",
                  array,kind,!!(t&OPTIONAL));
}

static char *worker_arg(Expr a) {
    Type t=a.type;
    if (t==NUMBER || t==BOOL)
        return format("{.kind=%s,.number=%s},",t==NUMBER ? "J_NUMBER" : "J_BOOL",a.code);
    if (numeric_id(t) && !(t&OPTIONAL)) return format("id_number_field(NULL,%s),",a.code);
    if (stored_text(t)) return format("{.kind=J_STRING,.text=%s},",a.code);
    if (text_list(t) || t==NUMBERS || t==BOOLS) {
        if (builder_count==256) fail("too many array expressions");
        int site=builder_count++;
        if (numeric_id_list(t)) return format("id_number_list(NULL,&objects[%d],%s),",site,a.code);
        if (text_list(t)) return format("strings_field(NULL,&objects[%d],%s),",site,a.code);
        return format("numbers_field(NULL,&objects[%d],%s,%d),",site,a.code,t==BOOLS);
    }
    if ((t>=RECORD && t<OPTIONAL) || ((t&OPTIONAL) && (t&~OPTIONAL)<=STRING))
        return format("nested_object(NULL,%s),",a.code);
    fail("unsupported worker argument");
}

#include "compile-worker-check.h"

typedef struct {
    WorkerCall call;
    Expr args[MAX_ARGS];
    char *gate;
} WorkerRead;

static void worker_args(WorkerCall *call, Expr *args, const Expr *first) {
    if (first) {
        args[0]=*first;
        call->params[call->count++]=first->type;
    }
    if (!take(")")) {
        do {
            if (call->count==MAX_ARGS) fail("too many worker arguments");
            if (call->count && eq(call->id,"exactGeometry")) geometry_threshold(call->count);
            space();
            bool literal=*p=='"';
            Expr arg=expression(0);
            if (!call->count && literal) call->target=arg.code;
            args[call->count]=arg;
            call->params[call->count++]=arg.type;
        } while (take(","));
        need(")");
    }
}

static char *worker_values(const Expr *args, int count) {
    char *values="";
    for (int j=0;j<count;++j) values=format("%s%s",values,worker_arg(args[j]));
    return format("(const Json[]){%s{0}},%d",values,count);
}

static char *worker_send_args(const char *id, Type result) {
    WorkerCall call={.id=id};
    Expr args[MAX_ARGS];
    worker_args(&call,args,NULL);
    worker_signature(call,result);
    return worker_values(args,call.count);
}

static bool worker_read_tail(WorkerRead *read) {
    if (take("when")) read->gate=as(expression(0),BOOL);
    need("as"); need("shape");
    read->call.result=type();
    if (take("?")) read->call.result|=OPTIONAL;
    bool fallback=take("else");
    if (fallback) { need("empty"); need("("); need(")"); }
    worker_signature(read->call,read->call.result);
    return fallback;
}

static WorkerRead worker_read_decl(const char *id, const Expr *first) {
    WorkerRead read={.call.id=id};
    worker_args(&read.call,read.args,first);
    worker_read_tail(&read);
    return read;
}

static void emit_worker_read(int i, const WorkerRead *read) {
    WorkerCall call=read->call;
    const char *id=call.id;
    if (!android_worker()) fail("unsupported data provider '%s'",id);
    Type result=call.result;
    const char *gate=read->gate ? read->gate : "1";
    char *args=worker_values(read->args,call.count);
    if (eq(id,"exactGeometry")) geometry_reader(&call,result);
    if (eq(id,"exactMIDI") || eq(id,"exactTransport")) music_shape(id,result);
    int slot=worker_slots++;
    worker_read_slot[i]=slot+1;
    provider_reads[i]=format("(%s)?worker_read(%d,\"%s\",%s,%s):worker_close(%d)",
                             gate,slot,id,worker_shape(result),args,slot);
    pending_reads[i]="0";
    failed_reads[i]=format("worker_data[%d].failed",slot);
}

static Type worker_decl(int i, const char *id, const Expr *first) {
    WorkerRead read=worker_read_decl(id,first);
    emit_worker_read(i,&read);
    return read.call.result;
}
