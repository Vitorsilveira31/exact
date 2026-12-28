// The application owns its operation implementations. Capture the inputs
// while the action's values are alive and validate replies before publication.
static ExWorker worker_invoke;

void ex_set_worker(ExWorker invoke) {
    worker_invoke=invoke;
}

enum { WORKER_ARGS=4096 };
static void worker_encode(char *out,const Json *args,int count) {
    JsonWriter writer={.out=out,.cap=WORKER_ARGS};
    json_emit(&writer,'[');
    for (int j=0;j<count;++j) {
        if (j) json_emit(&writer,',');
        json_encode(&writer,args+j,0);
    }
    json_emit(&writer,']');
    out[writer.n]=0;
}

static const Json *worker_call(Document *document,const char *name,const char *args,
                               int mutation,Source source) {
    if (!worker_invoke || overflow) return NULL;
    int n=worker_invoke(name,args,mutation,document->bytes,JSON_BYTES);
    if (n<=0 || n>=JSON_BYTES) return NULL;
    const Json *value=source_decode(document,source,document->bytes,n);
    return value && unique_reply_keys(value) ? value : NULL;
}

#if EX_WORKER_READS
typedef struct {
    Document doc;
    char key[WORKER_ARGS];
    const Json *value;
    bool failed;
} WorkerData;
static WorkerData worker_data[EX_WORKER_READS];

static const Json *worker_close(int slot) {
    WorkerData *r=&worker_data[slot];
    r->key[0]=0;
    r->failed=false;
    r->value=NULL;
    return NULL;
}

static void worker_reset(void) {
    for (int j=0;j<EX_WORKER_READS;++j) worker_close(j);
}

static const Json *worker_read(int slot,const char *name,Source source,const Json *args,int count) {
    WorkerData *r=&worker_data[slot];
    char key[WORKER_ARGS];
    worker_encode(key,args,count);
    if (overflow || equal(key,r->key)) return r->value;
    int k=0;
    do r->key[k]=key[k]; while (key[k++]);
    r->value=worker_call(&r->doc,name,r->key,0,source);
    r->failed=r->value==NULL;
    return r->value;
}
#endif

#ifdef EX_WORKER_SENDS
typedef struct {
    const char *operation;
    Source source;
    char args[WORKER_ARGS];
} WorkerSend;
static void worker_stage(WorkerSend *call,const char *name,Source source,const Json *args,int count) {
    call->operation=name;
    call->source=source;
    worker_encode(call->args,args,count);
}

// Keep the last committed reply intact while a new one is being decoded.
// A rejected render can then restore the previous model, including its reply.
static void worker_dispatch(WorkerSend *calls,Result *replies) {
    static Document answers[EX_WORKER_SENDS][2];
    for (int i=0;i<EX_WORKER_SENDS;++i) {
        WorkerSend *call=&calls[i];
        if (!call->operation) continue;
        int next=replies[i].external==answers[i][0].values;
        const Json *reply=worker_call(&answers[i][next],call->operation,call->args,1,call->source);
        replies[i]=(Result){.external=reply,.failed=!reply};
        call->operation=NULL;
    }
}
#endif
