static char *saved_name, *saved_text;

void test_chat_output(const char *name, const char *content) {
    g_free(saved_name);
    g_free(saved_text);
    saved_name = g_strdup(name);
    saved_text = g_strdup(content);
}

static gint catalogues, submissions, chat_errors, chat_stops;

long test_chat(const char *url, const char *body, bool post, bool streaming, curl_write_callback write,
               void *data, GCancellable *cancel) {
    const char *reply;
    if (!post) {
        if (strcmp(url, "http://127.0.0.1:11434/api/tags") || *body || streaming) g_atomic_int_inc(&chat_errors);
        if (!g_atomic_int_add(&catalogues, 1)) return 503;
        reply = "{\"models\":[{\"name\":\"sample\",\"size\":3300000000},{\"name\":\"small\",\"size\":400000000}]}";
    } else {
        if (strcmp(url, "http://127.0.0.1:11434/api/chat")) g_atomic_int_inc(&chat_errors);
        int n = g_atomic_int_add(&submissions, 1);
        if (!n) {
            if (streaming || strcmp(body, "{\"model\":\"sample\",\"messages\":[{\"role\":\"user\","
                                         "\"content\":\"Tea?\"}],\"stream\":false}")) g_atomic_int_inc(&chat_errors);
            reply = "{\"message\":{\"role\":\"assistant\",\"content\":\"**Green.**\"},\"done\":true}";
        } else if (n == 1) {
            if (!streaming || !strstr(body, "Tea?") || !strstr(body, "Green.") || !strstr(body, "Next"))
                g_atomic_int_inc(&chat_errors);
            char chunk[] = "{\"message\":{\"role\":\"assistant\",\"content\":\"Café\"},\"done\":false}\n";
            size_t split = (size_t)(strstr(chunk, "é") - chunk) + 1;
            if (write(chunk, 1, split, data) != split ||
                write(chunk + split, 1, strlen(chunk) - split, data) != strlen(chunk) - split) return 0;
            reply = "{\"message\":{\"role\":\"assistant\",\"content\":\"!\"},\"done\":true}";
        } else {
            if (!streaming || !strstr(body, "Stop")) g_atomic_int_inc(&chat_errors);
            char chunk[] = "{\"message\":{\"role\":\"assistant\",\"content\":\"partial\"},\"done\":false}\n";
            if (!write(chunk, 1, strlen(chunk), data)) return 0;
            for (int n = 0; n < 300 && !g_cancellable_is_cancelled(cancel); ++n) g_usleep(10000);
            if (g_cancellable_is_cancelled(cancel)) g_atomic_int_inc(&chat_stops);
            return 0;
        }
    }
    size_t length = strlen(reply);
    return write((char *)reply, 1, length, data) == length ? 200 : 0;
}

static void chat_write(const char *value) {
    GtkWidget *draft = find(window, "draft");
    CHECK(GTK_IS_TEXT_VIEW(draft));
    if (GTK_IS_TEXT_VIEW(draft)) gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(draft)), value, -1);
}

static void check_chat(void) {
    CHECK(!g_atomic_int_get(&catalogues) && !g_atomic_int_get(&submissions) && find(window, "offline"));
    tap("connect");
    drain_requests();
    CHECK(find(window, "failed"));
    tap("connect");
    drain_requests();
    // The response precedes GTK's list allocation. Wait for the second
    // label to mount, including on a busy display server.
    gint64 deadline = g_get_monotonic_time() + 2 * G_TIME_SPAN_SECOND;
    do {
        modern_idle(16);
    } while (!find(window, "name-1") && g_get_monotonic_time() < deadline);
    text("name-0", "sample");
    text("size-0", "3.3 GB");
    text("name-1", "small");
    if (!find(window, "model-0")) return;
    CHECK(gtk_widget_get_allocated_width(find(window, "model-0")) > 400);
    CHECK(gtk_widget_get_allocated_height(find(window, "models")) > 160);
    tap("model-0");
    text("selected", "sample");
    if (!find(window, "selected")) return;
    CHECK(!gtk_widget_is_sensitive(find(window, "review")));
    chat_write("Tea?");
    gboolean handled = FALSE;
    g_signal_emit_by_name(window, "delete-event", NULL, &handled);
    CHECK(handled && find(window, "decision") && gtk_window_get_focus(GTK_WINDOW(window)) == find(window, "stay"));
    tap("save-draft");
    CHECK(!g_strcmp0(saved_name, "Draft.md") && !g_strcmp0(saved_text, "Tea?"));
    tap("stay");
    CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == find(window, "draft"));
    tap("review");
    text("outgoing", "Tea?");
    CHECK(!g_atomic_int_get(&submissions));
    key(window, GDK_KEY_Escape, 0);
    CHECK(!find(window, "send"));
    tap("review");
    modern_idle(70);
    CHECK(gtk_window_get_focus(GTK_WINDOW(window)) == find(window, "review-text"));
    tap("send");
    drain_requests();
    modern_idle(70);
    text("reply", "**Green.**");
    if (!find(window, "reply")) return;
    CHECK(gtk_widget_get_allocated_width(find(window, "reply")) > 300);
    CHECK(gtk_widget_get_allocated_height(find(window, "reading")) > 160);
    tap("format-reply");
    text("reply", "Green.");
    tap("copy-reply");
    CHECK(!g_strcmp0(saved_name, "copyText") && !g_strcmp0(saved_text, "**Green.**"));
    tap("save-reply");
    CHECK(!g_strcmp0(saved_name, "Model reply.md"));
    tap("new-message");
    chat_write("Next");
    tap("review");
    tap("include");
    tap("stream");
    text("previous", "Tea?");
    CHECK(g_atomic_int_get(&submissions) == 1);
    tap("send");
    drain_requests();
    text("reply", "Café!");
    if (!find(window, "reply")) return;
    tap("older");
    text("reply", "**Green.**");
    tap("latest");
    text("reply", "Café!");
    key(window, GDK_KEY_h, GDK_CONTROL_MASK);
    CHECK(find(window, "exchange-0"));
    key(window, GDK_KEY_Escape, 0);
    tap("export-chat");
    tap("save-chat");
    CHECK(!g_strcmp0(saved_name, "Conversation.json") && strstr(saved_text, "Tea?") && strstr(saved_text, "Café!"));
    tap("export-format");
    tap("save-markdown");
    CHECK(!g_strcmp0(saved_name, "Conversation.md") && strstr(saved_text, "## Assistant"));
    tap("cancel-export");
    tap("new-message");
    chat_write("Stop");
    tap("review");
    tap("send");
    for (int i = 0; i < 150 && !find(window, "partial"); ++i) modern_idle(20);
    text("partial", "partial");
    tap("stop");
    drain_requests();
    CHECK(g_atomic_int_get(&chat_stops) == 1 && named_widget(window, "Stopped."));
    CHECK(!g_atomic_int_get(&chat_errors) && g_atomic_int_get(&submissions) == 3);
    handled = FALSE;
    g_signal_emit_by_name(window, "delete-event", NULL, &handled);
    CHECK(handled && find(window, "decision"));
    tap("discard");
    CHECK(!g_strcmp0(saved_name, "close"));
    g_clear_pointer(&saved_name, g_free);
    g_clear_pointer(&saved_text, g_free);
}
