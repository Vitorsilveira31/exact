// session/verify/src/child.rs: process-local journal for panic-isolated verification.
#include "child_session.h"
#include <string.h>

#define VERIFY_CHILD_JOURNAL_ENV TEXT("EXACT_VERIFY_JOURNAL")
#define VERIFY_CHILD_SEPARATOR '\x1f'

static bool verify_child_u64(struct slice text, uint64_t *out) {
    if (!text.length)
        return false;
    uint64_t value = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t c = (uint8_t)text.at[i];
        if (c < '0' || c > '9' || value > (UINT64_MAX - (c - '0')) / 10)
            return false;
        value = value * 10 + (c - '0');
    }
    *out = value;
    return true;
}

static bool verify_child_field(struct slice line, uint32_t *cursor, struct slice *out) {
    if (*cursor > line.length)
        return false;
    uint32_t end = *cursor;
    while (end < line.length && line.at[end] != '\t')
        end++;
    *out = slice_range(line, *cursor, end);
    *cursor = end < line.length ? end + 1 : line.length + 1;
    return true;
}

static struct slice_list verify_child_split_inputs(struct slice text) {
    struct slice_list inputs = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i <= text.length; i++) {
        if (i != text.length && text.at[i] != VERIFY_CHILD_SEPARATOR)
            continue;
        PUSH(&inputs, slice_range(text, start, i));
        start = i + 1;
    }
    return inputs;
}

static bool verify_child_parse_line(struct verify_child_journal *journal, struct slice line,
                                    struct slice *error) {
    uint32_t cursor = 0;
    struct slice kind = {}, path = {}, message = {}, key_text = {}, checkpoint = {}, inputs = {};
    if (!verify_child_field(line, &cursor, &kind) || !verify_child_field(line, &cursor, &path))
        return true; // Unknown or incomplete lines are ignored, as in the Rust reader.
    if (slice_is(kind, "panicked")) {
        if (!verify_child_field(line, &cursor, &message) || cursor <= line.length)
            return true;
        PUSH(&journal->panicked, ((struct verify_child_fork_record){path, message}));
        return true;
    }
    if (!slice_is(kind, "ended"))
        return true;
    if (!verify_child_field(line, &cursor, &key_text)
        || !verify_child_field(line, &cursor, &checkpoint)
        || !verify_child_field(line, &cursor, &inputs) || cursor <= line.length)
        return true;
    uint64_t key = 0;
    if (!verify_child_u64(key_text, &key)) {
        *error = format("a journal line `{}`", line);
        return false;
    }
    struct verify_child_reached reached = {
        .key = key, .checkpoint = checkpoint, .inputs = verify_child_split_inputs(inputs)};
    PUSH(&journal->ended, ((struct verify_child_end_record){path, reached}));
    return true;
}

static struct slice verify_child_one_line(struct slice text) {
    struct builder clean = {};
    for (uint32_t i = 0; i < text.length; i++) {
        char c = text.at[i];
        if (c == '\t' || c == '\n' || c == '\r' || c == VERIFY_CHILD_SEPARATOR)
            c = ' ';
        put_byte(&clean, (uint8_t)c);
    }
    return built(&clean);
}

// Read EXACT_VERIFY_JOURNAL if present. A missing/unreadable prior file starts empty; once the
// variable exists, inability to open the append stream is a refusal.
bool verify_child_journal_from_env(struct verify_child_journal *out, struct slice *error) {
    *out = (struct verify_child_journal){.append_file = -1};
    struct slice_option path = environment(VERIFY_CHILD_JOURNAL_ENV);
    if (!path.some)
        return true;
    out->path = path.value;
    struct slice text = {};
    struct file_error read_error = {};
    if (file_read_text(path.value, &text, &read_error)) {
        uint32_t start = 0;
        for (uint32_t i = 0; i <= text.length; i++) {
            if (i != text.length && text.at[i] != '\n')
                continue;
            struct slice line = slice_range(text, start, i);
            start = i + 1;
            if (!line.length)
                continue;
            if (!verify_child_parse_line(out, line, error))
                return false;
        }
    }
    struct file_error open_error = {};
    if (!file_open(path.value, (struct file_options){.write = true, .append = true, .create = true},
                   &out->append_file, &open_error)) {
        *error = format("the walk's journal: {}", open_error.text);
        return false;
    }
    return true;
}

static void verify_child_write(struct verify_child_journal *journal, struct slice line) {
    if (journal->append_file < 0)
        return;
    struct file_error ignored = {};
    (void)file_write_to(journal->append_file, format("{}\n", line), &ignored);
}

bool verify_child_panicked(const struct verify_child_journal *journal, struct slice path,
                           struct slice *message) {
    for (uint32_t i = journal->panicked.count; i > 0; i--) {
        const struct verify_child_fork_record *record = &journal->panicked.at[i - 1];
        if (slice_equal(record->path, path)) {
            *message = record->message;
            return true;
        }
    }
    return false;
}

bool verify_child_fork_begin(struct verify_child_journal *journal, struct slice path,
                             struct slice *message) {
    if (verify_child_panicked(journal, path, message))
        return false;
    verify_child_fork(journal, path);
    return true;
}

void verify_child_fork_end(struct verify_child_journal *journal) {
    verify_child_done(journal);
}

void verify_child_fork(struct verify_child_journal *journal, struct slice path) {
    verify_child_write(journal, format("fork\t{}", verify_child_one_line(path)));
}

void verify_child_done(struct verify_child_journal *journal) {
    verify_child_write(journal, TEXT("done"));
}

bool verify_child_ended(const struct verify_child_journal *journal, struct slice path,
                        const struct verify_child_reached **out) {
    for (uint32_t i = journal->ended.count; i > 0; i--) {
        const struct verify_child_end_record *record = &journal->ended.at[i - 1];
        if (slice_equal(record->path, path)) {
            *out = &record->reached;
            return true;
        }
    }
    return false;
}

bool verify_child_replay_cached(const struct verify_child_journal *journal, struct slice path,
                                bool panics, const struct verify_child_reached **out) {
    return panics && verify_child_ended(journal, path, out);
}

void verify_child_reached(struct verify_child_journal *journal, struct slice path,
                          const struct verify_child_reached *reached) {
    struct builder inputs = {};
    EACH (input, reached->inputs) {
        if (input != reached->inputs.at)
            put_byte(&inputs, VERIFY_CHILD_SEPARATOR);
        put(&inputs, *input);
    }
    verify_child_write(journal, format("reached\t{}\t{}\t{}\t{}", verify_child_one_line(path),
                                       reached->key, reached->checkpoint, built(&inputs)));
}

void verify_child_replay_reached(struct verify_child_journal *journal, struct slice path,
                                 const struct verify_child_reached *reached) {
    verify_child_reached(journal, path, reached);
}

static struct slice verify_child_panic_message(struct slice printed) {
    uint32_t marker = NONE;
    for (uint32_t start = 0;;) {
        uint32_t found = slice_find(printed, TEXT("panicked at "), start);
        if (found == NONE)
            break;
        marker = found;
        start = found + 1;
    }
    if (marker == NONE)
        return TEXT("a panic without a message");
    uint32_t start = marker + (uint32_t)sizeof("panicked at ") - 1;
    uint32_t end = start;
    while (end < printed.length && printed.at[end] != '\n')
        end++;
    if (end == printed.length)
        return TEXT("a panic without a message");
    start = end + 1;
    struct slice_list lines = {};
    while (start < printed.length) {
        end = start;
        while (end < printed.length && printed.at[end] != '\n')
            end++;
        struct slice line = slice_range(printed, start, end);
        if (slice_starts(line, TEXT("note:")))
            break;
        PUSH(&lines, line);
        start = end + 1;
    }
    struct slice joined = slice_join(lines, TEXT(" "));
    joined = slice_trim(joined);
    return joined.length ? joined : TEXT("a panic without a message");
}

// Classify only the journal's final event. Returns false when the process ended outside a fork
// or a replay boundary; no synthetic success or failure is produced.
bool verify_child_note_exit(struct verify_child_journal *journal, struct slice printed,
                            bool *noted, struct slice *error) {
    *noted = false;
    struct slice text = {};
    struct file_error read_error = {};
    if (!file_read_text(journal->path, &text, &read_error))
        return true;
    struct slice last = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i <= text.length; i++) {
        if (i != text.length && text.at[i] != '\n')
            continue;
        if (i > start)
            last = slice_range(text, start, i);
        start = i + 1;
    }
    struct slice kind = {}, rest = {};
    uint32_t cursor = 0;
    if (!verify_child_field(last, &cursor, &kind) || cursor > last.length)
        return true;
    if (slice_is(kind, "fork")) {
        struct slice path = slice_range(last, cursor, last.length);
        rest = format("panicked\t{}\t{}", path,
                      verify_child_one_line(verify_child_panic_message(printed)));
    } else if (slice_is(kind, "reached")) {
        rest = format("ended\t{}", slice_from(last, cursor));
    } else {
        return true;
    }
    int32_t file = -1;
    struct file_error open_error = {};
    if (!file_open(journal->path,
                   (struct file_options){.write = true, .append = true}, &file, &open_error)) {
        *error = open_error.text;
        return false;
    }
    struct file_error write_error = {};
    bool ok = file_write_to(file, format("{}\n", rest), &write_error);
    file_close(file);
    if (!ok) {
        *error = write_error.text;
        return false;
    }
    *noted = true;
    return true;
}

void verify_child_journal_close(struct verify_child_journal *journal) {
    if (journal->append_file >= 0) {
        file_close(journal->append_file);
        journal->append_file = -1;
    }
}

static struct slice verify_child_status_text(int32_t status) {
    if (status >= 0)
        return format("exit status {}", (uint64_t)status);
    return format("signal {}", (uint64_t)-status);
}

bool verify_child_should_isolate(void) {
    if (environment(VERIFY_CHILD_JOURNAL_ENV).some)
        return false;
#ifdef __wasm__
    return false;
#else
    return true;
#endif
}

// Run `exact --session app session-dir verify` in this C executable, drive its typed session
// protocol, and retry only after the journal proves the child ended at a fork/replay boundary.
bool verify_child_served(struct slice app, const struct json *request, void *cancel_token,
                         bool (*is_cancelled)(void *), struct cli_outcome *outcome,
                         struct slice *error) {
    *outcome = (struct cli_outcome){};
    struct slice root = {};
    struct slice temp = directory_temporary();
    struct file_error io = {};
    bool made = false;
    for (uint32_t attempt = 0; attempt < 1000; attempt++) {
        struct slice name = format("exact-verify-{}-{}-{}", (uint64_t)process_id(),
                                   (uint64_t)clock_monotonic(), attempt);
        root = path_join(temp, name);
        if (directory_make(root, &io)) {
            made = true;
            break;
        }
        if (io.kind != FILE_ALREADY_EXISTS) {
            *error = format("no directory for a walk's session: {}", io.text);
            return false;
        }
    }
    if (!made) {
        *error = TEXT("no free directory for a walk's session");
        return false;
    }
    struct slice journal_path = path_join(root, TEXT("journal"));
    struct verify_child_journal journal = {.path = journal_path, .append_file = -1};
    if (!file_open(journal_path,
                   (struct file_options){.write = true, .create_new = true}, &journal.append_file,
                   &io)) {
        *error = format("the walk's journal: {}", io.text);
        directory_remove_all(root, nullptr);
        return false;
    }
    bool ok = false;
    for (uint64_t run = 1; !ok; run++) {
        struct slice session_dir = path_join(root, format("session-{}", run));
        if (!directory_make(session_dir, &io)) {
            *error = format("{}: {}", session_dir, io.text);
            break;
        }
        struct verify_child_process process = {.pid = -1};
        if (!verify_child_process_start(app, session_dir, journal_path,
                                        request ? json_get(request, TEXT("settings")) : nullptr,
                                        &process, error))
            break;
        struct slice ready_line = {}, answered_error = {};
        struct cli_outcome answered = {};
        struct verify_child_client client = {.fd = -1};
        bool answered_ok = verify_child_process_ready(&process, &ready_line, &answered_error);
        if (answered_ok) {
            answered_ok = verify_child_client_connect(session_dir, &client, &answered_error);
            struct slice handle = {};
            if (answered_ok)
                answered_ok = verify_child_client_start(&client, request, &handle, &answered_error);
            while (answered_ok) {
                struct verify_child_wait_result waited =
                    verify_child_client_wait(&client, handle, 250);
                if (waited.kind == VERIFY_CHILD_WAIT_DONE) {
                    if (!verify_child_open_verdict(&waited.verdict, &answered, &answered_error))
                        answered_ok = false;
                    break;
                }
                if (waited.kind == VERIFY_CHILD_WAIT_MISSED
                    && !(is_cancelled && is_cancelled(cancel_token)))
                    continue;
                answered_error = waited.error;
                answered_ok = false;
            }
        } else {
            answered_error = format("the child session said `{}`", ready_line);
        }
        if (client.fd < 0) {
            struct slice connect_error = {};
            (void)verify_child_client_connect(session_dir, &client, &connect_error);
        }
        if (client.fd >= 0) {
            struct slice close_error = {};
            (void)verify_child_client_close(&client, &close_error);
            verify_child_client_disconnect(&client);
        }
        int32_t status = -1;
        struct slice wait_error = {};
        if (!verify_child_process_wait(&process, &status, &wait_error)) {
            *error = wait_error;
            break;
        }
        bool cancelled = is_cancelled && is_cancelled(cancel_token);
        if (status == 0 || cancelled) {
            if (answered_ok) {
                *outcome = answered;
                ok = true;
            } else {
                *error = answered_error;
            }
            break;
        }
        struct slice printed = {};
        (void)verify_child_process_stderr(&process, &printed);
        bool noted = false;
        if (!verify_child_note_exit(&journal, printed, &noted, error))
            break;
        if (!noted) {
            *error = format("the walk's process ended ({}) outside a fork: {}; it printed {:?}",
                            verify_child_status_text(status), answered_ok
                                ? TEXT("the child exited after answering") : answered_error,
                            printed);
            break;
        }
    }
    verify_child_journal_close(&journal);
    struct file_error ignored = {};
    directory_remove_all(root, &ignored);
    return ok;
}
