// cli/src/ops/explain.rs and diag/src/catalog.rs: `exact explain`.
#include "cli-explain.h"

// The compiler diagnostic reference. Its `### \`id\`` headings name every Contract compiler id,
// and each section below a heading is that id's entry.
static const char DIAGNOSTICS_PAGE[] = {
#embed "../../../contract/reference/DIAGNOSTICS.md" suffix(, 0)
};

static struct slice diagnostics_page(void) {
    return (struct slice){DIAGNOSTICS_PAGE, sizeof DIAGNOSTICS_PAGE - 1};
}

static struct slice member_text(const struct json *object, struct slice key) {
    const struct json *value = json_get(object, key);
    return value && value->kind == JSON_STRING ? value->string : (struct slice){};
}

static uint32_t padded_width(struct slice text, uint32_t width) {
    uint32_t characters = slice_characters(text);
    return characters < width ? width - characters : 0;
}

// ---- The Contract compiler's entries --------------------------------------------

struct compiler_body {
    struct slice id, body;
};
LIST(compiler_body_list, struct compiler_body);

// `compiler_entries` of explain.rs: the body after each `\n### \`` heading, up to its closing
// backtick.
static struct compiler_body_list compiler_bodies(void) {
    struct compiler_body_list bodies = {};
    struct slice_list pieces = slice_split(diagnostics_page(), TEXT("\n### `"));
    for (uint32_t i = 1; i < pieces.count; i++) {
        struct slice id, body;
        if (slice_split_once(pieces.at[i], TEXT("`"), &id, &body))
            PUSH(&bodies, (struct compiler_body){id, body});
    }
    return bodies;
}

struct compiler_entry {
    struct slice id, note, example, messages;
    bool has_example;
};

// A fenced block: the text after `tag` and its line end, up to the closing fence.
static bool compiler_block(struct slice body, struct slice tag, struct slice *out) {
    struct slice rest, content, text;
    if (!slice_split_once(body, tag, nullptr, &rest))
        return false;
    if (!slice_split_once(rest, TEXT("\n"), nullptr, &content))
        return false;
    if (!slice_split_once(content, TEXT("```"), &text, nullptr))
        return false;
    *out = text;
    return true;
}

static struct compiler_entry compiler_read(struct slice id, struct slice body) {
    struct compiler_entry entry = {.id = id};
    struct slice head;
    if (slice_split_once(body, TEXT("\n## "), &head, nullptr))
        body = head;
    struct slice note;
    entry.note = slice_split_once(body, TEXT("```"), &note, nullptr) ? slice_trim(note) : slice_trim(body);
    entry.has_example = compiler_block(body, TEXT("```contract"), &entry.example);
    if (!compiler_block(body, TEXT("```text"), &entry.messages))
        entry.messages = (struct slice){};
    return entry;
}

// Only a compiled example records a severity.
static bool compiler_severity(const struct compiler_entry *entry, struct slice *out) {
    if (!entry->has_example)
        return false;
    struct slice place = entry->messages, before;
    if (slice_split_once(entry->messages, TEXT("["), &before, nullptr))
        place = before;
    *out = slice_contains(place, TEXT("warning")) ? TEXT("warning") : TEXT("error");
    return true;
}

static struct json compiler_summary(const struct compiler_entry *entry) {
    struct slice severity;
    bool has_severity = compiler_severity(entry, &severity);
    struct json summary = OBJECT(
        {TEXT("id"), json_text(entry->id)}, {TEXT("layer"), json_text(TEXT("contract"))},
        {TEXT("class"), json_text(TEXT("finding"))},
        {TEXT("title"),
         json_text(has_severity ? format("Contract compiler {}", severity)
                                : TEXT("Contract compiler diagnostic"))},
        {TEXT("doc"), json_text(format("contract/reference/DIAGNOSTICS.md#{}", entry->id))});
    if (has_severity)
        json_set(&summary, TEXT("severity"), json_text(severity));
    return summary;
}

// ---- Text layout -----------------------------------------------------------------

// `indent`: two spaces before each line, with the trailing whitespace of the line removed.
static void put_indented(struct builder *out, struct slice text) {
    EACH (line, slice_lines(text)) {
        struct slice trimmed = slice_trim_end(*line);
        if (trimmed.length)
            put(out, TEXT("  "));
        put(out, trimmed);
        put_byte(out, '\n');
    }
}

static void put_fixture_text(struct builder *out, const struct fixture_file *file) {
    struct slice text = file->bytes.count ? lossy_utf8((const char *)file->bytes.at, file->bytes.count)
                                          : (struct slice){};
    if (slice_is(file->path, "command")) {
        put(out, TEXT("  $ "));
        put(out, slice_trim_end(text));
        put_byte(out, '\n');
        return;
    }
    put(out, TEXT("  --- "));
    put(out, file->path);
    put_byte(out, '\n');
    EACH (line, slice_lines(text)) {
        put(out, TEXT("  "));
        put(out, *line);
        put_byte(out, '\n');
    }
}

// `show_files`: the command line after `$`, any other file under its name.
static void put_show_files(struct builder *out, struct fixture_file_list files) {
    EACH (file, files)
        put_fixture_text(out, file);
}

static struct json fixture_files(struct fixture_file_list files) {
    struct json_list out = {};
    EACH (file, files) {
        struct slice text = file->bytes.count ? lossy_utf8((const char *)file->bytes.at, file->bytes.count)
                                              : (struct slice){};
        PUSH(&out, OBJECT({TEXT("path"), json_text(file->path)}, {TEXT("text"), json_text(text)}));
    }
    return json_array(out);
}

// ---- The diagnostic table's entries ---------------------------------------------

static struct slice class_word(enum diag_class class_) {
    switch (class_) {
    case DIAG_CLASS_FINDING:
        return TEXT("finding");
    case DIAG_CLASS_USAGE:
        return TEXT("usage");
    case DIAG_CLASS_ENVIRONMENT:
        return TEXT("environment");
    case DIAG_CLASS_INTERNAL:
        return TEXT("internal");
    }
    UNREACHABLE("diagnostic class");
}

static struct slice severity_word(enum severity severity) {
    return severity == SEVERITY_WARNING ? TEXT("warning") : TEXT("error");
}

static struct json catalog_summary(const struct diag_catalog_entry *entry) {
    return OBJECT({TEXT("id"), json_text(entry->id.name)},
                  {TEXT("layer"), json_text(entry->layer)},
                  {TEXT("class"), json_text(class_word(entry->id.class))},
                  {TEXT("severity"), json_text(severity_word(entry->id.severity))},
                  {TEXT("title"), json_text(entry->id.title)});
}

static struct cli_explain_result catalog_explain(const struct diag_catalog_entry *entry) {
    struct json detail = catalog_summary(entry);
    json_set(&detail, TEXT("rule"), json_text(entry->rule));
    json_set(&detail, TEXT("failing"), fixture_files(entry->input));
    struct json record = {};
    struct slice error = {};
    if (!json_parse(entry->record, &record, &error))
        panic(format("the table's record for {} is not JSON: {}", entry->id.name, error));
    json_set(&detail, TEXT("record"), record);
    json_set(&detail, TEXT("repaired"),
             entry->repaired.count ? fixture_files(entry->repaired) : json_null());

    struct builder text = {};
    put_format(&text, "{}: {}\n{}, {}; emitted by {}\n\n{}\n\nFailing input:\n", entry->id.name,
               entry->id.title, class_word(entry->id.class), severity_word(entry->id.severity),
               entry->layer, entry->rule);
    put_show_files(&text, entry->input);
    put(&text, TEXT("\nIts record:\n"));
    put_indented(&text, cli_render_diagnostic(&record, 0));
    put_byte(&text, '\n');
    if (entry->repaired.count) {
        put(&text, TEXT("Repaired, by its machine-applicable fix:\n"));
        put_show_files(&text, entry->repaired);
    } else {
        put(&text, TEXT("It has no machine-applicable fix: its fixes are steps to complete.\n"));
    }
    return (struct cli_explain_result){.found = true,
                                       .result = OBJECT({TEXT("entries"), JSON_LIST(detail)}),
                                       .text = built(&text)};
}

// ---- `exact explain` without an id ------------------------------------------------

static struct cli_explain_result list_all(void) {
    struct json_list entries = {};
    uint32_t width = 0;
    EACH (entry, CATALOG_ENTRIES) {
        PUSH(&entries, catalog_summary(entry));
        uint32_t characters = slice_characters(entry->id.name);
        if (characters > width)
            width = characters;
    }
    EACH (body, compiler_bodies()) {
        struct compiler_entry entry = compiler_read(body->id, body->body);
        PUSH(&entries, compiler_summary(&entry));
        uint32_t characters = slice_characters(entry.id);
        if (characters > width)
            width = characters;
    }
    struct builder text = {};
    EACH (entry, entries) {
        struct slice id = member_text(entry, TEXT("id"));
        struct slice class_ = member_text(entry, TEXT("class"));
        struct slice title = member_text(entry, TEXT("title"));
        put(&text, id);
        put_bytes(&text, ' ', padded_width(id, width));
        put(&text, TEXT("  "));
        put(&text, class_);
        put_bytes(&text, ' ', padded_width(class_, 11));
        put(&text, TEXT("  "));
        put(&text, title);
        put_byte(&text, '\n');
    }
    return (struct cli_explain_result){.found = true,
                                       .result = OBJECT({TEXT("entries"), json_array(entries)}),
                                       .text = built(&text)};
}

// ---- The entry points ------------------------------------------------------------

struct cli_explain_result cli_explain_run(bool has_target, struct slice target) {
    if (!has_target)
        return list_all();
    EACH (entry, CATALOG_ENTRIES)
        if (slice_equal(entry->id.name, target))
            return catalog_explain(entry);
    EACH (body, compiler_bodies())
        if (slice_equal(body->id, target)) {
            struct compiler_entry entry = compiler_read(body->id, body->body);
            struct json summary = compiler_summary(&entry);
            struct slice title = member_text(&summary, TEXT("title"));
            struct slice doc = member_text(&summary, TEXT("doc"));
            struct builder text = {};
            put_format(&text, "{}: {}\n", entry.id, title);
            if (entry.note.length) {
                json_set(&summary, TEXT("note"), json_text(entry.note));
                put_format(&text, "\n{}\n", entry.note);
            }
            struct slice severity;
            if (entry.has_example) {
                bool warning = compiler_severity(&entry, &severity) && slice_is(severity, "warning");
                struct slice key = warning ? TEXT("example") : TEXT("failing");
                struct slice label = warning ? TEXT("Example") : TEXT("Failing input");
                struct json file =
                    OBJECT({TEXT("path"), json_text(TEXT("app.contract"))},
                           {TEXT("text"),
                            json_text(slice_replace(entry.example, TEXT("\r\n"), TEXT("\n")))});
                json_set(&summary, key, JSON_LIST(file));
                put_format(&text, "\n{} (app.contract):\n", label);
                put_indented(&text, entry.example);
            }
            json_set(&summary, TEXT("messages"), json_texts(slice_lines(entry.messages)));
            if (entry.messages.length) {
                struct slice heading = entry.has_example
                                           ? TEXT("Its report")
                                           : TEXT("Its messages, with `…` in place of each value");
                put_format(&text, "\n{}:\n", heading);
                put_indented(&text, entry.messages);
            }
            put_format(&text, "\nReference: {}\n", doc);
            return (struct cli_explain_result){.found = true,
                                               .result = OBJECT({TEXT("entries"), JSON_LIST(summary)}),
                                               .text = built(&text)};
        }
    return (struct cli_explain_result){};
}

struct slice_list cli_explain_ids(void) {
    struct slice_list ids = {};
    EACH (entry, CATALOG_ENTRIES)
        PUSH(&ids, entry->id.name);
    EACH (body, compiler_bodies())
        PUSH(&ids, body->id);
    return ids;
}
