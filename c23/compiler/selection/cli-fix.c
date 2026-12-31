// cli/src/ops/fix.rs: `exact fix` applies the machine-applicable edits of a file of records.
//
// The run is refused whole only when there is nothing to enumerate: the records file cannot be
// read as records. Otherwise every edit of every record, consequences included, becomes an item;
// each file is decided on its own, its items together; and the result is derived from the items
// and the records.
#include "cli-fix.h"
#include <stdio.h>

#define CLI_FIX_RECORDS_LIMIT (16u * 1024u * 1024u)

struct path_entry {
    struct slice written;
    struct slice identity;
};
LIST(cli_fix_path_list, struct path_entry);

struct edit_ref {
    uint32_t record;
    struct diag_fix *fix;
    struct diag_file_edit *edit;
    uint32_t path;
};
LIST(cli_fix_edit_ref_list, struct edit_ref);
LIST(cli_fix_edit_pointer_list, const struct diag_file_edit *);

struct cli_fix_group {
    struct slice identity;
    struct cli_fix_edit_pointer_list batch;
    bool decided;
    struct cli_fix_outcome outcome;
};
LIST(cli_fix_group_list, struct cli_fix_group);

static struct diag_diagnostic malformed(struct slice path, struct slice message, struct diag_range_option range) {
    struct diag_diagnostic d = cli_fix_diagnostic_new(&FIX_RECORDS_MALFORMED, message);
    d.lost = (struct slice_option){true, TEXT("No file was changed.")};
    d.expected = (struct slice_option){
        true, TEXT("a result envelope from `exact <verb> --json`, or a JSON array of diagnostic records")};
    PUSH(&d.fixes, cli_fix_help_step(TEXT("See what `fix` reads")));
    if (range.some)
        d.range = range;
    else
        d.actual = (struct slice_option){true, format("`{}`", path)};
    return d;
}

static bool invalid(struct slice path, struct slice message, struct diag_diagnostic *refusal) {
    *refusal = malformed(path, message, (struct diag_range_option){});
    return false;
}

// The length of the first `lines` lines of the text, each with its newline, or all of it.
static size_t lines_length(struct slice text, uint64_t lines) {
    if (!lines) return 0;
    uint64_t found = 0;
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] == '\n' && ++found == lines) return (size_t)i + 1;
    return text.length;
}

static bool parse_records(struct slice path, struct slice bytes, struct cli_fix_records *out,
                          struct diag_diagnostic *refusal) {
    struct json value = {};
    struct slice error = {};
    if (!cli_fix_json_parse(bytes, &value, &error)) {
        struct slice text = lossy_utf8(bytes.at, bytes.length);
        struct slice message = error, suffix = {};
        uint64_t line = 0, column = 0;
        if (slice_rsplit_once(error, TEXT(" at line "), &message, &suffix)) {
            struct slice line_text, column_text;
            if (!slice_split_once(suffix, TEXT(" column "), &line_text, &column_text) ||
                !slice_u64(line_text, &line) || !slice_u64(column_text, &column))
                line = column = 0;
        }
        size_t offset = lines_length(text, line > 0 ? line - 1 : 0) + (column > 0 ? (size_t)(column - 1) : 0);
        offset = offset > text.length ? text.length : offset;
        struct diag_range range = cli_fix_range_in_text(path, text, offset, offset);
        *refusal =
            malformed(path, format("`{}` is not JSON: {}", path, message), (struct diag_range_option){true, range});
        return false;
    }
    struct json_list items = {};
    bool has_producer = false;
    struct slice_list producer = {};
    if (value.kind == JSON_ARRAY) {
        items = value.array;
    } else if (value.kind == JSON_OBJECT) {
        const struct json *findings = json_get(&value, TEXT("findings"));
        if (!findings || findings->kind != JSON_ARRAY)
            return invalid(path, format("`{}` is an object without `findings`", path), refusal);
        items = findings->array;
        const struct json *receipt = json_get(&value, TEXT("receipt"));
        const struct json *argv =
            receipt && receipt->kind == JSON_OBJECT ? json_get(receipt, TEXT("argv")) : nullptr;
        if (argv && argv->kind == JSON_ARRAY) {
            struct slice_list argv_words = {};
            bool all_text = true;
            EACH (word, argv->array) {
                if (word->kind != JSON_STRING) {
                    all_text = false;
                    break;
                }
                PUSH(&argv_words, word->string);
            }
            if (all_text) {
                has_producer = true;
                producer = argv_words;
            }
        }
    } else {
        return invalid(path, format("`{}` is neither an envelope nor an array", path), refusal);
    }
    for (uint32_t i = 0; i < items.count; i++) {
        struct diag_diagnostic record = {};
        struct slice reason = {};
        if (!cli_fix_record_read(&items.at[i], &record, &reason)) {
            *refusal = malformed(path, format("record {} of `{}` is not a record: {}", i, path, reason),
                                 (struct diag_range_option){});
            return false;
        }
        PUSH(&out->records, record);
    }
    out->has_producer = has_producer;
    out->producer = producer;
    return true;
}

// The range of the target's word on the command line, as `ops::target_at` gives it: the last word
// equal to the target from the third on, or the last word when none is.
static struct diag_range target_range(struct slice_list argv, struct slice target) {
    struct slice text = slice_join(argv, TEXT(" "));
    if (!argv.count) return cli_fix_range_in_text(TEXT("command"), text, 0, 0);
    uint32_t last = argv.count - 1;
    uint32_t at = last;
    if (argv.count >= 3)
        for (uint32_t i = 2; i <= last; i++)
            if (slice_equal(argv.at[i], target)) at = i;
    uint32_t start = 0;
    for (uint32_t i = 0; i < at; i++)
        start += argv.at[i].length + 1;
    return cli_fix_range_in_text(TEXT("command"), text, start, start + argv.at[at].length);
}

static bool read_file_limited(struct slice path, struct u8_list *out, struct slice *detail) {
    struct file_error error = {};
    if (!file_read(path, out, &error)) {
        *detail = cli_fix_io_detail(&error);
        return false;
    }
    if (out->count > CLI_FIX_RECORDS_LIMIT) {
        *detail = format("input exceeds {} byte limit", (uint64_t)CLI_FIX_RECORDS_LIMIT);
        return false;
    }
    return true;
}

static bool read_stdin_limited(struct slice *out, struct slice *detail) {
    struct u8_list bytes = {};
    while (bytes.count <= CLI_FIX_RECORDS_LIMIT) {
        uint8_t block[8192];
        size_t want = CLI_FIX_RECORDS_LIMIT + 1 - bytes.count;
        size_t got = fread(block, 1, want > sizeof block ? sizeof block : want, stdin);
        if (!got) {
            if (ferror(stdin)) {
                struct file_error failure = file_error_last();
                *detail = cli_fix_io_detail(&failure);
                return false;
            }
            break;
        }
        struct u8_list chunk = {block, (uint32_t)got, (uint32_t)got};
        EXTEND(&bytes, chunk);
    }
    if (bytes.count > CLI_FIX_RECORDS_LIMIT) {
        *detail = format("input exceeds {} byte limit", (uint64_t)CLI_FIX_RECORDS_LIMIT);
        return false;
    }
    *out = text_of_bytes(bytes);
    return true;
}

// Reads the records file (or standard input when `path == "-"`), or refuses the run with the reason.
static bool read_records(const struct cli_fix_request *request, struct slice path, struct cli_fix_records *out,
                         struct diag_diagnostic *refusal) {
    bool from_stdin = slice_is(path, "-");
    struct u8_list bytes = {};
    struct slice text = {};
    struct slice detail = {};
    bool ok = from_stdin ? read_stdin_limited(&text, &detail)
                         : read_file_limited(path_join(request->cwd, path), &bytes, &detail);
    if (!ok) {
        struct diag_range range = target_range(request->argv, path);
        struct slice message = from_stdin ? TEXT("cannot read stdin") : format("cannot read `{}`", path);
        struct diag_diagnostic d = malformed(path, message, (struct diag_range_option){true, range});
        d.actual = (struct slice_option){true, detail};
        *refusal = d;
        return false;
    }
    return parse_records(path, from_stdin ? text : text_of_bytes(bytes), out, refusal);
}

// What a path names: the file it resolves to, or, when it resolves to nothing, the path without
// `.` parts.
static struct slice identity(struct slice cwd, struct slice written) {
    struct slice joined = path_join(cwd, written);
    struct slice canonical = {};
    if (path_canonical(joined, &canonical, nullptr)) return canonical;
    return path_of(path_components(joined));
}

// Visits records depth first, then their fixes and each fix's files. Resolves each spelling once
// before writing any file. Decides each file at its first machine-applicable edit and skips the
// edits that need a reader.
static struct cli_fix_item_list decide(struct cli_fix_record_list records, struct slice cwd, bool dry_run) {
    struct cli_fix_path_list paths = {};
    struct cli_fix_edit_ref_list edits = {};
    for (uint32_t r = 0; r < records.count; r++) {
        struct diag_diagnostic *d = records.at[r];
        EACH (fix, d->fixes) {
            if (fix->action.kind != DIAG_ACTION_EDIT) continue;
            EACH (edit, fix->action.edit.files) {
                uint32_t path_index = NONE;
                for (uint32_t p = 0; p < paths.count && path_index == NONE; p++)
                    if (slice_equal(paths.at[p].written, edit->file)) path_index = p;
                if (path_index == NONE) {
                    PUSH(&paths, ((struct path_entry){edit->file, identity(cwd, edit->file)}));
                    path_index = paths.count - 1;
                }
                PUSH(&edits, ((struct edit_ref){r, fix, edit, path_index}));
            }
        }
    }

    struct cli_fix_group_list groups = {};
    EACH (ref, edits) {
        if (ref->fix->applicability != APPLICABILITY_MACHINE_APPLICABLE) continue;
        struct slice path = paths.at[ref->path].identity;
        struct cli_fix_group *group = nullptr;
        EACH (candidate, groups)
            if (!group && path_same(candidate->identity, path)) group = candidate;
        if (!group) {
            PUSH(&groups, ((struct cli_fix_group){.identity = path}));
            group = &groups.at[groups.count - 1];
        }
        PUSH(&group->batch, ref->edit);
    }

    struct cli_fix_item_list items = {};
    EACH (ref, edits) {
        struct path_entry entry = paths.at[ref->path];
        struct cli_fix_item item = {.record = ref->record,
                                    .fix = ref->fix,
                                    .edit = ref->edit,
                                    .file = {entry.written, entry.identity}};
        if (ref->fix->applicability == APPLICABILITY_MACHINE_APPLICABLE) {
            struct cli_fix_group *group = nullptr;
            EACH (candidate, groups)
                if (!group && path_same(candidate->identity, entry.identity)) group = candidate;
            if (!group) UNREACHABLE("the edit was grouped above");
            if (!group->decided) {
                group->outcome =
                    cli_fix_decide_file(entry.identity, group->batch.at, group->batch.count, dry_run);
                group->decided = true;
            }
            item.outcome = group->outcome;
        } else {
            item.outcome = (struct cli_fix_outcome){
                .kind = CLI_FIX_OUTCOME_SKIPPED,
                .reason = {&FIX_NOT_MACHINE_APPLICABLE, cli_fix_applicability_text(ref->fix->applicability)}};
        }
        PUSH(&items, item);
    }
    return items;
}

static void append_every(struct cli_fix_record_list *out, struct diag_diagnostic *d) {
    PUSH(out, d);
    EACH (child, d->consequences) append_every(out, child);
}

void cli_fix_run(const struct cli_fix_request *request, struct cli_fix_result *out) {
    *out = (struct cli_fix_result){};
    struct cli_fix_records records = {};
    struct diag_diagnostic refusal = {};
    if (!read_records(request, request->target, &records, &refusal)) {
        out->refused = true;
        out->result = json_null();
        PUSH(&out->findings, refusal);
        return;
    }
    struct cli_fix_record_list all = {};
    EACH (record, records.records) append_every(&all, record);
    struct cli_fix_item_list items = decide(all, request->cwd, request->dry_run);
    struct cli_fix_row_list rows = cli_fix_rows(&items);
    out->result = cli_fix_result_json(&items, &rows, all, request->dry_run);
    out->text = cli_fix_text(&items, &rows);
    struct cli_fix_producer producer = {records.has_producer, records.producer};
    out->findings = cli_fix_findings(&items, &rows, all, producer);
    out->next = cli_fix_next_of(all);
    out->artifacts = cli_fix_artifacts(&rows);
}
