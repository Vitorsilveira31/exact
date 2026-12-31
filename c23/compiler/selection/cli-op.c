// cli/op/src/lib.rs, cli/src/render.rs and diag/src/render.rs
#include "cli-op.h"
#include "../base/file.h"

// ---- Values and helpers -----------------------------------------------------

static struct slice member_text(const struct json *object, struct slice key) {
    const struct json *value = object ? json_get(object, key) : nullptr;
    return value && value->kind == JSON_STRING ? value->string : (struct slice){};
}

static const struct json *member(const struct json *object, struct slice key) {
    const struct json *value = object ? json_get(object, key) : nullptr;
    return value && value->kind != JSON_NULL ? value : nullptr;
}

static uint64_t member_uint(const struct json *object, struct slice key) {
    const struct json *value = object ? json_get(object, key) : nullptr;
    if (!value)
        return 0;
    if (value->kind == JSON_UNSIGNED)
        return value->whole;
    if (value->kind == JSON_SIGNED && value->negative >= 0)
        return (uint64_t)value->negative;
    return 0;
}

static bool string_list(const struct json *value, struct slice_list *out) {
    if (!value || value->kind != JSON_ARRAY)
        return false;
    EACH (word, value->array)
        if (word->kind == JSON_STRING)
            PUSH(out, word->string);
    return true;
}

static bool same_argv(struct slice_list a, struct slice_list b) {
    if (a.count != b.count)
        return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!slice_equal(a.at[i], b.at[i]))
            return false;
    return true;
}

static bool next_has(const struct cli_next_list *next, struct slice_list argv) {
    EACH (item, *next)
        if (same_argv(item->argv, argv))
            return true;
    return false;
}

static uint32_t codepoints(struct slice text) {
    uint32_t count = 0, at = 0;
    while (at < text.length) {
        next_code_point(text, &at);
        count++;
    }
    return count;
}

static void put_padded(struct builder *b, struct slice text, uint32_t width) {
    put(b, text);
    uint32_t chars = codepoints(text);
    if (chars < width)
        put_bytes(b, ' ', width - chars);
}

static void put_indent(struct builder *b, int depth) {
    if (depth > 0)
        put_bytes(b, ' ', (uint32_t)depth * 2);
}

static void put_quoted(struct builder *b, struct slice text) {
    put(b, json_print(json_text(text)));
}

static void put_optional_text(struct builder *b, const struct json *value) {
    if (value && value->kind == JSON_STRING)
        put_quoted(b, value->string);
    else
        put(b, TEXT("null"));
}

// ---- Outcome and envelope ----------------------------------------------------

struct cli_outcome cli_outcome_new(struct json result, struct slice text) {
    return (struct cli_outcome){.result = result, .text = text};
}

struct cli_outcome cli_outcome_refused(struct json_list findings) {
    return (struct cli_outcome){.findings = findings};
}

struct slice cli_verdict_word(enum cli_verdict verdict) {
    switch (verdict) {
    case CLI_VERDICT_PASS:
        return TEXT("pass");
    case CLI_VERDICT_FINDINGS:
        return TEXT("findings");
    case CLI_VERDICT_USAGE:
        return TEXT("usage");
    case CLI_VERDICT_ENVIRONMENT:
        return TEXT("environment");
    case CLI_VERDICT_INTERNAL:
        return TEXT("internal");
    }
    UNREACHABLE("verdict");
}

struct slice cli_applicability_word(enum applicability applicability) {
    switch (applicability) {
    case APPLICABILITY_MACHINE_APPLICABLE:
        return TEXT("machine-applicable");
    case APPLICABILITY_POSSIBLY_WRONG:
        return TEXT("possibly-wrong");
    case APPLICABILITY_NONE:
        return TEXT("none");
    }
    UNREACHABLE("applicability");
}

struct slice cli_applicability_describe(enum applicability applicability) {
    switch (applicability) {
    case APPLICABILITY_MACHINE_APPLICABLE:
        return TEXT("machine-applicable");
    case APPLICABILITY_POSSIBLY_WRONG:
        return TEXT("possibly wrong: read it first");
    case APPLICABILITY_NONE:
        return TEXT("a step to complete");
    }
    UNREACHABLE("applicability");
}

static bool applicability_json(const struct json *fix, enum applicability *out) {
    struct slice word = member_text(fix, TEXT("applicability"));
    if (slice_is(word, "machine-applicable"))
        *out = APPLICABILITY_MACHINE_APPLICABLE;
    else if (slice_is(word, "possibly-wrong"))
        *out = APPLICABILITY_POSSIBLY_WRONG;
    else if (slice_is(word, "none"))
        *out = APPLICABILITY_NONE;
    else
        return false;
    return true;
}

static enum cli_verdict diagnostic_verdict(const struct json *d, bool strict) {
    struct slice class_ = member_text(d, TEXT("class"));
    struct slice severity = member_text(d, TEXT("severity"));
    enum cli_verdict verdict = CLI_VERDICT_PASS;
    if (slice_is(class_, "finding")) {
        if (!(slice_is(severity, "warning") && !strict))
            verdict = CLI_VERDICT_FINDINGS;
    } else if (slice_is(class_, "usage"))
        verdict = CLI_VERDICT_USAGE;
    else if (slice_is(class_, "environment"))
        verdict = CLI_VERDICT_ENVIRONMENT;
    else if (slice_is(class_, "internal"))
        verdict = CLI_VERDICT_INTERNAL;
    const struct json *consequences = member(d, TEXT("consequences"));
    if (consequences && consequences->kind == JSON_ARRAY)
        EACH (c, consequences->array) {
            enum cli_verdict inner = diagnostic_verdict(c, strict);
            if (inner > verdict)
                verdict = inner;
        }
    return verdict;
}

enum cli_verdict cli_verdict_of(const struct json_list *findings, bool strict) {
    enum cli_verdict verdict = CLI_VERDICT_PASS;
    EACH (d, *findings) {
        enum cli_verdict inner = diagnostic_verdict(d, strict);
        if (inner > verdict)
            verdict = inner;
    }
    return verdict;
}

static void collect_commands(const struct json *finding, enum applicability level,
                             struct cli_next_list *next) {
    const struct json *fixes = member(finding, TEXT("fixes"));
    if (fixes && fixes->kind == JSON_ARRAY)
        EACH (fix, fixes->array) {
            if (fix->kind != JSON_OBJECT)
                continue;
            enum applicability at;
            if (!applicability_json(fix, &at) || at != level)
                continue;
            const struct json *action = member(fix, TEXT("action"));
            if (!action || !slice_is(member_text(action, TEXT("kind")), "command"))
                continue;
            struct slice_list argv = {};
            if (!string_list(member(action, TEXT("argv")), &argv))
                continue;
            if (next_has(next, argv))
                continue;
            PUSH(next, (struct cli_next){argv, member_text(fix, TEXT("title")), level});
        }
    const struct json *consequences = member(finding, TEXT("consequences"));
    if (consequences && consequences->kind == JSON_ARRAY)
        EACH (c, consequences->array)
            collect_commands(c, level, next);
}

static void collect_next(const struct json_list *findings, struct cli_next_list *next) {
    const enum applicability levels[] = {APPLICABILITY_MACHINE_APPLICABLE, APPLICABILITY_POSSIBLY_WRONG,
                                         APPLICABILITY_NONE};
    for (size_t i = 0; i < sizeof levels / sizeof *levels; i++)
        EACH (finding, *findings)
            collect_commands(finding, levels[i], next);
}

struct cli_envelope cli_envelope_new(bool has_verb, struct slice verb, struct cli_outcome outcome,
                                     struct cli_receipt receipt, bool strict) {
    struct cli_envelope envelope = {
        .has_verb = has_verb,
        .verb = verb,
        .verdict = cli_verdict_of(&outcome.findings, strict),
        .result = outcome.result,
        .findings = outcome.findings,
        .next = outcome.next,
        .artifacts = outcome.artifacts,
        .text = outcome.text,
        .receipt = receipt,
    };
    envelope.exit_code = (int)envelope.verdict;
    collect_next(&envelope.findings, &envelope.next);
    return envelope;
}

// ---- Rendering for a terminal -------------------------------------------------

struct slice cli_render_argv(struct slice_list argv) {
    struct builder out = {};
    for (uint32_t i = 0; i < argv.count; i++) {
        struct slice arg = argv.at[i];
        if (i)
            put_byte(&out, ' ');
        bool plain = arg.length != 0;
        for (uint32_t j = 0; j < arg.length && plain; j++) {
            unsigned char c = (unsigned char)arg.at[j];
            plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                    || strchr("-_./:=@%+,", (int)c) != nullptr;
        }
        if (plain) {
            put(&out, arg);
            continue;
        }
        put_byte(&out, '\'');
        bool first = true;
        uint32_t start = 0;
        for (;;) {
            uint32_t at = start;
            while (at < arg.length && arg.at[at] != '\'')
                at++;
            if (!first)
                put(&out, TEXT("'\\''"));
            put(&out, (struct slice){arg.at + start, at - start});
            first = false;
            if (at >= arg.length)
                break;
            start = at + 1;
        }
        put_byte(&out, '\'');
    }
    return built(&out);
}

static const struct diag_catalog_entry *catalog_lookup(struct slice id) {
    EACH (entry, CATALOG_ENTRIES)
        if (slice_equal(entry->id.name, id))
            return entry;
    return nullptr;
}

static const char *severity_word(struct slice severity) {
    return slice_is(severity, "warning") ? "warning" : "error";
}

static const char *class_word(struct slice class_) {
    if (slice_is(class_, "usage"))
        return "usage";
    if (slice_is(class_, "environment"))
        return "environment";
    if (slice_is(class_, "internal"))
        return "internal";
    return "finding";
}

static void render_into(struct builder *out, const struct json *d, int depth) {
    struct slice id = member_text(d, TEXT("id"));
    struct slice message = member_text(d, TEXT("message"));
    struct slice severity = member_text(d, TEXT("severity"));
    struct slice class_ = member_text(d, TEXT("class"));
    const struct diag_catalog_entry *entry = catalog_lookup(id);
    put_indent(out, depth);
    put_format(out, "{}[{}] {}", severity_word(severity), id, class_word(class_));
    if (entry)
        put_format(out, ": {}", entry->id.title);
    put_byte(out, '\n');
    put_indent(out, depth);
    if (message.length && message.at[0] == '[')
        put_format(out, "  {}\n", message);
    else
        put_format(out, "  [{}] {}\n", id, message);
    const struct json *range = member(d, TEXT("range"));
    if (range) {
        put_indent(out, depth);
        put_format(out, "  at        {}:{}:{} (bytes {}..{})\n", member_text(range, TEXT("file")),
                   member_uint(range, TEXT("line")), member_uint(range, TEXT("column")),
                   member_uint(range, TEXT("start")), member_uint(range, TEXT("end")));
    }
    const struct json *expected = member(d, TEXT("expected"));
    if (expected && expected->kind == JSON_STRING) {
        struct slice e = expected->string;
        bool suppressed = slice_ends(message, e)
                          && slice_ends((struct slice){message.at, message.length - e.length}, TEXT(". "));
        if (!suppressed) {
            put_indent(out, depth);
            put_format(out, "  expected  {}\n", e);
        }
    }
    const struct json *fields[] = {member(d, TEXT("actual")), member(d, TEXT("lost"))};
    const struct slice names[] = {TEXT("actual"), TEXT("lost")};
    for (size_t i = 0; i < 2; i++)
        if (fields[i] && fields[i]->kind == JSON_STRING) {
            put_indent(out, depth);
            put(out, TEXT("  "));
            put_padded(out, names[i], 9);
            put_byte(out, ' ');
            put_format(out, "{}\n", fields[i]->string);
        }
    const struct json *host = member(d, TEXT("host_fact"));
    if (host && host->kind == JSON_OBJECT) {
        put_indent(out, depth);
        put_format(out, "  host      {}: {}\n", member_text(host, TEXT("host")),
                   member_text(host, TEXT("fact")));
    }
    const struct json *related = member(d, TEXT("related"));
    if (related && related->kind == JSON_ARRAY)
        EACH (item, related->array) {
            const struct json *range_ = member(item, TEXT("range"));
            put_indent(out, depth);
            put_format(out, "  related   {}:{}:{}: {}\n",
                       member_text(range_, TEXT("file")), member_uint(range_, TEXT("line")),
                       member_uint(range_, TEXT("column")), member_text(item, TEXT("note")));
        }
    const struct json *fixes = member(d, TEXT("fixes"));
    if (fixes && fixes->kind == JSON_ARRAY)
        EACH (fix, fixes->array) {
            enum applicability level = APPLICABILITY_NONE;
            if (!applicability_json(fix, &level))
                continue;
            struct slice level_word = cli_applicability_describe(level);
            const struct json *action = member(fix, TEXT("action"));
            put_indent(out, depth);
            if (action && slice_is(member_text(action, TEXT("kind")), "command")) {
                struct slice_list argv = {};
                string_list(member(action, TEXT("argv")), &argv);
                put_format(out, "  fix       {}: {} [{}]\n", member_text(fix, TEXT("title")),
                           cli_render_argv(argv), level_word);
                continue;
            }
            put_format(out, "  fix       {} [{}]\n", member_text(fix, TEXT("title")), level_word);
            const struct json *files = member(action, TEXT("files"));
            if (!files || files->kind != JSON_ARRAY)
                continue;
            EACH (file, files->array) {
                put_indent(out, depth);
                put_format(out, "              edit {} at {}\n", member_text(file, TEXT("file")),
                           member_text(file, TEXT("revision")));
                const struct json *replacements = member(file, TEXT("replacements"));
                if (!replacements || replacements->kind != JSON_ARRAY)
                    continue;
                EACH (replacement, replacements->array) {
                    put_indent(out, depth);
                    put_format(out, "                {}..{} -> {}\n",
                               member_uint(replacement, TEXT("start")),
                               member_uint(replacement, TEXT("end")),
                               json_print(json_text(member_text(replacement, TEXT("text")))));
                }
            }
        }
    put_indent(out, depth);
    put_format(out, "  doc       {}\n", member_text(d, TEXT("doc")));
    const struct json *consequences = member(d, TEXT("consequences"));
    if (consequences && consequences->kind == JSON_ARRAY)
        EACH (c, consequences->array)
            render_into(out, c, depth + 1);
}

struct slice cli_render_diagnostic(const struct json *diagnostic, int depth) {
    struct builder out = {};
    render_into(&out, diagnostic, depth);
    return built(&out);
}

struct slice cli_envelope_text(const struct cli_envelope *envelope) {
    struct builder out = {};
    if (envelope->text.length) {
        put(&out, envelope->text);
        if (envelope->text.at[envelope->text.length - 1] != '\n')
            put_byte(&out, '\n');
        put_byte(&out, '\n');
    }
    EACH (finding, envelope->findings) {
        put(&out, cli_render_diagnostic(finding, 0));
        put_byte(&out, '\n');
    }
    if (envelope->next.count) {
        put(&out, TEXT("next:\n"));
        struct slice *lines = allocate(envelope->next.count * sizeof *lines);
        uint32_t width = 0;
        EACH (item, envelope->next) {
            uint32_t at = (uint32_t)(item - envelope->next.at);
            lines[at] = cli_render_argv(item->argv);
            uint32_t chars = codepoints(lines[at]);
            if (chars > width)
                width = chars;
        }
        EACH (item, envelope->next) {
            uint32_t at = (uint32_t)(item - envelope->next.at);
            put(&out, TEXT("  "));
            put_padded(&out, lines[at], width);
            put_format(&out, "  {} [{}]\n", item->why, cli_applicability_describe(item->applicability));
        }
        put_byte(&out, '\n');
    }
    if (envelope->artifacts.count) {
        put(&out, TEXT("wrote:\n"));
        EACH (item, envelope->artifacts) {
            put_format(&out, "  {}  {} bytes  {}\n", item->path, item->bytes, item->revision);
        }
        put_byte(&out, '\n');
    }
    put_format(&out, "{} (exit {}) · exact 0.1.0 · {} ms\n", cli_verdict_word(envelope->verdict),
               envelope->exit_code, envelope->receipt.elapsed_ms);
    put_format(&out, "receipt: {}\n", cli_render_argv(envelope->receipt.argv));
    put_format(&out, "input:   {}\n", json_print(envelope->receipt.input));
    return built(&out);
}

// ---- Ordered JSON, as serde_json prints the record's fields ---------------------

static void put_key(struct builder *b, uint32_t level, struct slice key) {
    put_indent(b, (int)level);
    put_quoted(b, key);
    put(b, TEXT(": "));
}

static void put_range_pretty(struct builder *b, const struct json *range, uint32_t level) {
    if (!range || range->kind != JSON_OBJECT) {
        put(b, TEXT("null"));
        return;
    }
    put(b, TEXT("{\n"));
    put_key(b, level + 1, TEXT("file"));
    put_quoted(b, member_text(range, TEXT("file")));
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("start"));
    put_unsigned(b, member_uint(range, TEXT("start")));
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("end"));
    put_unsigned(b, member_uint(range, TEXT("end")));
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("line"));
    put_unsigned(b, member_uint(range, TEXT("line")));
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("column"));
    put_unsigned(b, member_uint(range, TEXT("column")));
    put_byte(b, '\n');
    put_indent(b, (int)level);
    put_byte(b, '}');
}

static void put_related_pretty(struct builder *b, const struct json *related, uint32_t level) {
    put(b, TEXT("{\n"));
    put_key(b, level + 1, TEXT("range"));
    put_range_pretty(b, member(related, TEXT("range")), level + 1);
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("note"));
    put_quoted(b, member_text(related, TEXT("note")));
    put_byte(b, '\n');
    put_indent(b, (int)level);
    put_byte(b, '}');
}

static void put_fix_action_pretty(struct builder *b, const struct json *action, uint32_t level) {
    if (!action || action->kind != JSON_OBJECT) {
        put(b, TEXT("null"));
        return;
    }
    put(b, TEXT("{\n"));
    put_key(b, level + 1, TEXT("kind"));
    put_quoted(b, member_text(action, TEXT("kind")));
    if (slice_is(member_text(action, TEXT("kind")), "command")) {
        put(b, TEXT(",\n"));
        put_key(b, level + 1, TEXT("argv"));
        const struct json *argv = member(action, TEXT("argv"));
        if (!argv || argv->kind != JSON_ARRAY || !argv->array.count)
            put(b, TEXT("[]"));
        else {
            put(b, TEXT("[\n"));
            EACH (word, argv->array) {
                uint32_t at = (uint32_t)(word - argv->array.at);
                put_indent(b, (int)level + 2);
                put_quoted(b, word->kind == JSON_STRING ? word->string : (struct slice){});
                put(b, at + 1 == argv->array.count ? TEXT("\n") : TEXT(",\n"));
            }
            put_indent(b, (int)level + 1);
            put_byte(b, ']');
        }
    } else {
        put(b, TEXT(",\n"));
        put_key(b, level + 1, TEXT("files"));
        const struct json *files = member(action, TEXT("files"));
        if (!files || files->kind != JSON_ARRAY || !files->array.count)
            put(b, TEXT("[]"));
        else {
            put(b, TEXT("[\n"));
            EACH (file, files->array) {
                uint32_t at = (uint32_t)(file - files->array.at);
                put_indent(b, (int)level + 2);
                put(b, TEXT("{\n"));
                put_key(b, level + 3, TEXT("file"));
                put_quoted(b, member_text(file, TEXT("file")));
                put(b, TEXT(",\n"));
                put_key(b, level + 3, TEXT("revision"));
                put_quoted(b, member_text(file, TEXT("revision")));
                put(b, TEXT(",\n"));
                put_key(b, level + 3, TEXT("replacements"));
                const struct json *replacements = member(file, TEXT("replacements"));
                if (!replacements || replacements->kind != JSON_ARRAY || !replacements->array.count)
                    put(b, TEXT("[]"));
                else {
                    put(b, TEXT("[\n"));
                    EACH (replacement, replacements->array) {
                        uint32_t index = (uint32_t)(replacement - replacements->array.at);
                        put_indent(b, (int)level + 4);
                        put(b, TEXT("{\n"));
                        put_key(b, level + 5, TEXT("start"));
                        put_unsigned(b, member_uint(replacement, TEXT("start")));
                        put(b, TEXT(",\n"));
                        put_key(b, level + 5, TEXT("end"));
                        put_unsigned(b, member_uint(replacement, TEXT("end")));
                        put(b, TEXT(",\n"));
                        put_key(b, level + 5, TEXT("text"));
                        put_quoted(b, member_text(replacement, TEXT("text")));
                        put_byte(b, '\n');
                        put_indent(b, (int)level + 4);
                        put_byte(b, '}');
                        put(b, index + 1 == replacements->array.count ? TEXT("\n") : TEXT(",\n"));
                    }
                    put_indent(b, (int)level + 3);
                    put_byte(b, ']');
                }
                put_byte(b, '\n');
                put_indent(b, (int)level + 2);
                put_byte(b, '}');
                put(b, at + 1 == files->array.count ? TEXT("\n") : TEXT(",\n"));
            }
            put_indent(b, (int)level + 1);
            put_byte(b, ']');
        }
    }
    put_byte(b, '\n');
    put_indent(b, (int)level);
    put_byte(b, '}');
}

static void put_diagnostic_json(struct builder *b, const struct json *d, uint32_t level) {
    put(b, TEXT("{\n"));
    put_key(b, level + 1, TEXT("id"));
    put_quoted(b, member_text(d, TEXT("id")));
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("class"));
    put_quoted(b, member_text(d, TEXT("class")));
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("severity"));
    put_quoted(b, member_text(d, TEXT("severity")));
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("message"));
    put_quoted(b, member_text(d, TEXT("message")));
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("range"));
    put_range_pretty(b, member(d, TEXT("range")), level + 1);
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("lost"));
    put_optional_text(b, member(d, TEXT("lost")));
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("expected"));
    put_optional_text(b, member(d, TEXT("expected")));
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("actual"));
    put_optional_text(b, member(d, TEXT("actual")));
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("related"));
    const struct json *related = member(d, TEXT("related"));
    if (!related || related->kind != JSON_ARRAY || !related->array.count)
        put(b, TEXT("[]"));
    else {
        put(b, TEXT("[\n"));
        EACH (item, related->array) {
            uint32_t at = (uint32_t)(item - related->array.at);
            put_indent(b, (int)level + 2);
            put_related_pretty(b, item, level + 2);
            put(b, at + 1 == related->array.count ? TEXT("\n") : TEXT(",\n"));
        }
        put_indent(b, (int)level + 1);
        put_byte(b, ']');
    }
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("host_fact"));
    const struct json *host = member(d, TEXT("host_fact"));
    if (!host || host->kind != JSON_OBJECT)
        put(b, TEXT("null"));
    else {
        put(b, TEXT("{\n"));
        put_key(b, level + 2, TEXT("host"));
        put_quoted(b, member_text(host, TEXT("host")));
        put(b, TEXT(",\n"));
        put_key(b, level + 2, TEXT("fact"));
        put_quoted(b, member_text(host, TEXT("fact")));
        put_byte(b, '\n');
        put_indent(b, (int)level + 1);
        put_byte(b, '}');
    }
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("fixes"));
    const struct json *fixes = member(d, TEXT("fixes"));
    if (!fixes || fixes->kind != JSON_ARRAY || !fixes->array.count)
        put(b, TEXT("[]"));
    else {
        put(b, TEXT("[\n"));
        EACH (fix, fixes->array) {
            uint32_t at = (uint32_t)(fix - fixes->array.at);
            put_indent(b, (int)level + 2);
            put(b, TEXT("{\n"));
            put_key(b, level + 3, TEXT("title"));
            put_quoted(b, member_text(fix, TEXT("title")));
            put(b, TEXT(",\n"));
            put_key(b, level + 3, TEXT("applicability"));
            put_quoted(b, member_text(fix, TEXT("applicability")));
            put(b, TEXT(",\n"));
            put_key(b, level + 3, TEXT("action"));
            put_fix_action_pretty(b, member(fix, TEXT("action")), level + 3);
            put_byte(b, '\n');
            put_indent(b, (int)level + 2);
            put_byte(b, '}');
            put(b, at + 1 == fixes->array.count ? TEXT("\n") : TEXT(",\n"));
        }
        put_indent(b, (int)level + 1);
        put_byte(b, ']');
    }
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("doc"));
    put_quoted(b, member_text(d, TEXT("doc")));
    put(b, TEXT(",\n"));
    put_key(b, level + 1, TEXT("consequences"));
    const struct json *consequences = member(d, TEXT("consequences"));
    if (!consequences || consequences->kind != JSON_ARRAY || !consequences->array.count)
        put(b, TEXT("[]"));
    else {
        put(b, TEXT("[\n"));
        EACH (item, consequences->array) {
            uint32_t at = (uint32_t)(item - consequences->array.at);
            put_indent(b, (int)level + 2);
            put_diagnostic_json(b, item, level + 2);
            put(b, at + 1 == consequences->array.count ? TEXT("\n") : TEXT(",\n"));
        }
        put_indent(b, (int)level + 1);
        put_byte(b, ']');
    }
    put_byte(b, '\n');
    put_indent(b, (int)level);
    put_byte(b, '}');
}

static void put_pretty_at(struct builder *b, struct json value, uint32_t spaces) {
    struct slice text = json_print_pretty(value);
    for (uint32_t i = 0; i < text.length; i++) {
        put_byte(b, text.at[i]);
        if (text.at[i] == '\n' && i + 1 < text.length)
            put_bytes(b, ' ', spaces);
    }
}

static void put_string_array_pretty(struct builder *b, struct slice_list list, uint32_t level) {
    if (!list.count) {
        put(b, TEXT("[]"));
        return;
    }
    put(b, TEXT("[\n"));
    for (uint32_t i = 0; i < list.count; i++) {
        put_indent(b, (int)level + 1);
        put_quoted(b, list.at[i]);
        put(b, i + 1 == list.count ? TEXT("\n") : TEXT(",\n"));
    }
    put_indent(b, (int)level);
    put_byte(b, ']');
}

struct slice cli_envelope_json_text(const struct cli_envelope *envelope) {
    struct builder b = {};
    put(&b, TEXT("{\n"));
    put(&b, TEXT("  \"envelope\": 1,\n"));
    put(&b, TEXT("  \"verb\": "));
    if (envelope->has_verb)
        put_quoted(&b, envelope->verb);
    else
        put(&b, TEXT("null"));
    put(&b, TEXT(",\n"));
    put(&b, TEXT("  \"verdict\": "));
    put_quoted(&b, cli_verdict_word(envelope->verdict));
    put(&b, TEXT(",\n"));
    put_format(&b, "  \"exit_code\": {},\n", (int64_t)envelope->exit_code);
    put(&b, TEXT("  \"result\": "));
    put_pretty_at(&b, envelope->result, 2);
    put(&b, TEXT(",\n"));
    put(&b, TEXT("  \"findings\": "));
    if (!envelope->findings.count)
        put(&b, TEXT("[]"));
    else {
        put(&b, TEXT("[\n"));
        EACH (finding, envelope->findings) {
            uint32_t at = (uint32_t)(finding - envelope->findings.at);
            put(&b, TEXT("    "));
            put_diagnostic_json(&b, finding, 2);
            put(&b, at + 1 == envelope->findings.count ? TEXT("\n") : TEXT(",\n"));
        }
        put(&b, TEXT("  ]"));
    }
    put(&b, TEXT(",\n"));
    put(&b, TEXT("  \"next\": "));
    if (!envelope->next.count)
        put(&b, TEXT("[]"));
    else {
        put(&b, TEXT("[\n"));
        EACH (item, envelope->next) {
            uint32_t at = (uint32_t)(item - envelope->next.at);
            put(&b, TEXT("    {\n"));
            put(&b, TEXT("      \"argv\": "));
            put_string_array_pretty(&b, item->argv, 3);
            put(&b, TEXT(",\n"));
            put(&b, TEXT("      \"why\": "));
            put_quoted(&b, item->why);
            put(&b, TEXT(",\n"));
            put(&b, TEXT("      \"applicability\": "));
            put_quoted(&b, cli_applicability_word(item->applicability));
            put_byte(&b, '\n');
            put(&b, at + 1 == envelope->next.count ? TEXT("    }\n") : TEXT("    },\n"));
        }
        put(&b, TEXT("  ]"));
    }
    put(&b, TEXT(",\n"));
    put(&b, TEXT("  \"artifacts\": "));
    if (!envelope->artifacts.count)
        put(&b, TEXT("[]"));
    else {
        put(&b, TEXT("[\n"));
        EACH (item, envelope->artifacts) {
            uint32_t at = (uint32_t)(item - envelope->artifacts.at);
            put(&b, TEXT("    {\n"));
            put(&b, TEXT("      \"path\": "));
            put_quoted(&b, item->path);
            put(&b, TEXT(",\n"));
            put(&b, TEXT("      \"revision\": "));
            put_quoted(&b, item->revision);
            put(&b, TEXT(",\n"));
            put_format(&b, "      \"bytes\": {}\n", item->bytes);
            put(&b, at + 1 == envelope->artifacts.count ? TEXT("    }\n") : TEXT("    },\n"));
        }
        put(&b, TEXT("  ]"));
    }
    put(&b, TEXT(",\n"));
    put(&b, TEXT("  \"receipt\": {\n"));
    put(&b, TEXT("    \"tool\": \"exact\",\n"));
    put(&b, TEXT("    \"version\": \"0.1.0\",\n"));
    put(&b, TEXT("    \"argv\": "));
    put_string_array_pretty(&b, envelope->receipt.argv, 2);
    put(&b, TEXT(",\n"));
    put(&b, TEXT("    \"input\": "));
    put_pretty_at(&b, envelope->receipt.input, 4);
    put(&b, TEXT(",\n"));
    put_format(&b, "    \"elapsed_ms\": {}\n", envelope->receipt.elapsed_ms);
    put(&b, TEXT("  }\n"));
    put(&b, TEXT("}\n"));
    return built(&b);
}

int cli_emit(const struct cli_envelope *envelope, bool json) {
    struct slice text = json ? cli_envelope_json_text(envelope) : cli_envelope_text(envelope);
    if (json || envelope->exit_code == 0)
        print(text);
    else
        print_error(text);
    return envelope->exit_code;
}

// ---- Diagnostic records --------------------------------------------------------

struct json cli_diagnostic_new(const struct id *id, struct slice message) {
    struct json diagnostic = json_object();
    json_set(&diagnostic, TEXT("id"), json_text(id->name));
    json_set(&diagnostic, TEXT("class"),
             json_text(id->class == DIAG_CLASS_FINDING     ? TEXT("finding")
                       : id->class == DIAG_CLASS_USAGE     ? TEXT("usage")
                       : id->class == DIAG_CLASS_ENVIRONMENT ? TEXT("environment")
                                                             : TEXT("internal")));
    json_set(&diagnostic, TEXT("severity"), json_text(id->severity == SEVERITY_WARNING ? TEXT("warning")
                                                                                        : TEXT("error")));
    json_set(&diagnostic, TEXT("message"), json_text(message));
    json_set(&diagnostic, TEXT("range"), json_null());
    json_set(&diagnostic, TEXT("lost"), json_null());
    json_set(&diagnostic, TEXT("expected"), json_null());
    json_set(&diagnostic, TEXT("actual"), json_null());
    json_set(&diagnostic, TEXT("related"), json_array((struct json_list){}));
    json_set(&diagnostic, TEXT("host_fact"), json_null());
    json_set(&diagnostic, TEXT("fixes"), json_array((struct json_list){}));
    json_set(&diagnostic, TEXT("doc"), json_text(format("diag/REFERENCE.md#{}", id->name)));
    json_set(&diagnostic, TEXT("consequences"), json_array((struct json_list){}));
    return diagnostic;
}

struct json cli_fix_command(struct slice title, enum applicability applicability, struct slice_list argv) {
    struct json action = json_object();
    json_set(&action, TEXT("kind"), json_text(TEXT("command")));
    json_set(&action, TEXT("argv"), json_texts(argv));
    return OBJECT({TEXT("title"), json_text(title)},
                  {TEXT("applicability"), json_text(cli_applicability_word(applicability))},
                  {TEXT("action"), action});
}

void cli_diagnostic_add_fix(struct json *diagnostic, struct json fix) {
    struct json *fixes = json_get(diagnostic, TEXT("fixes"));
    if (!fixes || fixes->kind != JSON_ARRAY) {
        json_set(diagnostic, TEXT("fixes"), JSON_LIST(fix));
        return;
    }
    PUSH(&fixes->array, fix);
}

// ---- Process values ------------------------------------------------------------

struct slice cli_cwd(void) {
    struct slice current = {};
    struct file_error error = {};
    if (!directory_current(&current, &error))
        return TEXT(".");
    return current;
}

struct slice_list cli_argv_with_exact(int argc, char **argv) {
    struct slice_list out = {};
    PUSH(&out, TEXT("exact"));
    for (int i = 1; i < argc; i++)
        PUSH(&out, slice_of(argv[i]));
    return out;
}

uint64_t cli_elapsed_ms(int64_t start_ns) {
    int64_t now = clock_monotonic();
    int64_t delta = now > start_ns ? now - start_ns : 0;
    return (uint64_t)(delta / 1000000);
}
