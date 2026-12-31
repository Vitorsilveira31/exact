static int history_site = -1;
static bool synthetic_history(int i, const WorkerRead *read) {
    static const Type expected[]={NUMBER,NUMBER,NUMBER,STRING,NUMBER,BOOL,STRING|OPTIONAL};
    if (read->gate || read->call.count!=7) return false;
    for (int j=0;j<7;++j)
        if (!worker_compatible(expected[j],read->args[j].type) &&
            !(j==6 && read->args[j].type==OPTIONAL)) return false;
    Type result=read->call.result, row=provider_row(result,"rows",9,5);
    if (!row || !RETURNS_FIELDS(row, {"id",STRING}, {"sender",STRING}, {"body",STRING},
                                {"meta",STRING}, {"outgoing",BOOL}) ||
        !RETURNS_FIELDS(result, {"rows",row|ARRAY}, {"materialized",NUMBER}, {"revision",NUMBER},
                       {"changed",NUMBER}, {"bodyBytes",NUMBER}, {"earlier",STRING}, {"later",STRING},
                       {"hasEarlier",BOOL}, {"hasLater",BOOL})) return false;
    if (history_site>=0) fail("duplicate synthetic history");
    history_site=i;
    char *args="";
    for (int j=0;j<6;++j) args=format("%s%s%s",args,j ? "," : "",as(read->args[j],expected[j]));
    char *cursor=as(read->args[6],expected[6]);
    shapes[row-RECORD].period=-1;
    provider_reads[i]=format("history_read(%s,(%s)?json_text(%s):NULL)",args,cursor,cursor);
    return true;
}

// The native reader parses the opened document. It cannot parse a string
// supplied by another operation, even if it has the same type.
static bool conversation_input[MAX_PROVIDERS], document_resource[MAX_PROVIDERS];
static bool document_history_read(int i, const WorkerRead *read) {
    if (!read->gate || read->call.count!=1 || read->args[0].type!=STRING) return false;
    Type result=read->call.result, row=provider_row(result,"messages",2,6);
    if (!row || !provider_has_field(result,"error",STRING) ||
        !RETURNS_FIELDS(row, {"number",NUMBER}, {"author",STRING}, {"body",STRING},
                        {"bytes",NUMBER}, {"preview",STRING}, {"images",LIST})) return false;
    for (int j=0;j<i;++j) {
        if (!conversation_input[j] || !eq(read->args[0].code,project(STRING,format("provider%d",j)).code))
            continue;
        chat_history=true;
        document_resource[i]=document_resource[j]=true;
        provider_reads[j]="document_valid?&document_input:NULL";
        provider_reads[i]=format("((%s)?document_history(%s):NULL)",read->gate,read->args[0].code);
        failed_reads[i]=pending_reads[i]="0";
        return true;
    }
    return false;
}

static void resolve_document_inputs(void) {
    for (int i=0;i<provider_count;++i)
        if (conversation_input[i] && !document_resource[i])
            emit_worker_read(i,&(WorkerRead){.call={.id="conversationText",.result=STRING}});
    if (chat_history && player) fail("cannot open a playlist and a conversation in one document host");
}

static bool document_refresh(const Binding *resource) {
    for (int i=0;resource && i<provider_count;++i)
        if (document_resource[i] && resource->name==provider_names[i]) return true;
    return false;
}
