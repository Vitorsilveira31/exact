// cli/governs/src/answer.rs
#include "cli-governs-internal.h"

static struct slice text_status(const struct governs_document *doc) {
    return doc->stub ? TEXT("stub") : TEXT("full");
}

struct governs_found {
    enum governs_scope scope;
    size_t nearest;
    bool stub;
    struct governs_governing value;
};
LIST(governs_found_list, struct governs_found);

static int found_order(const void *a, const void *b) {
    const struct governs_found *x = a, *y = b;
    if (x->scope != y->scope)
        return x->scope < y->scope ? -1 : 1;
    if (x->nearest != y->nearest)
        return x->nearest > y->nearest ? -1 : 1;
    if (x->stub != y->stub)
        return x->stub ? 1 : -1;
    return 0;
}

struct governs_governing_list governs_governing(const struct governs_record *record, struct slice path) {
    struct governs_found_list found = {};
    EACH (doc, record->documents) {
        struct slice_list covering = {};
        struct slice_list inside = {};
        EACH (pattern, doc->governs) {
            if (governs_pattern_contains(pattern, path))
                PUSH(&covering, pattern->text);
            else if (governs_pattern_within(pattern, path))
                PUSH(&inside, pattern->text);
        }
        enum governs_scope scope;
        struct slice_list patterns;
        if (covering.count) {
            scope = GOVERNS_SCOPE_PATH;
            patterns = covering;
        } else if (inside.count) {
            scope = GOVERNS_SCOPE_WITHIN;
            patterns = inside;
        } else {
            continue;
        }
        size_t nearest = 0;
        if (scope == GOVERNS_SCOPE_PATH)
            EACH (pattern, patterns)
                if (pattern->length > nearest)
                    nearest = pattern->length;
        struct governs_property_answer_list properties = {};
        EACH (property, doc->properties)
            PUSH(&properties, ((struct governs_property_answer){
                                  property->id,
                                  property->statement,
                                  property->check,
                                  slice_of(governs_status_word(property->status)),
                              }));
        PUSH(&found, ((struct governs_found){
                         scope,
                         nearest,
                         doc->stub,
                         {
                             doc->number,
                             doc->title,
                             doc->file,
                             text_status(doc),
                             doc->stated,
                             scope,
                             patterns,
                             COPY(doc->supersedes),
                             COPY(doc->superseded_by),
                             properties,
                         },
                     }));
    }
    SORT(&found, found_order);
    struct governs_governing_list out = {};
    EACH (item, found)
        PUSH(&out, item->value);
    return out;
}

// ---- decisions ------------------------------------------------------------------------

MAP(governs_decision_map, struct slice, struct governs_decision, slice_order);
MAP(governs_site_map, struct slice, struct governs_range_list, slice_order);

void governs_decisions(struct slice root, const struct governs_record *record, const struct slice_list *files,
                       struct governs_decision_list *decisions, struct governs_unknown_list *unknown) {
    struct governs_decision_map known = {};
    struct governs_site_map sites = {};
    EACH (file, *files) {
        struct u8_list bytes = {};
        struct file_error error = {};
        if (!file_read(path_join(root, *file), &bytes, &error))
            continue;
        struct slice text = text_of_bytes(bytes);
        if (!text_is_utf8(text))
            continue;
        struct governs_cite_list cites = governs_cite_scan(text);
        EACH (cite, cites) {
            const struct governs_document *doc = governs_record_get(record, cite->number);
            if (doc) {
                bool fresh = false;
                struct governs_decision *decision = governs_decision_map_entry(&known, cite->number, &fresh);
                if (fresh)
                    *decision = (struct governs_decision){cite->number, doc->title, text_status(doc), 0, {}};
                decision->sites++;
                if (cite->section.some && !slice_list_has(decision->sections, cite->section.value))
                    PUSH(&decision->sections, cite->section.value);
            } else if (!slice_starts(*file, TEXT("vendor/"))) {
                struct governs_range_list *where = governs_site_map_entry(&sites, cite->number, nullptr);
                PUSH(where, governs_range_in_text(*file, text, cite->start, cite->end));
            }
        }
    }
    EACH (entry, known)
        PUSH(decisions, entry->value);
    EACH (entry, sites)
        PUSH(unknown, ((struct governs_unknown){entry->key, entry->value}));
}

// ---- checks ---------------------------------------------------------------------------

static void add_check(struct governs_check_list *out, struct slice command, struct bool_option gate,
                      struct slice judges) {
    EACH (check, *out)
        if (slice_equal(check->command, command)) {
            if (!check->gate.some && gate.some)
                check->gate = gate;
            if (!slice_list_has(check->judges, judges))
                PUSH(&check->judges, judges);
            return;
        }
    struct governs_check check = {.command = command, .gate = gate};
    PUSH(&check.judges, judges);
    PUSH(out, check);
}

struct governs_check_list governs_checks(const struct governs_governing_list *documents,
                                         const struct governs_copy_list *copies, struct slice path) {
    struct governs_check_list out = {};
    EACH (doc, *documents)
        EACH (property, doc->properties)
            if (property->check.some)
                add_check(&out, property->check.value, (struct bool_option){}, property->id);
    EACH (copy, *copies)
        if (governs_copy_touches(copy, path))
            add_check(&out, copy->check, (struct bool_option){true, copy->gate},
                      format("{}:{}", copy->file, copy->path));
    return out;
}

// ---- the answer -----------------------------------------------------------------------

struct governs_answer governs_answer_for(struct slice root, const struct governs_record *record, struct slice path) {
    struct governs_answer answer = {};
    enum governs_kind kind = governs_kind_of(root, path);
    struct governs_listing listing = governs_tree_files(root, path);
    answer.path = path;
    answer.kind = slice_of(governs_kind_word(kind));
    answer.files_read = listing.files.count;
    answer.files_from = listing.source;
    answer.documents = governs_governing(record, path);
    governs_decisions(root, record, &listing.files, &answer.decisions, &answer.unknown);
    struct governs_copy_list copies = {};
    governs_copied_read(root, &copies, &answer.malformed);
    answer.checks = governs_checks(&answer.documents, &copies, path);
    struct governs_owner owner = governs_copied_owner(root, path);
    answer.owner = json_object();
    switch (owner.kind) {
    case GOVERNS_OWNER_ABSENT:
        json_set(&answer.owner, TEXT("map"), json_text(TEXT("absent")));
        break;
    case GOVERNS_OWNER_ENTRY:
        json_set(&answer.owner, TEXT("map"), json_text(TEXT("owners.toml")));
        json_set(&answer.owner, TEXT("entry"), owner.entry);
        break;
    case GOVERNS_OWNER_MALFORMED:
        PUSH(&answer.malformed, owner.malformed);
        json_set(&answer.owner, TEXT("map"), json_text(TEXT("malformed")));
        break;
    }
    return answer;
}

struct json governs_answer_json(const struct governs_answer *answer) {
    struct json_list documents = {};
    EACH (doc, answer->documents) {
        struct json_list properties = {};
        EACH (property, doc->properties)
            PUSH(&properties, OBJECT({TEXT("id"), json_text(property->id)},
                                     {TEXT("statement"), json_text(property->statement)},
                                     {TEXT("check"), property->check.some ? json_text(property->check.value)
                                                                          : json_null()},
                                     {TEXT("status"), json_text(property->status)}));
        PUSH(&documents, OBJECT({TEXT("number"), json_text(doc->number)},
                                {TEXT("title"), json_text(doc->title)},
                                {TEXT("file"), json_text(doc->file)},
                                {TEXT("status"), json_text(doc->status)},
                                {TEXT("stated"), json_text(doc->stated)},
                                {TEXT("scope"), json_text(doc->scope == GOVERNS_SCOPE_PATH ? TEXT("path")
                                                                                            : TEXT("within"))},
                                {TEXT("patterns"), json_texts(doc->patterns)},
                                {TEXT("supersedes"), json_texts(doc->supersedes)},
                                {TEXT("superseded_by"), json_texts(doc->superseded_by)},
                                {TEXT("properties"), json_array(properties)}));
    }
    struct json_list decisions = {};
    EACH (decision, answer->decisions)
        PUSH(&decisions, OBJECT({TEXT("number"), json_text(decision->number)},
                                {TEXT("title"), json_text(decision->title)},
                                {TEXT("status"), json_text(decision->status)},
                                {TEXT("sites"), json_u64(decision->sites)},
                                {TEXT("sections"), json_texts(decision->sections)}));
    struct json_list checks = {};
    EACH (check, answer->checks)
        PUSH(&checks, OBJECT({TEXT("command"), json_text(check->command)},
                             {TEXT("gate"), check->gate.some ? json_bool(check->gate.value) : json_null()},
                             {TEXT("judges"), json_texts(check->judges)}));
    struct json result = json_object();
    json_set(&result, TEXT("path"), json_text(answer->path));
    json_set(&result, TEXT("kind"), json_text(answer->kind));
    json_set(&result, TEXT("files_read"), json_u64(answer->files_read));
    json_set(&result, TEXT("files_from"), json_text(slice_of(governs_source_word(answer->files_from))));
    json_set(&result, TEXT("documents"), json_array(documents));
    json_set(&result, TEXT("decisions"), json_array(decisions));
    json_set(&result, TEXT("checks"), json_array(checks));
    json_set(&result, TEXT("owner"), answer->owner);
    return result;
}
