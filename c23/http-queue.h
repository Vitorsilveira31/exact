#if defined(EX_SOURCE_PROBLEMS) || defined(EX_REMOTE_MUTATIONS)
#ifdef EX_GRAPHQL
static const char *problem_text(const Json *object,const char *field) {
    const Json *value=json_member(object,field);
    return value && value->kind==J_STRING ? json_text(value) : "";
}
#endif
static void http_problem(Result *out, int transport, int status, const char *bytes, int length) {
    int i=request_slot(transport);
    out->failed = 1;
    out->failure_code = "error";
#ifdef EX_GRAPHQL
    out->reason[0]=0;
#endif
#ifdef EX_HEADER_TEMPLATES
    const char *bad=invalid_header(transport);
    if (bad) {
        int n=append_text(out->message,CAP,0,request_names[i]);
        n=append_text(out->message,CAP,n,": the header `");
        n=append_text(out->message,CAP,n,bad);
        append_text(out->message,CAP,n,"` would have a line break");
        return;
    }
#endif
#ifdef EX_TIMEOUTS
    if (status == -1) {
        out->failure_code = "timeout";
        copy_text(out->message, "the request took too long");
        return;
    }
#endif
    if (status <= 0) {
        out->failure_code = "offline";
        copy_text(out->message, "Network error");
        return;
    }
    int n = append_text(out->message, CAP, 0, request_names[i]);
#ifdef EX_GRAPHQL
    if (sources[i].graphql && bytes) {
        const Json *root=json_read(source_document(&resources[i]),bytes,length);
        const Json *first=json_item(json_member(root,"errors"),0);
        if (status<200 || status>=300) {
            copy_text(out->reason,problem_text(root,"reason"));
        } else if (first) {
            const char *message=problem_text(first,"message");
            const Json *extensions=json_member(first,"extensions");
            const char *code=problem_text(extensions,"code");
            copy_text(out->reason,*code ? code : problem_text(extensions,"errorCode"));
            n=append_text(out->message,CAP,n,": ");
            append_text(out->message,CAP,n,*message ? message : "the GraphQL operation failed");
            return;
        }
    }
#endif
    if (status < 200 || status >= 300) {
        char digits[32];
        n = append_text(out->message, CAP, n, ": HTTP ");
        n = append_text(out->message, CAP, n, decimal(digits, status));
        n = append_text(out->message, CAP, n, " from ");
        int slashes = 0;
        const char *url=resources[i].url;
#ifdef EX_HTTP_PARALLEL
        if (transport>=EX_SOURCES) url=parallel_call(transport)->url;
#endif
        for (const char *p = url; *p && n < CAP - 1; ++p) {
            if (*p == '?' || *p == '#' || (*p == '/' && ++slashes == 3)) break;
            out->message[n++] = *p;
        }
        out->message[n] = 0;
    } else if (!bytes || !json_read(source_document(&resources[i]), bytes, length)) {
        append_text(out->message, CAP, n, ": invalid JSON");
    } else {
        out->failure_code = "shape";
        append_text(out->message, CAP, n, ": unexpected response shape");
    }
}
#endif

#ifdef EX_HTTP_QUEUES
// Only a committed turn starts a request. A refused dequeue leaves the
// head waiting, so a subsequent state change can try it again.
static void http_prepare(void) {
    for (int q = 0; q < EX_HTTP_QUEUES; ++q) {
        HttpQueue *queue = &pending.queues[q];
        if (!queue->count || queue->active || queue->landing) continue;
        queue->active = true;
        const HttpCall *call = &http_calls[q][queue->head];
        int i = call->slot;
        copy_text(pending.urls[i], call->url);
#ifdef EX_HEADER_TEMPLATES
        pending.headers[i]=call->headers;
#endif
        append_text(pending.bodies[i], 4 * CAP, 0, call->body);
        pending.refresh[i] = 1;
        Result *reply = &pending.replies[completion[i] - 1];
        reply->pending = 1;
        reply->failed = 0;
    }
}

#endif

#ifdef EX_REMOTE_MUTATIONS
static void http_refresh(int i, bool success) {
    unsigned mask = invalidate[i];
    // A failed write reconciles only the resources without outstanding writers.
    if (!success)
        for (int j = 0; j < EX_SOURCES; ++j)
            if (completion[j] && pending.replies[completion[j] - 1].pending)
                mask &= ~invalidate[j];
    for (int k = 0; k < EX_SOURCES; ++k)
        if (mask & (1u << k)) pending.refresh[k] = 1;
}

#endif

#ifdef EX_HTTP_PARALLEL
// Conclude in send order. A late response still retires its own request,
// refreshes readers and runs its handler, but cannot replace a newer reply.
static int parallel_finish(int index, int status, const char *bytes, int length) {
    int offset=index-EX_SOURCES, at=offset%PARALLEL_LIMIT;
    HttpParallel *group=&model.parallel[offset/PARALLEL_LIMIT];
    int i=parallel_call(index)->slot, action=completion[i];
    Result *reply=&model.replies[action-1];
    group->token[at]=0;
    reply->pending=0;
    for (int j=0; j<PARALLEL_LIMIT; ++j)
        if (group->token[j]>0) reply->pending=1;
    Resource *r=&resources[i];
    const Json *value=status>=200 && status<300 ? source_read(r,sources[i],bytes,length) : NULL;
    bool current=group->order[at]>group->concluded;
    if (current) {
        group->concluded=group->order[at];
        if (value) {
            r->value=value;
            source_accept(r);
            reply->external=value;
            reply->failed=0;
        } else http_problem(reply,index,status,bytes,length);
    }
    pending=model;
    http_refresh(i,value!=NULL);
    if (value) complete_action(action);
#ifdef EX_FAILURE_HANDLERS
    else {
        // The callback observes its own error while reads of the mutation
        // continue to see the newest reply.
        Result late={0};
        if (!current) http_problem(&late,index,status,bytes,length);
        parallel_failure=current ? reply : &late;
        complete_action(-action);
        parallel_failure=NULL;
    }
#endif
    return commit();
}
#endif

#ifdef EX_HTTP_QUEUES
// Commit the answer before its continuation. The continuation may send
// again or be refused. Neither case may replace an older waiting request.
static int http_finish(int i, int status, const char *bytes, int length) {
    int q = queue_ids[i], action = completion[i];
    const Json *value = resources[i].value;
    HttpQueue queue = model.queues[q];
    if (!queue.active || http_calls[q][queue.head].slot != i) return 0;
    queue.head = (queue.head + 1) % HTTP_CAPACITY;
    --queue.count;
    queue.active = false;
    queue.landing = true;
    pending = model;
    pending.queues[q] = queue;
    Result *reply = &pending.replies[action - 1];
    if (value) {
        reply->external = save_rows(http_answers[q], reply->external, value);
        reply->failed = 0;
    } else http_problem(reply, i, status, bytes, length);
    reply->pending = queue.count != 0;
    http_refresh(i, value != NULL);
    if (!commit()) {
        // The request is consumed even when rendering its reply was refused.
        // Preserve the prior successful value and release the rest of the queue.
        pending = model;
        pending.queues[q] = queue;
        reply->pending = queue.count != 0;
        reply->failed = 1;
        reply->failure_code = "error";
        copy_text(reply->message, "Response refused");
        http_refresh(i, false);
        if (!commit()) {
            model.queues[q] = queue;
            model.replies[action - 1] = *reply;
        }
    } else {
        pending = model;
        if (value) complete_action(action);
#ifdef EX_FAILURE_HANDLERS
        else complete_action(-action);
#endif
        commit();
    }
    model.queues[q].landing = false;
    if (!model.queues[q].count) return 1;
    pending = model;
    return commit();
}
#endif
