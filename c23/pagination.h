// The accepted prefix borrows each response's JSON tree. Link shallow
// copies of the roots so a failed or late request cannot replace a row.
typedef struct {
    Json value;
    bool pending, failed, current, hasMore, capped, pendingMore, failedMore, repeated;
} PageSet;
enum { PAGE_MORE=2, PAGE_RETRY=4 };

static void prepare_pages(PageSet *set, Json *rows, Resource *slots, int n, bool active,
                          const char *url, const char *key, const char *first,
                          const char *field, int request) {
    bool pending=set->pending, demand=set->pendingMore;
    bool retain=false, replace=false;
    *set=(PageSet){.value.kind=J_ARRAY};
    slots->member=true;
    const char *token=first;
    int j=0;
    while (active && j<n) {
        Resource *r=&slots[j];
        bool tail=j!=0;
        if (tail && (replace || !*r->url) && (retain || !(request&PAGE_MORE))) break;
        bool refresh=tail ? replace : (request&1);
        bool retry=r->failed && (request&PAGE_RETRY);
        source_prepare(r,url,(const SourceArg[]){{key,token},{0}},refresh || retry);
        const Json *page=source_value(r);
        const Json *next=json_member(page,field);
        bool more=next && next->kind==J_STRING;
        // A cursor must advance. An empty string remains a valid token.
        bool repeated=tail && more && equal(next->text,token);
        if (repeated && (request&PAGE_RETRY)) r->changed=true;
        bool waiting=r->changed || r->token;
        bool failed=source_failed(r) || (repeated && !waiting);
        if (!tail) {
            // Rebuild the prefix from committed slots. A refused refresh
            // may already have overwritten the scratch rows for this turn.
            retain=page && (waiting || failed);
            replace=page && pending && !retain;
            if (replace && demand) request|=PAGE_MORE;
            if (retain && waiting) set->pendingMore=demand || (!r->changed && (request&PAGE_MORE));
            set->pending=waiting;
            set->failed=failed;
            set->current=page!=NULL;
        } else if (retain) {
            // A refresh retires the uncommitted tail, including its error.
            if (!page || waiting || failed) break;
        } else {
            set->pendingMore=waiting;
            set->failedMore=failed;
            set->repeated=repeated && !waiting;
        }
        ++j;
        if (!page || (!retain && (waiting || failed))) break;
        Json *item=rows+set->value.count++;
        *item=*page;
        item->next=NULL;
        if (tail) item[-1].next=item;
        else set->value.first=item;
        set->hasMore=more && j<n;
        set->capped=more && j==n;
        if (!more) break;
        token=next->text;
    }
    if (retain && !set->hasMore) set->pendingMore=false;
    // Closing the owner or changing the head retires all later tokens.
    for (;j<n;++j) source_prepare(&slots[j],"",NULL,false);
}
