// The example uses newline-delimited Ollama responses. Keep split UTF-8
// sequences until a full record arrives, including across HTTP reads.
#ifdef EX_LOCAL_CHAT
static const Json *chat_transcript(const Json *pairs, int markdown) {
    static char text[65537];
    static Json record, fields[2];
    JsonWriter w={.out=text,.cap=sizeof text};
    const char *error="";
    int prior=overflow;
    if (!markdown) json_raw(&w,"{\"messages\":[");
    for (const Json *row=pairs ? pairs->first : NULL; row && !overflow; row=row->next) {
        const char *question=json_text(json_member(row,"question"));
        const char *reply=json_text(json_member(row,"reply"));
        if (units(question)>16384 || units(reply)>16384) {
            error="Export supports messages up to 16,384 UTF-16 units each.";
            break;
        }
        if (row!=pairs->first) json_emit(&w,markdown?'\n':',');
        if (markdown) {
            json_raw(&w,"## You\n\n");
            json_raw(&w,question);
            json_raw(&w,"\n\n## Assistant\n\n");
            json_raw(&w,reply);
            json_emit(&w,'\n');
        } else {
            json_raw(&w,"{\"role\":\"user\",\"content\":");
            json_quote(&w,question);
            json_raw(&w,"},{\"role\":\"assistant\",\"content\":");
            json_quote(&w,reply);
            json_emit(&w,'}');
        }
    }
    if (!markdown) json_raw(&w,"]}");
    if (overflow) error="The complete file exceeds 64 KiB. No messages were removed.";
    overflow=prior;
    text[*error?0:w.n]=0;
    fields[0]=(Json){.key="text",.kind=J_STRING,.text=text};
    fields[1]=(Json){.key="error",.kind=J_STRING,.text=error};
    record=provider_object(fields,2);
    return &record;
}
int ex_chat_feed(int i,int token,const char *data,int length,int final) {
    static int active, used, last_length;
    static char bytes[JSON_BYTES];
    static Document record;
    if (token<=0 || token!=ex_request_token(i) || i!=CHAT_SLOT || !CHAT_STREAMED ||
        !CHAT_RECEIVING || length<0 || length>=JSON_BYTES || (!data && length)) return 0;
    if (active!=token) {
        last_length=0;
        used=0;
        active=token;
        pending=model;
        chat_open();
        if (!commit()) return 0;
    }
    if (data && length) {
        for (int k=0;k<length;++k) {
            if (data[k]!='\n') {
                if (used==JSON_BYTES-1) goto invalid;
                bytes[used++]=data[k];
                continue;
            }
            if (!used) continue;
            const Json *v=json_read(&record,bytes,used);
            if (!v || !json_shape(v,sources[i].shape)) goto invalid;
            pending=model;
            chat_append(v);
            last_length=used;
            used=0;
            if (!commit()) goto invalid;
            if (ex_request_token(i)!=token) return 1;
        }
    }
    if (!final) return 1;
    if (used && !ex_chat_feed(i,token,"\n",1,0)) return 0;
    if (ex_request_token(i)!=token) return 1;
    if (!CHAT_FINISHED) goto invalid;
    // Successful delivery ends pending(response). The visible streamed
    // text is the Contract's accumulated partial, including the final chunk.
    return ex_respond(i,token,bytes,last_length);
invalid:
    used=0;
    return ex_respond_status(i,token,0,NULL,0);
}
#else
int ex_chat_feed(int i,int token,const char *data,int length,int final) {
    (void)i; (void)token; (void)data; (void)length; (void)final; return 0;
}
#endif
