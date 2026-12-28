// One turn per message. The message can change its own gate or refresh
// the subscription. Only the current request token may run callbacks.
#ifdef EX_EVENT_STREAMS
static Document stream_spare, *stream_next=&stream_spare;
static Document *stream_last[EX_SOURCES];
enum { STREAM_OPEN, STREAM_EVENT, STREAM_END, STREAM_ERROR };
EX_API(ex_stream) int ex_stream(int i,int token,int kind,const char *bytes,int length) {
    if (token<=0 || ex_request_token(i)!=token || !(EX_EVENT_MASK & (1u<<i)) || kind<0 || kind>STREAM_ERROR)
        return 0;
    Resource *r=&resources[i];
    const Json *last=r->value;
    bool received=r->received;
    if (kind==STREAM_EVENT) {
        if (length<=0 || length>=JSON_BYTES) return 0;
        const Json *value=source_decode(stream_next,sources[i],bytes,length);
        if (!value) return 0;
        r->value=value;
        r->received=true;
    } else if (kind>=STREAM_END) {
        r->failed=kind==STREAM_ERROR;
        r->token=0;
    }
    pending=model;
    stream_action(i,kind==STREAM_ERROR ? STREAM_END : kind);
    if (commit()) {
        if (kind==STREAM_EVENT) {
            Document *prior=stream_last[i] ? stream_last[i] : &r->doc;
            stream_last[i]=stream_next;
            stream_next=prior;
        }
        return 1;
    }
    // A rejected turn keeps the last good message. A rejected end handler
    // still retires the request, without applying the handler's changes.
    r->value=last;
    r->received=received;
    if (kind>=STREAM_END) r->failed=true;
    render();
    return 0;
}
#endif
