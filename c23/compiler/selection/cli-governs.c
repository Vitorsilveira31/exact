// cli/governs/src/cli.rs
#include "cli-governs-internal.h"

static struct slice json_command(struct slice asked);

static struct json range_json(struct diag_range range) {
    return OBJECT({TEXT("file"), json_text(range.file)}, {TEXT("start"), json_u64(range.start)},
                  {TEXT("end"), json_u64(range.end)}, {TEXT("line"), json_u64(range.line)},
                  {TEXT("column"), json_u64(range.column)});
}

static struct json explain_fix(struct slice id, struct slice title) {
    struct slice_list argv = {};
    PUSH(&argv, TEXT("exact"));
    PUSH(&argv, TEXT("explain"));
    PUSH(&argv, id);
    return cli_fix_command(title, APPLICABILITY_NONE, argv);
}

static struct cli_outcome no_record(struct slice message, struct slice actual) {
    struct json diagnostic = cli_diagnostic_new(&GOVERNS_NO_RECORD, message);
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
    json_set(&diagnostic, TEXT("expected"),
             json_text(TEXT("a directory at or above the current one whose `llp/` holds the design record")));
    json_set(&diagnostic, TEXT("actual"), json_text(actual));
    cli_diagnostic_add_fix(&diagnostic,
                           explain_fix(GOVERNS_NO_RECORD.name, TEXT("Run it inside the repository, on a path in it")));
    struct json_list findings = {};
    PUSH(&findings, diagnostic);
    return cli_outcome_refused(findings);
}

static struct slice pattern_for(struct slice path, struct slice kind) {
    struct slice before, after;
    if (slice_split_once(path, TEXT("/"), &before, &after))
        return format("{}/", before);
    if (slice_is(kind, "directory"))
        return format("{}/", path);
    return path;
}

struct json_list governs_findings(const struct governs_answer *answer, const struct governs_record *record) {
    struct json_list out = {};
    EACH (problem, record->problems) {
        struct json diagnostic = cli_diagnostic_new(&GOVERNS_MALFORMED, problem->message);
        json_set(&diagnostic, TEXT("range"), range_json(problem->range));
        json_set(&diagnostic, TEXT("lost"), json_text(TEXT("What this header declares is not read.")));
        cli_diagnostic_add_fix(&diagnostic,
                               explain_fix(GOVERNS_MALFORMED.name,
                                           TEXT("Write the header in the form llp/AGENTS.md states")));
        PUSH(&out, diagnostic);
    }
    EACH (malformed, answer->malformed) {
        struct json diagnostic = cli_diagnostic_new(&GOVERNS_MALFORMED, malformed->message);
        json_set(&diagnostic, TEXT("range"),
                 range_json(governs_range_in_text(malformed->file, (struct slice){"", 0}, 0, 0)));
        json_set(&diagnostic, TEXT("lost"), json_text(TEXT("What this file declares is not read.")));
        cli_diagnostic_add_fix(&diagnostic, explain_fix(GOVERNS_MALFORMED.name, TEXT("Correct the file")));
        PUSH(&out, diagnostic);
    }
    EACH (unknown, answer->unknown) {
        size_t n = unknown->sites.count;
        struct slice times = n == 1 ? TEXT("once") : format("{} times", n);
        struct slice message =
            format("LLP {} is cited {}, but the record has no document {}", unknown->number, times,
                   unknown->number);
        struct json diagnostic = cli_diagnostic_new(&GOVERNS_UNKNOWN_LLP, message);
        if (unknown->sites.count)
            json_set(&diagnostic, TEXT("range"), range_json(unknown->sites.at[0]));
        json_set(&diagnostic, TEXT("expected"),
                 json_text(format("a document `llp/{}-<slug>.<type>.md`, in full or as a stub", unknown->number)));
        json_set(&diagnostic, TEXT("actual"), json_text(TEXT("no document with that number")));
        cli_diagnostic_add_fix(&diagnostic,
                               explain_fix(GOVERNS_UNKNOWN_LLP.name,
                                           format("Add a stub for LLP {} with its row in the map, or correct the "
                                                  "citation",
                                                  unknown->number)));
        struct json_list related = {};
        for (uint32_t i = 1; i < unknown->sites.count; i++)
            PUSH(&related, OBJECT({TEXT("range"), range_json(unknown->sites.at[i])},
                                  {TEXT("note"), json_text(TEXT("also cited here"))}));
        json_set(&diagnostic, TEXT("related"), json_array(related));
        PUSH(&out, diagnostic);
    }
    if (!answer->documents.count) {
        struct slice shown = answer->path.length ? answer->path : TEXT(".");
        struct slice add = pattern_for(answer->path, answer->kind);
        struct json diagnostic =
            cli_diagnostic_new(&GOVERNS_UNGOVERNED, format("no LLP governs `{}`", shown));
        json_set(&diagnostic, TEXT("lost"),
                 json_text(TEXT("A change here meets no stated property and no check.")));
        json_set(&diagnostic, TEXT("expected"),
                 json_text(format("a document whose `**Governs:**` line covers `{}`", shown)));
        json_set(&diagnostic, TEXT("actual"),
                 json_text(TEXT("no `**Governs:**` line covers it or anything in it")));
        cli_diagnostic_add_fix(&diagnostic,
                               explain_fix(GOVERNS_UNGOVERNED.name,
                                           format("Add `{}` to the `**Governs:**` line of the LLP that decides it",
                                                  add)));
        PUSH(&out, diagnostic);
    }
    return out;
}

static struct slice clip(struct slice text, size_t width) {
    if (slice_characters(text) <= width)
        return text;
    size_t take = width ? width - 1 : 0;
    uint32_t at = 0;
    size_t chars = 0;
    while (at < text.length && chars < take) {
        next_code_point(text, &at);
        chars++;
    }
    struct builder out = {};
    put(&out, slice_to(text, at));
    put(&out, TEXT("…"));
    return built(&out);
}

static struct slice plural(size_t n, struct slice one, struct slice many) {
    return format("{} {}", n, n == 1 ? one : many);
}

static void put_left(struct builder *b, struct slice text, size_t width) {
    put(b, text);
    size_t count = slice_characters(text);
    if (count < width)
        put_bytes(b, ' ', (uint32_t)(width - count));
}

static void put_right(struct builder *b, struct slice text, size_t width) {
    size_t count = slice_characters(text);
    if (count < width)
        put_bytes(b, ' ', (uint32_t)(width - count));
    put(b, text);
}

struct governs_row {
    struct slice text;
    size_t entries;
};
LIST(governs_row_list, struct governs_row);

static size_t row_lines(const struct governs_row *row) {
    size_t lines = 1;
    for (uint32_t i = 0; i < row->text.length; i++)
        lines += row->text.at[i] == '\n';
    return lines;
}

struct governs_grouped_check {
    struct bool_option gate;
    struct slice command, judges;
    size_t entries;
};
LIST(governs_grouped_check_list, struct governs_grouped_check);

static struct slice_option check_stem(const struct governs_check *check) {
    struct slice_option result = {};
    uint32_t space = slice_rfind(check->command, TEXT(" "));
    if (space == NONE)
        return result;
    struct slice last = slice_from(check->command, space + 1);
    if (!slice_starts(check->command, TEXT("cargo test ")))
        return result;
    for (uint32_t i = 0; i < last.length; i++) {
        char c = last.at[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
            return result;
    }
    result.some = true;
    result.value = slice_to(check->command, space);
    return result;
}

static bool checks_gate_equal(struct bool_option a, struct bool_option b) {
    if (a.some != b.some)
        return false;
    return !a.some || a.value == b.value;
}

static struct governs_grouped_check_list grouped_checks(const struct governs_check_list *checks) {
    struct governs_grouped_check_list out = {};
    bool *done = allocate(sizeof(bool) * (checks->count ? checks->count : 1));
    for (uint32_t i = 0; i < checks->count; i++) {
        if (done[i])
            continue;
        const struct governs_check *check = &checks->at[i];
        struct slice_option stem = check_stem(check);
        struct u32_list group = {};
        if (stem.some) {
            for (uint32_t j = i; j < checks->count; j++) {
                if (done[j] || !checks_gate_equal(checks->at[j].gate, check->gate))
                    continue;
                struct slice_option other = check_stem(&checks->at[j]);
                if (other.some && slice_equal(other.value, stem.value))
                    PUSH(&group, j);
            }
        } else {
            PUSH(&group, i);
        }
        if (group.count >= 3) {
            size_t judged = 0;
            EACH (index, group)
                judged += checks->at[*index].judges.count;
            PUSH(&out, ((struct governs_grouped_check){
                           check->gate,
                           format("{} <test>, {} tests", stem.value, group.count),
                           format("judge {} properties; --json names each test", judged),
                           group.count,
                       }));
            EACH (index, group)
                done[*index] = true;
        } else {
            PUSH(&out, ((struct governs_grouped_check){
                           check->gate,
                           check->command,
                           format("judges {}", slice_join(check->judges, TEXT(", "))),
                           1,
                       }));
            done[i] = true;
        }
    }
    return out;
}

static struct slice counts_text(const struct governs_governing *doc) {
    const char *names[] = {"holds", "fails", "unmeasured"};
    struct slice_list parts = {};
    for (int s = 0; s < 3; s++) {
        size_t n = 0;
        EACH (property, doc->properties)
            if (slice_is(property->status, names[s]))
                n++;
        if (n)
            PUSH(&parts, format("{} {}", n, slice_of(names[s])));
    }
    return slice_join(parts, TEXT(", "));
}

static struct slice owner_line(const struct json *owner) {
    struct json map = json_member(owner, TEXT("map"));
    if (map.kind == JSON_STRING && slice_is(map.string, "absent"))
        return TEXT("no ownership map (owners.toml) yet");
    if (map.kind == JSON_STRING && slice_is(map.string, "malformed"))
        return TEXT("owners.toml cannot be read; see the findings");
    struct json entry = json_member(owner, TEXT("entry"));
    if (entry.kind != JSON_OBJECT)
        return TEXT("owners.toml has no entry for it");
    struct slice_list parts = {};
    EACH (member, entry.object) {
        if (member->value.kind == JSON_STRING)
            PUSH(&parts, format("{} = {}", member->key, member->value.string));
        else
            PUSH(&parts, format("{} = {}", member->key, json_print(member->value)));
    }
    return slice_join(parts, TEXT("; "));
}

static struct slice document_row(const struct governs_governing *doc) {
    struct slice note = format("via {}", clip(slice_join(doc->patterns, TEXT(", ")), 40));
    if (doc->superseded_by.count)
        note = format("{}; superseded by LLP {}", note, slice_join(doc->superseded_by, TEXT(", LLP ")));
    if (doc->properties.count)
        note = format("{} · {}", note, counts_text(doc));
    struct slice row = format("  LLP {}  {}  {}  {}", doc->number, doc->status, doc->file, note);
    if (doc->scope == GOVERNS_SCOPE_PATH)
        row = format("{}\n    {}", row, clip(doc->title, 92));
    return row;
}

static void write_section(struct builder *out, struct slice heading, const struct governs_row_list *rows,
                          size_t share, struct slice json) {
    put_format(out, "\n{}\n", heading);
    size_t total_lines = 0, total_entries = 0;
    EACH (row, *rows) {
        total_lines += row_lines(row);
        total_entries += row->entries;
    }
    size_t remaining = share - (total_lines > share ? 1 : 0);
    size_t shown = 0;
    EACH (row, *rows) {
        size_t lines = row_lines(row);
        if (lines > remaining)
            break;
        put(out, row->text);
        put_byte(out, '\n');
        remaining -= lines;
        shown += row->entries;
    }
    if (shown < total_entries)
        put_format(out, "  and {} more; `{}` lists every one\n", total_entries - shown, json);
}

static struct slice json_command(struct slice asked) {
    struct slice target = {};
    if (slice_contains(asked, TEXT("\r")) || slice_contains(asked, TEXT("\n"))) {
        struct slice escaped = slice_replace(asked, TEXT("\\"), TEXT("\\\\"));
        escaped = slice_replace(escaped, TEXT("'"), TEXT("\\'"));
        escaped = slice_replace(escaped, TEXT("\r"), TEXT("\\r"));
        escaped = slice_replace(escaped, TEXT("\n"), TEXT("\\n"));
        target = format("$'{}'", escaped);
    } else {
        struct slice_list argv = {};
        PUSH(&argv, asked);
        target = cli_render_argv(argv);
    }
    return format("exact governs {} --json", target);
}

static size_t text_lines_count(struct slice text) {
    if (!text.length)
        return 0;
    size_t lines = 0;
    for (uint32_t i = 0; i < text.length; i++)
        lines += text.at[i] == '\n';
    if (text.at[text.length - 1] != '\n')
        lines++;
    return lines;
}

struct governs_doc_ptr_list {
    const struct governs_governing **at;
    uint32_t count, room;
};

static int within_order(const void *a, const void *b) {
    const struct governs_governing *x = *(const struct governs_governing *const *)a;
    const struct governs_governing *y = *(const struct governs_governing *const *)b;
    bool x_open = false, y_open = false;
    EACH (property, x->properties)
        if (!slice_is(property->status, "holds")) {
            x_open = true;
            break;
        }
    EACH (property, y->properties)
        if (!slice_is(property->status, "holds")) {
            y_open = true;
            break;
        }
    bool x_key[2] = {!x_open, slice_is(x->status, "stub")};
    bool y_key[2] = {!y_open, slice_is(y->status, "stub")};
    for (int i = 0; i < 2; i++)
        if (x_key[i] != y_key[i])
            return x_key[i] ? 1 : -1;
    return 0;
}

static int decision_order(const void *a, const void *b) {
    const struct governs_decision *x = *(const struct governs_decision *const *)a;
    const struct governs_decision *y = *(const struct governs_decision *const *)b;
    if (x->sites != y->sites)
        return x->sites < y->sites ? 1 : -1;
    return slice_compare(x->number, y->number);
}

struct governs_section {
    struct slice heading;
    struct governs_row_list rows;
};
LIST(governs_section_list, struct governs_section);

struct governs_property_ptr_list {
    const struct governs_property_answer **at;
    uint32_t count, room;
};

struct slice governs_render(const struct governs_answer *answer, struct slice asked) {
    struct slice shown = answer->path.length ? answer->path : TEXT(".");
    struct slice json = json_command(asked);
    struct slice header =
        format("{} · {} · {} read, listed by {} · owner: {}", shown, answer->kind,
               plural(answer->files_read, TEXT("file"), TEXT("files")),
               slice_of(governs_source_word(answer->files_from)), owner_line(&answer->owner));
    struct builder out = {};
    for (uint32_t i = 0; i < header.length; i++) {
        char c = header.at[i];
        put_byte(&out, c == '\r' || c == '\n' ? ' ' : c);
    }
    put_byte(&out, '\n');

    struct governs_section_list sections = {};
    struct governs_property_ptr_list properties = {};
    const struct slice scope_headings[] = {TEXT("Governed by"), TEXT("Governing part of it")};
    for (int scope = 0; scope < 2; scope++) {
        struct governs_doc_ptr_list docs = {};
        EACH (doc, answer->documents)
            if ((int)doc->scope == scope)
                PUSH(&docs, doc);
        if (scope == (int)GOVERNS_SCOPE_WITHIN)
            SORT(&docs, within_order);
        if (docs.count) {
            struct governs_row_list rows = {};
            EACH (doc, docs)
                PUSH(&rows, ((struct governs_row){document_row(*doc), 1}));
            PUSH(&sections, ((struct governs_section){scope_headings[scope], rows}));
        }
        EACH (doc, docs)
            EACH (property, (*doc)->properties)
                PUSH(&properties, property);
    }
    if (properties.count)
        put_format(&out, "  `{}` lists every property, with its statement and check\n", json);
    struct governs_property_ptr_list open = {};
    EACH (property, properties)
        if (!slice_is((*property)->status, "holds"))
            PUSH(&open, *property);
    if (open.count) {
        size_t width = 0;
        EACH (property, open)
            if ((*property)->id.length > width)
                width = (*property)->id.length;
        struct governs_row_list rows = {};
        EACH (property, open) {
            const struct governs_property_answer *p = *property;
            struct builder row = {};
            put(&row, TEXT("  "));
            put_left(&row, p->id, width);
            put(&row, TEXT("  "));
            put_left(&row, p->status, 10);
            put(&row, TEXT("  "));
            put(&row, clip(p->statement, 96 > width ? 96 - width : 0));
            PUSH(&rows, ((struct governs_row){built(&row), 1}));
        }
        PUSH(&sections, ((struct governs_section){TEXT("Open properties"), rows}));
    }
    size_t sites = 0;
    EACH (decision, answer->decisions)
        sites += decision->sites;
    struct slice decisions_heading = format("Decisions cited: {}, {}",
                                            plural(answer->decisions.count, TEXT("document"), TEXT("documents")),
                                            plural(sites, TEXT("site"), TEXT("sites")));
    struct governs_decision_ptr_list {
        const struct governs_decision **at;
        uint32_t count, room;
    } by_sites = {};
    EACH (decision, answer->decisions)
        PUSH(&by_sites, decision);
    SORT(&by_sites, decision_order);
    struct governs_row_list decision_rows = {};
    EACH (decision, by_sites) {
        const struct governs_decision *d = *decision;
        struct slice cited = clip(slice_join(d->sections, TEXT(", ")), 24);
        struct builder row = {};
        put(&row, TEXT("  LLP "));
        put_left(&row, d->number, 12);
        put(&row, TEXT(" "));
        put_left(&row, d->status, 4);
        put(&row, TEXT("  "));
        put_right(&row, plural(d->sites, TEXT("site"), TEXT("sites")), 10);
        put(&row, TEXT("  "));
        put_left(&row, cited, 24);
        put(&row, TEXT("  "));
        put(&row, clip(d->title, 54));
        PUSH(&decision_rows, ((struct governs_row){built(&row), 1}));
    }
    PUSH(&sections, ((struct governs_section){decisions_heading, decision_rows}));
    if (answer->checks.count) {
        struct governs_grouped_check_list grouped = grouped_checks(&answer->checks);
        struct governs_row_list rows = {};
        EACH (group, grouped) {
            struct slice gate = group->gate.some ? (group->gate.value ? TEXT("gate") : TEXT("hourly"))
                                                  : TEXT("-");
            struct builder row = {};
            put(&row, TEXT("  "));
            put_left(&row, gate, 6);
            put(&row, TEXT("  "));
            put(&row, clip(group->command, 70));
            put(&row, TEXT("  · "));
            put(&row, clip(group->judges, 60));
            PUSH(&rows, ((struct governs_row){built(&row), group->entries}));
        }
        PUSH(&sections, ((struct governs_section){TEXT("Checks"), rows}));
    }

    size_t count = sections.count;
    size_t headings = 0;
    EACH (section, sections) {
        size_t split_lines = 1;
        for (uint32_t i = 0; i < section->heading.length; i++)
            split_lines += section->heading.at[i] == '\n';
        headings += 1 + split_lines;
    }
    size_t used = text_lines_count(built(&out)) + headings;
    if (used > 40 || (40 - used) / count < 3)
        panic(TEXT("each governs section needs room for a titled row and an omission count"));
    size_t available = 40 - used;
    for (uint32_t i = 0; i < count; i++) {
        struct governs_section *section = &sections.at[i];
        size_t share = available / count + (i < available % count ? 1 : 0);
        write_section(&out, section->heading, &section->rows, share, json);
    }
    return built(&out);
}

struct cli_outcome cli_governs_run(struct slice_option target, struct slice cwd) {
    struct slice arg = target.some ? target.value : TEXT(".");
    struct slice_option root = governs_find_root(cwd);
    if (!root.some)
        return no_record(TEXT("no directory at or above the current one holds `llp/`"),
                         TEXT("no `llp/` at or above the current directory"));
    struct governs_record record = {};
    struct slice error = {};
    if (!governs_record_read(root.value, &record, &error))
        return no_record(format("the record in `llp/` cannot be read: {}", error), TEXT("an unreadable `llp/`"));
    if (!record.documents.count && !record.problems.count)
        return no_record(TEXT("`llp/` holds no design documents"), TEXT("no file `llp/NNNN-slug.type.md`"));
    struct slice_option path = governs_relative(root.value, cwd, arg);
    if (!path.some)
        return no_record(format("`{}` lies outside the repository whose record answers here", arg),
                         TEXT("a path outside the repository"));
    struct governs_answer answer = governs_answer_for(root.value, &record, path.value);
    struct json_list findings = governs_findings(&answer, &record);
    struct cli_outcome outcome = cli_outcome_new(governs_answer_json(&answer), governs_render(&answer, arg));
    outcome.findings = findings;
    return outcome;
}
