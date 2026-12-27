// Send the C runtime's envelopes to the example's local receiver. A
// worker owns a byte-for-byte copy while the UI processes later actions.
#include <curl/curl.h>
static const char report_url[] =
    "http://127.0.0.1:48761/api/1/envelope/?sentry_key=public&sentry_version=7";

typedef struct {
    int slot, token;
    size_t received;
    char envelope[];
} PendingReport;

static struct {
    GTask **workers;
    int count;
    bool stopping;
    gint64 start, epoch;
} reporting;

static void reporter_init(void) {
    reporting.start = g_get_monotonic_time();
    reporting.epoch = g_get_real_time();
}

static void report_elapsed(void) {
    ex_set_time((g_get_monotonic_time() - reporting.start) / 1000);
}

#ifndef EX_GTK_TEST
static int report_cancel(void *data, curl_off_t down, curl_off_t used, curl_off_t up, curl_off_t sent) {
    (void)down; (void)used; (void)up; (void)sent;
    return g_cancellable_is_cancelled(data);
}

static size_t report_discard(char *bytes, size_t size, size_t count, void *data) {
    (void)bytes;
    PendingReport *job = data;
    if (!size || count > (65536 - job->received) / size) return 0;
    job->received += count * size;
    return count * size;
}

static long post_envelope(PendingReport *job, GCancellable *cancel) {
    CURL *curl = curl_easy_init();
    if (!curl) return 0;
    struct curl_slist *headers = curl_slist_append(NULL, "Content-Type: text/plain");
    long code = 0;
    if (headers &&
        curl_easy_setopt(curl, CURLOPT_URL, report_url) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, (const char *)job->envelope) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)strlen(job->envelope)) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_PROXY, "") == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 0L) == CURLE_OK &&
#if LIBCURL_VERSION_NUM >= 0x075500
        curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "http") == CURLE_OK &&
#else
        curl_easy_setopt(curl, CURLOPT_PROTOCOLS, CURLPROTO_HTTP) == CURLE_OK &&
#endif
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, report_discard) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, job) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, report_cancel) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, cancel) == CURLE_OK &&
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L) == CURLE_OK &&
        curl_easy_perform(curl) == CURLE_OK)
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &code);
    curl_easy_cleanup(curl);
    curl_slist_free_all(headers);
    return code;
}
#endif

static void send_envelope(GTask *task, gpointer object, gpointer data, GCancellable *cancel) {
    (void)object;
    PendingReport *job = data;
    long status = 0;
    if (!g_cancellable_is_cancelled(cancel)) {
#ifdef EX_GTK_TEST
        extern long test_report(const char *, const char *);
        status = test_report(report_url, job->envelope);
#else
        status = post_envelope(job, cancel);
#endif
    }
    g_task_return_boolean(task, status >= 200 && status < 300);
}

static void sent_envelope(GObject *object, GAsyncResult *result, gpointer data) {
    (void)object;
    (void)data;
    GTask *task = G_TASK(result);
    PendingReport *job = g_task_get_task_data(task);
    reporting.workers[job->slot] = NULL;
    --reporting.count;
    if (reporting.stopping) return;
    bool sent = g_task_propagate_boolean(task, NULL);
    ex_report_finish(job->slot, job->token, sent);
    refresh();
}

static void report_services(void) {
    if (reporting.stopping) return;
    if (!reporting.workers) reporting.workers = g_new0(GTask *, ex_service_count());
    for (int i = 0; i < ex_service_count(); ++i) {
        int token = ex_service_token(i);
        GTask *task = reporting.workers[i];
        if (task) {
            PendingReport *job = g_task_get_task_data(task);
            if (job->token != token) g_cancellable_cancel(g_task_get_cancellable(task));
            continue;
        }
        if (token <= 0) continue;
        if (!strcmp(ex_service_name(i), "startReporting")) {
            ex_report_start(i, token, reporting.epoch / 1000);
            continue;
        }
        char *uuid = g_uuid_string_random();
        char id[33] = {0};
        for (int j = 0, n = 0; uuid[j] && n < 32; ++j)
            if (uuid[j] != '-') id[n++] = uuid[j];
        g_free(uuid);
        const char *text = ex_report_envelope(i, token, id, g_get_real_time() / 1000);
        if (!text || !*text) {
            ex_report_finish(i, token, 0);
            continue;
        }
        size_t size = strlen(text) + 1;
        PendingReport *job = g_malloc0(sizeof *job + size);
        job->slot = i;
        job->token = token;
        memcpy(job->envelope, text, size);
        GCancellable *cancel = g_cancellable_new();
        task = g_task_new(NULL, cancel, sent_envelope, NULL);
        g_object_unref(cancel);
        g_task_set_task_data(task, job, g_free);
        reporting.workers[i] = task;
        ++reporting.count;
        g_task_run_in_thread(task, send_envelope);
        g_object_unref(task);
    }
}

static void drain_reports(void) {
    while (reporting.count) g_main_context_iteration(NULL, TRUE);
}

#ifdef EX_GTK_TEST
void wait_reports(void) { drain_reports(); }
#endif

static void stop_reporter(void) {
    reporting.stopping = true;
    if (!reporting.workers) return;
    for (int i = 0; i < ex_service_count(); ++i)
        if (reporting.workers[i]) g_cancellable_cancel(g_task_get_cancellable(reporting.workers[i]));
    drain_reports();
    g_clear_pointer(&reporting.workers, g_free);
}
