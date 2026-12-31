// cli/src/ops/fix/model.rs: one item per edit of every record, each with exactly one outcome.
// Everything the envelope carries (the file rows, the counts, the findings, the next commands, the
// artifacts, the text) is derived here from the items and the records.
#include "cli-fix.h"
#include "../diag/support.h"

struct diag_diagnostic cli_fix_diagnostic_new(const struct id *id, struct slice message) {
    return (struct diag_diagnostic){.id = id->name,
                                    .class = id->class,
                                    .severity = id->severity,
                                    .message = message,
                                    .doc = format("diag/REFERENCE.md#{}", id->name)};
}

struct diag_fix cli_fix_help_step(struct slice title) {
    return (struct diag_fix){.title = title,
                             .applicability = APPLICABILITY_NONE,
                             .action = {.kind = DIAG_ACTION_COMMAND,
                                        .command = {.argv = TEXTS(TEXT("exact"), TEXT("help"), TEXT("fix"))}}};
}

static struct slice outcome_word(const struct cli_fix_outcome *outcome) {
    switch (outcome->kind) {
    case CLI_FIX_OUTCOME_APPLIED: return TEXT("applied");
    case CLI_FIX_OUTCOME_WOULD_APPLY: return TEXT("would-apply");
    case CLI_FIX_OUTCOME_SKIPPED: return TEXT("skipped");
    case CLI_FIX_OUTCOME_FAILED: return TEXT("failed");
    }
    return TEXT("failed");
}

static bool outcome_reason(const struct cli_fix_outcome *outcome, const struct cli_fix_reason **reason) {
    if (outcome->kind != CLI_FIX_OUTCOME_SKIPPED && outcome->kind != CLI_FIX_OUTCOME_FAILED) return false;
    *reason = &outcome->reason;
    return true;
}

static bool outcome_equal(const struct cli_fix_outcome *a, const struct cli_fix_outcome *b) {
    if (a->kind != b->kind) return false;
    if (a->kind == CLI_FIX_OUTCOME_APPLIED || a->kind == CLI_FIX_OUTCOME_WOULD_APPLY)
        return a->written.bytes == b->written.bytes && slice_equal(a->written.revision, b->written.revision);
    return id_equal(a->reason.id, b->reason.id) && slice_equal(a->reason.detail, b->reason.detail);
}

static struct json reason_json(const struct cli_fix_outcome *outcome) {
    const struct cli_fix_reason *reason;
    if (!outcome_reason(outcome, &reason)) return json_null();
    return OBJECT({TEXT("id"), json_text(reason->id->name)}, {TEXT("detail"), json_text(reason->detail)});
}

// `Applicability::describe`: the level for a person reading a terminal.
struct slice cli_fix_applicability_text(enum applicability applicability) {
    switch (applicability) {
    case APPLICABILITY_MACHINE_APPLICABLE: return TEXT("machine-applicable");
    case APPLICABILITY_POSSIBLY_WRONG: return TEXT("possibly wrong: read it first");
    default: return TEXT("a step to complete");
    }
}

// ---- Rows, counts, next, artifacts ------------------------------------------------------------

struct cli_fix_row_slot {
    struct slice identity;
    struct u32_list rows;
};
LIST(cli_fix_row_slot_list, struct cli_fix_row_slot);

struct cli_fix_row_list cli_fix_rows(const struct cli_fix_item_list *items) {
    struct cli_fix_row_list rows = {};
    struct cli_fix_row_slot_list slots = {};
    for (uint32_t index = 0; index < items->count; index++) {
        const struct cli_fix_item *item = &items->at[index];
        struct cli_fix_row_slot *slot = nullptr;
        EACH (candidate, slots)
            if (!slot && path_same(candidate->identity, item->file.identity)) slot = candidate;
        if (!slot) {
            PUSH(&slots, ((struct cli_fix_row_slot){.identity = item->file.identity}));
            slot = &slots.at[slots.count - 1];
        }
        uint32_t at = NONE;
        EACH (row_index, slot->rows)
            if (at == NONE && outcome_equal(&rows.at[*row_index].outcome, &item->outcome)) at = *row_index;
        if (at != NONE) {
            PUSH(&rows.at[at].items, index);
        } else {
            PUSH(&slot->rows, rows.count);
            struct cli_fix_row row = {.path = item->file.written,
                                      .identity = item->file.identity,
                                      .outcome = item->outcome};
            PUSH(&row.items, index);
            PUSH(&rows, row);
        }
    }
    return rows;
}

struct cli_fix_counts cli_fix_counts_of(const struct cli_fix_item_list *items) {
    struct cli_fix_counts counts = {};
    EACH (item, *items) {
        switch (item->outcome.kind) {
        case CLI_FIX_OUTCOME_APPLIED: counts.applied++; break;
        case CLI_FIX_OUTCOME_WOULD_APPLY: counts.would_apply++; break;
        case CLI_FIX_OUTCOME_SKIPPED: counts.skipped++; break;
        case CLI_FIX_OUTCOME_FAILED: counts.failed++; break;
        }
    }
    return counts;
}

// The error records, at any depth, that have no edit at all.
static struct cli_fix_record_list without_edits(const struct cli_fix_item_list *items,
                                                struct cli_fix_record_list records) {
    bool *edited = records.count ? allocate(records.count * sizeof(bool)) : nullptr;
    EACH (item, *items)
        if (item->record < records.count) edited[item->record] = true;
    struct cli_fix_record_list out = {};
    for (uint32_t i = 0; i < records.count; i++)
        if (!edited[i] && records.at[i]->severity == SEVERITY_ERROR) PUSH(&out, records.at[i]);
    return out;
}

static bool same_argv(struct slice_list a, struct slice_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!slice_equal(a.at[i], b.at[i])) return false;
    return true;
}

struct cli_fix_next_list cli_fix_next_of(struct cli_fix_record_list records) {
    struct cli_fix_next_list next = {};
    EACH (record, records) {
        EACH (fix, (*record)->fixes) {
            if (fix->action.kind != DIAG_ACTION_COMMAND) continue;
            bool seen = false;
            EACH (item, next)
                if (item->applicability == fix->applicability &&
                    same_argv(item->argv, fix->action.command.argv))
                    seen = true;
            if (!seen)
                PUSH(&next, ((struct cli_fix_next){
                                .argv = fix->action.command.argv,
                                .why = format("{}: {}", (*record)->id, fix->title),
                                .applicability = fix->applicability}));
        }
    }
    return next;
}

struct cli_fix_artifact_list cli_fix_artifacts(const struct cli_fix_row_list *rows) {
    struct cli_fix_artifact_list artifacts = {};
    EACH (row, *rows)
        if (row->outcome.kind == CLI_FIX_OUTCOME_APPLIED)
            PUSH(&artifacts, ((struct cli_fix_artifact){.path = row->path,
                                                        .revision = row->outcome.written.revision,
                                                        .bytes = row->outcome.written.bytes}));
    return artifacts;
}

// ---- Findings ---------------------------------------------------------------------------------

static struct slice edits_word(uint32_t n) { return n == 1 ? TEXT("edit") : TEXT("edits"); }

// The record of a row that was not applied.
static struct diag_diagnostic not_applied(const struct cli_fix_row *row, const struct cli_fix_reason *reason,
                                          const struct cli_fix_producer *producer,
                                          const struct cli_fix_item_list *items) {
    struct slice path = row->path;
    struct slice message = {}, expected = {};
    struct diag_fix_list fixes = {};
    if (id_equal(reason->id, &FIX_STALE_REVISION)) {
        struct slice found = {};
        bool present = false;
        EACH (index, row->items) {
            const struct slice revision = items->at[*index].edit->revision;
            if (!present && !slice_equal(revision, reason->detail)) {
                found = revision;
                present = true;
            }
        }
        expected = present ? found : (struct slice){};
        if (producer->some)
            PUSH(&fixes, ((struct diag_fix){
                             .title = TEXT("Run again the command that produced the records"),
                             .applicability = APPLICABILITY_POSSIBLY_WRONG,
                             .action = {.kind = DIAG_ACTION_COMMAND,
                                        .command = {.argv = COPY(producer->argv)}}}));
        else
            PUSH(&fixes, cli_fix_help_step(TEXT("Produce the records again, with the command that made them")));
        message = format("`{}` changed after its fix was computed", path);
    } else if (id_equal(reason->id, &FIX_EDIT_INVALID)) {
        message = format("the edits to `{}` do not fit it", path);
        expected = TEXT("replacements inside the file, on character boundaries, that do not overlap");
        PUSH(&fixes, cli_fix_help_step(TEXT("Correct the records, or produce them again")));
    } else if (id_equal(reason->id, &FIX_NOT_MACHINE_APPLICABLE)) {
        EACH (index, row->items) {
            const struct diag_fix *fix = items->at[*index].fix;
            bool present = false;
            EACH (have, fixes)
                present |= diag_fix_equal(have, fix);
            if (!present) PUSH(&fixes, diag_fix_clone(fix));
        }
        uint32_t n = row->items.count;
        struct slice verb = n == 1 ? TEXT("needs") : TEXT("need");
        message = format("{} {} to `{}` {} a reader", n, edits_word(n), path, verb);
        expected = TEXT("a machine-applicable edit");
    } else {
        message = format("cannot replace `{}`", path);
        expected = TEXT("a regular file with one link, in a directory the process may write");
        PUSH(&fixes, cli_fix_help_step(TEXT("Make the file replaceable, or apply the edit by hand")));
    }
    struct slice lost;
    if (id_equal(reason->id, &FIX_NOT_MACHINE_APPLICABLE))
        lost = row->items.count == 1 ? TEXT("It was not applied.") : TEXT("They were not applied.");
    else
        lost = format("`{}` was not changed.", path);
    struct diag_diagnostic record = cli_fix_diagnostic_new(reason->id, message);
    record.lost = (struct slice_option){true, lost};
    record.expected = (struct slice_option){true, expected};
    record.actual = (struct slice_option){true, reason->detail};
    record.fixes = fixes;
    return record;
}

struct diag_diagnostic_list cli_fix_findings(const struct cli_fix_item_list *items,
                                             const struct cli_fix_row_list *rows, struct cli_fix_record_list records,
                                             struct cli_fix_producer producer) {
    struct diag_diagnostic_list out = {};
    EACH (row, *rows) {
        const struct cli_fix_reason *reason;
        if (outcome_reason(&row->outcome, &reason))
            PUSH(&out, not_applied(row, reason, &producer, items));
    }
    struct cli_fix_record_list bare = without_edits(items, records);
    EACH (record, bare) {
        struct diag_diagnostic d =
            cli_fix_diagnostic_new(&FIX_UNREPAIRED, format("`{}` has no edit to apply, and remains", (*record)->id));
        d.lost = (struct slice_option){true, TEXT("The problem it reports remains.")};
        d.expected = (struct slice_option){true, TEXT("a machine-applicable edit")};
        d.actual = (struct slice_option){true, (*record)->message};
        d.range = (*record)->range;
        d.fixes = diag_fix_list_clone((*record)->fixes);
        if (d.fixes.count == 0) PUSH(&d.fixes, cli_fix_help_step(TEXT("Repair it by hand; `fix` applies only edits")));
        PUSH(&out, d);
    }
    return out;
}

// ---- The result and its text ------------------------------------------------------------------

struct json cli_fix_result_json(const struct cli_fix_item_list *items, const struct cli_fix_row_list *rows,
                                struct cli_fix_record_list records, bool dry_run) {
    struct json_list item_values = {};
    EACH (item, *items)
        PUSH(&item_values, OBJECT({TEXT("record"), json_text(records.at[item->record]->id)},
                                  {TEXT("fix"), json_text(item->fix->title)},
                                  {TEXT("file"), json_text(item->file.written)},
                                  {TEXT("outcome"), json_text(outcome_word(&item->outcome))},
                                  {TEXT("reason"), reason_json(&item->outcome)}));
    struct json_list file_values = {};
    EACH (row, *rows)
        PUSH(&file_values, OBJECT({TEXT("path"), json_text(row->path)},
                                  {TEXT("outcome"), json_text(outcome_word(&row->outcome))},
                                  {TEXT("reason"), reason_json(&row->outcome)},
                                  {TEXT("items"), json_u64(row->items.count)}));
    struct cli_fix_counts counts = cli_fix_counts_of(items);
    struct json count_value = OBJECT({TEXT("applied"), json_u64(counts.applied)},
                                     {TEXT("would_apply"), json_u64(counts.would_apply)},
                                     {TEXT("skipped"), json_u64(counts.skipped)},
                                     {TEXT("failed"), json_u64(counts.failed)});
    return OBJECT({TEXT("dry_run"), json_bool(dry_run)}, {TEXT("items"), json_array(item_values)},
                  {TEXT("files"), json_array(file_values)}, {TEXT("counts"), count_value});
}

struct slice cli_fix_text(const struct cli_fix_item_list *items, const struct cli_fix_row_list *rows) {
    struct builder out = {};
    EACH (row, *rows) {
        uint32_t n = row->items.count;
        put_format(&out, "{:<11}  {}  {} {}", outcome_word(&row->outcome), row->path, n, edits_word(n));
        const struct cli_fix_reason *reason;
        if (outcome_reason(&row->outcome, &reason))
            put_format(&out, "  {}: {}", reason->id->name, reason->detail);
        put_byte(&out, '\n');
    }
    struct cli_fix_counts counts = cli_fix_counts_of(items);
    if (items->count == 0)
        put_text(&out, "No edit to apply.\n");
    else
        put_format(&out, "{} {}: {} applied, {} would apply, {} skipped, {} failed.\n", items->count,
                   edits_word(items->count), counts.applied, counts.would_apply, counts.skipped, counts.failed);
    return built(&out);
}

// ---- Next and artifacts as JSON ---------------------------------------------------------------

static struct slice applicability_name(enum applicability applicability) {
    switch (applicability) {
    case APPLICABILITY_MACHINE_APPLICABLE: return TEXT("machine-applicable");
    case APPLICABILITY_POSSIBLY_WRONG: return TEXT("possibly-wrong");
    default: return TEXT("none");
    }
}

struct json cli_fix_next_json(const struct cli_fix_next *n) {
    return OBJECT({TEXT("argv"), json_texts(n->argv)}, {TEXT("why"), json_text(n->why)},
                  {TEXT("applicability"), json_text(applicability_name(n->applicability))});
}

struct json cli_fix_artifact_json(const struct cli_fix_artifact *a) {
    return OBJECT({TEXT("path"), json_text(a->path)}, {TEXT("revision"), json_text(a->revision)},
                  {TEXT("bytes"), json_u64(a->bytes)});
}
