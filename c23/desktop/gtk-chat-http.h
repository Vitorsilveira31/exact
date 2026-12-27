// Stream an Ollama response to the UI thread. The worker waits for each
// chunk to be consumed, so a slow frame cannot build an unbounded queue.
// Only the C runtime splits records, including UTF-8 split across reads.
typedef struct {
    Request *request;
    GCancellable *cancel;
    CURL *curl;
    gint64 last;
} ChatTransfer;

typedef struct {
    GMutex lock;
    GCond ready;
    ChatTransfer *transfer;
    const char *bytes;
    int length;
    bool consumed, accepted;
} ChatChunk;

static gboolean deliver_chunk(gpointer data) {
    ChatChunk *chunk = data;
    Request *request = chunk->transfer->request;
    if (!closing && !g_cancellable_is_cancelled(chunk->transfer->cancel)) {
        bool changed = ex_chat_feed(request->source, request->token, chunk->bytes, chunk->length, 0);
        if (changed) refresh();
        chunk->accepted = changed && ex_request_token(request->source) == request->token;
    }
    g_mutex_lock(&chunk->lock);
    chunk->consumed = true;
    g_cond_signal(&chunk->ready);
    g_mutex_unlock(&chunk->lock);
    return G_SOURCE_REMOVE;
}

static size_t chat_receive(char *bytes, size_t size, size_t count, void *data) {
    ChatTransfer *transfer = data;
    if (!size || count > G_MAXSIZE / size || g_cancellable_is_cancelled(transfer->cancel)) return 0;
    long status = 200;
#ifndef EX_GTK_TEST
    if (curl_easy_getinfo(transfer->curl, CURLINFO_RESPONSE_CODE, &status) != CURLE_OK) return 0;
#endif
    transfer->last = g_get_monotonic_time();
    if (!transfer->request->stream || status < 200 || status >= 300)
        return receive(bytes, size, count, transfer->request);
    size_t n = size * count;
    for (size_t at = 0; at < n;) {
        ChatChunk chunk = {.transfer = transfer, .bytes = bytes + at, .length = MIN(n - at, 65535)};
        g_mutex_init(&chunk.lock);
        g_cond_init(&chunk.ready);
        g_mutex_lock(&chunk.lock);
        g_idle_add_full(G_PRIORITY_DEFAULT, deliver_chunk, &chunk, NULL);
        while (!chunk.consumed) g_cond_wait(&chunk.ready, &chunk.lock);
        g_mutex_unlock(&chunk.lock);
        g_mutex_clear(&chunk.lock);
        g_cond_clear(&chunk.ready);
        if (!chunk.accepted) return 0;
        at += chunk.length;
    }
    return n;
}

#ifndef EX_GTK_TEST
static int chat_progress(void *data, curl_off_t down, curl_off_t received, curl_off_t up, curl_off_t sent) {
    (void)down; (void)received; (void)up; (void)sent;
    ChatTransfer *transfer = data;
    return g_cancellable_is_cancelled(transfer->cancel) ||
           g_get_monotonic_time() - transfer->last >= 60 * G_TIME_SPAN_SECOND;
}
#endif

static long chat_download(Request *request, GCancellable *cancel) {
    ChatTransfer transfer = {.request = request, .cancel = cancel, .last = g_get_monotonic_time()};
#ifdef EX_GTK_TEST
    extern long test_chat(const char *, const char *, bool, bool, curl_write_callback, void *, GCancellable *);
    return test_chat(request->url, request->body, request->post, request->stream, chat_receive, &transfer, cancel);
#else
    CURL *curl = transfer.curl = curl_easy_init();
    if (!curl) return 0;
    long code = 0;
    const char *url = request->url;
    struct curl_slist *headers = request_headers(request, "Content-Type: application/json");
    if (headers && curl_easy_setopt(curl, CURLOPT_URL, url) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_PROXY, "") == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L) == CURLE_OK &&
        (!request->post || curl_easy_setopt(curl, CURLOPT_POSTFIELDS, request->body) == CURLE_OK) &&
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, chat_receive) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &transfer) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, chat_progress) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &transfer) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L) == CURLE_OK && curl_easy_perform(curl) == CURLE_OK)
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return code;
#endif
}
