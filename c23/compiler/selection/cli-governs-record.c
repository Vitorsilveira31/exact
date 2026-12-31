// cli/governs/src/record.rs
#include "cli-governs-internal.h"

static const struct slice LABELS[] = {
    TEXT("Type"), TEXT("Status"), TEXT("Systems"), TEXT("Related"), TEXT("Scope"),
    TEXT("Source"), TEXT("Governs"), TEXT("Supersedes"), TEXT("Superseded by"),
};
#define LABEL_COUNT (sizeof LABELS / sizeof *LABELS)
static const struct slice TYPES[] = {
    TEXT("rfc"), TEXT("spec"), TEXT("research"), TEXT("plan"), TEXT("principle"), TEXT("explainer"),
};
#define TYPE_COUNT (sizeof TYPES / sizeof *TYPES)

const char *governs_status_word(enum governs_status status) {
    switch (status) {
    case GOVERNS_STATUS_HOLDS: return "holds";
    case GOVERNS_STATUS_FAILS: return "fails";
    case GOVERNS_STATUS_UNMEASURED: return "unmeasured";
    }
    UNREACHABLE("status");
}

static bool is_char_boundary(struct slice text, size_t at) {
    return at == text.length || (at < text.length && ((unsigned char)text.at[at] & 0xc0) != 0x80);
}

struct diag_range governs_range_in_text(struct slice file, struct slice text, size_t start, size_t end) {
    size_t clamp_start = start > text.length ? text.length : start;
    while (!is_char_boundary(text, clamp_start))
        clamp_start--;
    size_t clamp_end = end > text.length ? text.length : end;
    while (!is_char_boundary(text, clamp_end))
        clamp_end--;
    struct slice before = slice_to(text, (uint32_t)clamp_start);
    size_t line = 1;
    for (size_t i = 0; i < before.length; i++)
        line += before.at[i] == '\n';
    uint32_t line_start = slice_rfind(before, TEXT("\n"));
    line_start = line_start == NONE ? 0 : line_start + 1;
    size_t column = slice_characters(slice_from(before, line_start)) + 1;
    if (clamp_end < clamp_start)
        clamp_end = clamp_start;
    return (struct diag_range){file, clamp_start, clamp_end, line, column};
}

static size_t line_start_offset(struct slice text, size_t line) {
    size_t start = 0, segments = 0;
    while (segments < line - 1 && start < text.length) {
        uint32_t found = slice_find(text, TEXT("\n"), (uint32_t)start);
        if (found == NONE)
            start = text.length;
        else
            start = (size_t)found + 1;
        segments++;
    }
    if (start > text.length)
        start = text.length;
    return start;
}

static void add_problem(struct governs_problem_list *problems, struct slice file, struct slice text,
                        size_t line, struct slice message) {
    size_t start = line_start_offset(text, line ? line : 1);
    uint32_t found = slice_find(text, TEXT("\n"), (uint32_t)start);
    size_t end = found == NONE ? text.length : (size_t)found;
    PUSH(problems, ((struct governs_problem){governs_range_in_text(file, text, start, end), message}));
}

bool governs_is_number(struct slice text) {
    struct slice_list parts = slice_split(text, TEXT("."));
    if (!parts.count)
        return false;
    struct slice first = parts.at[0];
    if (first.length != 4)
        return false;
    for (uint32_t i = 0; i < 4; i++)
        if (!is_digit(first.at[i]))
            return false;
    for (uint32_t p = 1; p < parts.count; p++) {
        struct slice part = parts.at[p];
        if (part.length != 3)
            return false;
        for (uint32_t i = 0; i < 3; i++)
            if (!is_digit(part.at[i]))
                return false;
    }
    return true;
}

static bool is_slug(struct slice text) {
    if (!text.length)
        return false;
    struct slice_list parts = slice_split(text, TEXT("-"));
    EACH (part, parts) {
        if (!part->length)
            return false;
        for (uint32_t i = 0; i < part->length; i++) {
            char c = part->at[i];
            if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')))
                return false;
        }
    }
    return true;
}

bool governs_pattern_is_dir(const struct governs_pattern *pattern) {
    return pattern->text.length && pattern->text.at[pattern->text.length - 1] == '/';
}

bool governs_pattern_contains(const struct governs_pattern *pattern, struct slice path) {
    if (governs_pattern_is_dir(pattern)) {
        struct slice dir = slice_to(pattern->text, pattern->text.length - 1);
        return slice_equal(path, dir) || slice_starts(path, pattern->text);
    }
    return slice_equal(path, pattern->text);
}

bool governs_pattern_within(const struct governs_pattern *pattern, struct slice path) {
    struct slice inner = pattern->text;
    while (inner.length && inner.at[inner.length - 1] == '/')
        inner.length--;
    if (slice_equal(inner, path))
        return false;
    if (!path.length)
        return true;
    if (!slice_starts(inner, path))
        return false;
    return inner.length == path.length || inner.at[path.length] == '/';
}

static bool type_known(struct slice type) {
    for (size_t i = 0; i < TYPE_COUNT; i++)
        if (slice_equal(type, TYPES[i]))
            return true;
    return false;
}

static struct slice join_literal(struct slice_list list) {
    return slice_join(list, TEXT(", "));
}

static struct slice_list type_names(void) {
    struct slice_list out = {};
    for (size_t i = 0; i < TYPE_COUNT; i++)
        PUSH(&out, TYPES[i]);
    return out;
}

static struct slice_list label_names(void) {
    struct slice_list out = {};
    for (size_t i = 0; i < LABEL_COUNT; i++)
        PUSH(&out, LABELS[i]);
    return out;
}

static struct slice_list backticked(struct slice value, struct slice file, struct slice text, size_t line,
                                    struct governs_problem_list *problems) {
    struct slice_list out = {};
    struct slice_list items = slice_split(value, TEXT(","));
    EACH (item, items) {
        struct slice trimmed = slice_trim(*item);
        bool ok = trimmed.length >= 2 && trimmed.at[0] == '`' && trimmed.at[trimmed.length - 1] == '`';
        if (ok) {
            struct slice inner = slice_range(trimmed, 1, trimmed.length - 1);
            ok = inner.length && !slice_contains(inner, TEXT("`"));
            if (ok) {
                PUSH(&out, inner);
                continue;
            }
        }
        add_problem(problems, file, text, line, format("`{}` is not one backticked item", trimmed));
    }
    return out;
}

static struct governs_pattern_list parse_governs(struct slice value, struct slice file, struct slice text,
                                                  size_t line, struct governs_problem_list *problems) {
    struct governs_pattern_list out = {};
    struct slice_list items = backticked(value, file, text, line, problems);
    EACH (item, items) {
        struct slice original = *item;
        struct slice body = original;
        if (body.length && body.at[body.length - 1] == '/')
            body.length--;
        bool bad = original.length && original.at[0] == '/';
        for (uint32_t i = 0; i < original.length && !bad; i++) {
            char c = original.at[i];
            bad = c == '\\' || c == '*' || c == '?' || c == '[' || c == ' ';
        }
        if (!bad) {
            struct slice_list parts = slice_split(body, TEXT("/"));
            EACH (part, parts)
                if (!part->length || slice_is(*part, ".") || slice_is(*part, "..")) {
                    bad = true;
                    break;
                }
        }
        if (bad) {
            add_problem(problems, file, text, line,
                        format("`{}` is not a path from the repository's root: a file, or a directory ending "
                               "in `/`, with no glob, `.` or `..`",
                               original));
            continue;
        }
        bool duplicate = false;
        EACH (existing, out)
            if (slice_equal(existing->text, original)) {
                duplicate = true;
                break;
            }
        if (duplicate) {
            add_problem(problems, file, text, line, format("`{}` is listed twice", original));
            continue;
        }
        PUSH(&out, ((struct governs_pattern){original, line}));
    }
    return out;
}

static struct slice_list parse_numbers(struct slice value, struct slice label, struct slice file,
                                       struct slice text, size_t line, struct governs_problem_list *problems) {
    struct slice_list out = {};
    struct slice_list items = slice_split(value, TEXT(","));
    EACH (item, items) {
        struct slice trimmed = slice_trim(*item);
        bool valid = false;
        struct slice number = {};
        if (slice_starts(trimmed, TEXT("LLP "))) {
            number = slice_from(trimmed, 4);
            valid = governs_is_number(number);
        }
        if (valid) {
            PUSH(&out, number);
        } else {
            add_problem(problems, file, text, line,
                        format("`**{}:**` takes `LLP <number>` items; `{}` is not one", label, trimmed));
        }
    }
    return out;
}

struct cells_result {
    bool some;
    struct slice cells[4];
    uint32_t count;
};

static struct cells_result parse_cells(struct slice line) {
    struct cells_result result = {};
    struct slice trimmed = slice_trim(line);
    if (trimmed.length < 2 || trimmed.at[0] != '|' || trimmed.at[trimmed.length - 1] != '|')
        return result;
    struct slice inner = slice_range(trimmed, 1, trimmed.length - 1);
    struct slice_list parts = slice_split(inner, TEXT("|"));
    EACH (part, parts) {
        if (result.count < 4)
            result.cells[result.count] = slice_trim(*part);
        result.count++;
    }
    result.some = true;
    return result;
}

static void parse_properties(struct slice_list lines, size_t start, struct slice number, struct slice file,
                             struct slice text, struct governs_problem_list *problems,
                             struct governs_property_list *out) {
    size_t i = start;
    while (i < lines.count && !slice_trim(lines.at[i]).length)
        i++;
    struct cells_result header = {};
    if (i < lines.count)
        header = parse_cells(lines.at[i]);
    bool valid_header = header.some && header.count == 4 && slice_is(header.cells[0], "Id")
                        && slice_is(header.cells[1], "Statement") && slice_is(header.cells[2], "Check")
                        && slice_is(header.cells[3], "Status");
    if (!valid_header) {
        add_problem(problems, file, text, i + 1,
                    TEXT("the table's header must be `| Id | Statement | Check | Status |`"));
        return;
    }
    struct cells_result separator = {};
    if (i + 1 < lines.count)
        separator = parse_cells(lines.at[i + 1]);
    bool valid_separator = separator.some && separator.count == 4;
    if (valid_separator)
        for (int k = 0; k < 4 && valid_separator; k++) {
            if (!separator.cells[k].length)
                valid_separator = false;
            for (uint32_t j = 0; j < separator.cells[k].length && valid_separator; j++)
                if (separator.cells[k].at[j] != '-' && separator.cells[k].at[j] != ':')
                    valid_separator = false;
        }
    if (!valid_separator) {
        add_problem(problems, file, text, i + 2,
                    TEXT("the header must be followed by `|---|---|---|---|`"));
        return;
    }
    i += 2;
    while (i < lines.count && slice_starts(slice_trim_start(lines.at[i]), TEXT("|"))) {
        size_t line_number = i + 1;
        struct cells_result row = parse_cells(lines.at[i]);
        if (!row.some) {
            row = (struct cells_result){};
        }
        i++;
        if (row.count != 4) {
            add_problem(problems, file, text, line_number,
                        format("a row has 4 cells, not {}; a cell holds no `|`", row.count));
            continue;
        }
        struct slice id = {};
        bool id_ok = false;
        struct slice raw_id = row.cells[0];
        if (raw_id.length >= 2 && raw_id.at[0] == '`' && raw_id.at[raw_id.length - 1] == '`') {
            id = slice_range(raw_id, 1, raw_id.length - 1);
            struct slice before, slug;
            if (slice_split_once(id, TEXT("/"), &before, &slug) && slice_equal(before, number)
                && is_slug(slug))
                id_ok = true;
        }
        if (!id_ok) {
            add_problem(problems, file, text, line_number,
                        format("{} is not a backticked id `{}/<slug>`, its slug in lowercase, digits and `-`",
                               raw_id, number));
            continue;
        }
        bool duplicate = false;
        EACH (existing, *out)
            if (slice_equal(existing->id, id)) {
                duplicate = true;
                break;
            }
        if (duplicate) {
            add_problem(problems, file, text, line_number, format("`{}` is declared twice", id));
            continue;
        }
        enum governs_status status;
        if (slice_is(row.cells[3], "holds"))
            status = GOVERNS_STATUS_HOLDS;
        else if (slice_is(row.cells[3], "fails"))
            status = GOVERNS_STATUS_FAILS;
        else if (slice_is(row.cells[3], "unmeasured"))
            status = GOVERNS_STATUS_UNMEASURED;
        else {
            add_problem(problems, file, text, line_number,
                        format("`{}`: status `{}` is not holds, fails or unmeasured", id, row.cells[3]));
            continue;
        }
        struct slice_option check = {};
        if (slice_is(row.cells[2], "—") && status == GOVERNS_STATUS_UNMEASURED) {
            check.some = false;
        } else if (slice_is(row.cells[2], "—")) {
            add_problem(problems, file, text, line_number,
                        format("`{}` has status {} but names no check", id, slice_of(governs_status_word(status))));
            continue;
        } else {
            struct slice cell = row.cells[2];
            bool valid = cell.length >= 2 && cell.at[0] == '`' && cell.at[cell.length - 1] == '`';
            if (valid) {
                struct slice command = slice_range(cell, 1, cell.length - 1);
                if (slice_trim(command).length && !slice_contains(command, TEXT("`"))) {
                    check.some = true;
                    check.value = command;
                } else {
                    valid = false;
                }
            }
            if (!valid) {
                add_problem(problems, file, text, line_number,
                            format("`{}`: the check must be one backticked command, or `—`", id));
                continue;
            }
        }
        if (!row.cells[1].length) {
            add_problem(problems, file, text, line_number, format("`{}` has no statement", id));
            continue;
        }
        PUSH(out, ((struct governs_property){id, row.cells[1], check, status, line_number}));
    }
    while (i < lines.count && !slice_starts(lines.at[i], TEXT("## "))) {
        if (slice_trim(lines.at[i]).length) {
            add_problem(problems, file, text, i + 1, TEXT("the Properties section holds only its table"));
            break;
        }
        i++;
    }
}

static bool parse_document(struct slice file, struct slice text, struct governs_document *out,
                           struct governs_problem_list *problems) {
    struct slice_list lines = slice_lines(text);
    struct slice name = file;
    uint32_t slash = slice_rfind(file, TEXT("/"));
    if (slash != NONE)
        name = slice_from(file, slash + 1);
    bool name_ok = false;
    struct slice number = {};
    struct slice dash_before, dash_after;
    if (slice_split_once(name, TEXT("-"), &dash_before, &dash_after)) {
        struct slice trimmed_md;
        if (slice_ends(dash_after, TEXT(".md"))) {
            trimmed_md = slice_to(dash_after, dash_after.length - 3);
            struct slice slug, type;
            if (slice_rsplit_once(trimmed_md, TEXT("."), &slug, &type) && governs_is_number(dash_before)
                && is_slug(slug) && type_known(type)) {
                number = dash_before;
                name_ok = true;
            }
        }
    }
    if (!name_ok) {
        add_problem(problems, file, text, 1,
                    format("`{}` is not `NNNN[.NNN]-slug.type.md` with a type of {}", name,
                           join_literal(type_names())));
        return false;
    }
    struct slice_option title = {};
    if (lines.count) {
        struct slice first = lines.at[0], rest;
        if (slice_strip_prefix(first, TEXT("# LLP "), &rest)) {
            struct slice head, tail;
            if (slice_split_once(rest, TEXT(": "), &head, &tail) && slice_equal(head, number)) {
                title.some = true;
                title.value = slice_trim(tail);
            }
        }
    }
    if (!title.some) {
        add_problem(problems, file, text, 1, format("the first line must be `# LLP {}: <title>`", number));
        return false;
    }
    struct governs_document doc = {
        .number = number,
        .file = file,
        .title = title.value,
    };
    bool seen[LABEL_COUNT] = {};
    size_t i = 1;
    while (i < lines.count && !slice_starts(lines.at[i], TEXT("## "))) {
        struct slice line = lines.at[i];
        i++;
        struct slice rest;
        if (!slice_strip_prefix(line, TEXT("**"), &rest))
            continue;
        struct slice label, value;
        if (!slice_split_once(rest, TEXT(":**"), &label, &value)) {
            add_problem(problems, file, text, i,
                        format("`{}` is not a header line `**Label:** value`: the colon closes the label, "
                               "inside the bold",
                               slice_trim_end(line)));
            continue;
        }
        size_t label_index = LABEL_COUNT;
        for (size_t k = 0; k < LABEL_COUNT; k++)
            if (slice_equal(LABELS[k], label)) {
                label_index = k;
                break;
            }
        if (label_index == LABEL_COUNT) {
            add_problem(problems, file, text, i,
                        format("`**{}:**` is not a header label; the labels are {}", label, join_literal(label_names())));
            continue;
        }
        if (seen[label_index]) {
            add_problem(problems, file, text, i, format("`**{}:**` appears twice", label));
            continue;
        }
        seen[label_index] = true;
        value = slice_trim(value);
        if (slice_is(label, "Status")) {
            doc.stated = value;
            doc.stub = slice_starts(value, TEXT("Stub"));
        } else if (slice_is(label, "Governs")) {
            doc.governs = parse_governs(value, file, text, i, problems);
        } else if (slice_is(label, "Supersedes")) {
            doc.supersedes = parse_numbers(value, label, file, text, i, problems);
        } else if (slice_is(label, "Superseded by")) {
            doc.superseded_by = parse_numbers(value, label, file, text, i, problems);
        }
    }
    for (size_t k = 0; k < LABEL_COUNT; k++)
        if ((slice_is(LABELS[k], "Type") || slice_is(LABELS[k], "Status")) && !seen[k])
            add_problem(problems, file, text, 2, format("the header has no `**{}:**` line", LABELS[k]));
    if (i < lines.count && slice_is(slice_trim_end(lines.at[i]), "## Properties"))
        parse_properties(lines, i + 1, number, file, text, problems, &doc.properties);
    for (size_t j = i + 1; j < lines.count; j++)
        if (slice_is(slice_trim_end(lines.at[j]), "## Properties"))
            add_problem(problems, file, text, j + 1,
                        TEXT("`## Properties` must be the first section, directly after the header"));
    if (doc.stub && doc.properties.count)
        add_problem(problems, file, text, i + 1,
                    TEXT("a stub states no properties: its public text is pending"));
    *out = doc;
    return true;
}

static size_t header_line_of(struct slice text, struct slice label) {
    struct slice_list lines = slice_lines(text);
    for (uint32_t i = 0; i < lines.count; i++) {
        struct slice line = lines.at[i], rest, after;
        if (!slice_strip_prefix(line, TEXT("**"), &rest))
            continue;
        if (!slice_strip_prefix(rest, label, &after))
            continue;
        if (slice_starts(after, TEXT(":**")))
            return (size_t)i + 1;
    }
    return 1;
}

const struct governs_document *governs_record_get(const struct governs_record *record, struct slice number) {
    uint32_t *index = slice_u32_map_get(record->by_number, number);
    if (!index || *index >= record->documents.count)
        return nullptr;
    return &record->documents.at[*index];
}

static void check_supersession(struct governs_record *record, struct slice_slice_pair_list files) {
    for (uint32_t d = 0; d < record->documents.count; d++) {
        const struct governs_document *doc = &record->documents.at[d];
        for (int side = 0; side < 2; side++) {
            struct slice_list numbers = side == 0 ? doc->supersedes : doc->superseded_by;
            struct slice label = side == 0 ? TEXT("Supersedes") : TEXT("Superseded by");
            struct slice converse = side == 0 ? TEXT("Superseded by") : TEXT("Supersedes");
            EACH (number, numbers) {
                struct slice message = {};
                const struct governs_document *other = governs_record_get(record, *number);
                if (!other) {
                    message = format("`**{}:**` names LLP {}, which has no document", label, *number);
                } else {
                    struct slice_list back = side == 0 ? other->superseded_by : other->supersedes;
                    if (slice_list_has(back, doc->number))
                        continue;
                    message = format("`**{}:**` names LLP {}, whose header has no `**{}:** LLP {}`", label,
                                     *number, converse, doc->number);
                }
                struct slice doc_text = {};
                EACH (entry, files)
                    if (slice_equal(entry->first, doc->file)) {
                        doc_text = entry->second;
                        break;
                    }
                size_t line = header_line_of(doc_text, label);
                add_problem(&record->problems, doc->file, doc_text, line, message);
            }
        }
    }
}

struct governs_record governs_record_parse(struct slice_slice_pair_list files) {
    struct governs_record record = {};
    EACH (entry, files) {
        struct slice file = entry->first, text = entry->second;
        struct governs_problem_list local = {};
        struct governs_document doc = {};
        if (parse_document(file, text, &doc, &local)) {
            uint32_t *first = slice_u32_map_get(record.by_number, doc.number);
            if (first) {
                struct slice other = record.documents.at[*first].file;
                add_problem(&local, file, text, 1,
                            format("LLP {} is also {}; a number names one document", doc.number, other));
            } else {
                slice_u32_map_put(&record.by_number, doc.number, record.documents.count);
                PUSH(&record.documents, doc);
            }
        }
        EXTEND(&record.problems, local);
    }
    check_supersession(&record, files);
    return record;
}

bool governs_record_read(struct slice root, struct governs_record *out, struct slice *error) {
    struct slice llp_dir = path_join(root, TEXT("llp"));
    struct directory_entry_list entries = {};
    struct file_error io = {};
    if (!directory_entries(llp_dir, &entries, &io)) {
        *error = io.text;
        return false;
    }
    struct slice_list names = {};
    EACH (entry, entries) {
        if (entry->kind != FILE_REGULAR || !entry->name.length)
            continue;
        char c = entry->name.at[0];
        if (c >= '0' && c <= '9')
            PUSH(&names, entry->name);
    }
    SORT(&names, slice_order);
    struct slice_slice_pair_list files = {};
    EACH (name, names) {
        struct slice path = path_join(llp_dir, *name);
        struct u8_list bytes = {};
        struct file_error read_error = {};
        if (!file_read(path, &bytes, &read_error)) {
            *error = read_error.text;
            return false;
        }
        struct slice text = lossy_utf8((const char *)bytes.at, bytes.count);
        PUSH(&files, ((struct slice_slice_pair){format("llp/{}", *name), text}));
    }
    *out = governs_record_parse(files);
    return true;
}
