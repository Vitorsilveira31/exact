// cli/src/parse.rs and cli/src/ops/{help,version,operations}.rs handlers
#include "cli-builtin.h"
#include "cli-help.h"
#include "cli-fix.h"
#include "cli-explain.h"
#include "cli-governs.h"
#include "cli-feedback.h"
#include "cli-cache.h"
#include "cli-why.h"
#include "cli-lsp.h"
#include "cli-leases.h"
#include "cli-session.h"
#include "cli-dev.h"
#include "cli-verify.h"
#include "cli-migrate.h"
#include "cli-symbolicate.h"
#include "cli-module-actions.h"
#include "../base/file.h"

// ---- The command line ---------------------------------------------------------

struct cli_line {
    struct slice_list argv; // argv[0] is "exact"
    struct slice text;
    uint32_t *starts;
};

static uint32_t char_count(struct slice text) {
    uint32_t count = 0, at = 0;
    while (at < text.length) {
        next_code_point(text, &at);
        count++;
    }
    return count;
}

static struct cli_line make_line(struct slice_list argv) {
    struct cli_line line = {.argv = argv};
    struct builder out = {};
    line.starts = allocate((argv.count ? argv.count : 1) * sizeof *line.starts);
    for (uint32_t i = 0; i < argv.count; i++) {
        if (i)
            put_byte(&out, ' ');
        line.starts[i] = out.length;
        put(&out, argv.at[i]);
    }
    line.text = built(&out);
    return line;
}

static struct json range_in_text(struct slice file, struct slice text, uint32_t start,
                                 uint32_t end) {
    if (start > text.length)
        start = text.length;
    if (end > text.length)
        end = text.length;
    while (start > 0 && start < text.length && ((unsigned char)text.at[start] & 0xC0) == 0x80)
        start--;
    while (end > 0 && end < text.length && ((unsigned char)text.at[end] & 0xC0) == 0x80)
        end--;
    if (end < start)
        end = start;
    uint32_t line = 1, line_start = 0;
    for (uint32_t i = 0; i < start; i++)
        if (text.at[i] == '\n') {
            line++;
            line_start = i + 1;
        }
    uint32_t column = char_count((struct slice){text.at + line_start, start - line_start}) + 1;
    struct json range = json_object();
    json_set(&range, TEXT("file"), json_text(file));
    json_set(&range, TEXT("start"), json_u64(start));
    json_set(&range, TEXT("end"), json_u64(end));
    json_set(&range, TEXT("line"), json_u64(line));
    json_set(&range, TEXT("column"), json_u64(column));
    return range;
}

static struct json line_span(const struct cli_line *line, uint32_t first, uint32_t last) {
    uint32_t start = line->starts[first];
    uint32_t end = line->starts[last] + line->argv.at[last].length;
    return range_in_text(TEXT("command"), line->text, start, end);
}

static struct json line_token(const struct cli_line *line, uint32_t at) {
    return line_span(line, at, at);
}

static struct json line_end(const struct cli_line *line) {
    return range_in_text(TEXT("command"), line->text, line->text.length, line->text.length);
}

// ---- Diagnostic records ---------------------------------------------------------

static struct json refusal(const struct id *id, struct slice message, struct json range) {
    struct json diagnostic = cli_diagnostic_new(id, message);
    json_set(&diagnostic, TEXT("range"), range);
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
    return diagnostic;
}

static void set_expected(struct json *diagnostic, struct slice expected) {
    json_set(diagnostic, TEXT("expected"), json_text(expected));
}

static void set_actual(struct json *diagnostic, struct slice actual) {
    json_set(diagnostic, TEXT("actual"), json_text(actual));
}

static void set_host_fact(struct json *diagnostic, struct slice host, struct slice fact) {
    json_set(diagnostic, TEXT("host_fact"),
             OBJECT({TEXT("host"), json_text(host)}, {TEXT("fact"), json_text(fact)}));
}

static void add_fix(struct json *diagnostic, struct json fix) {
    cli_diagnostic_add_fix(diagnostic, fix);
}

static struct json help_fix(bool has_verb, struct slice verb) {
    struct slice_list argv = {};
    PUSH(&argv, TEXT("exact"));
    PUSH(&argv, TEXT("help"));
    if (has_verb)
        PUSH(&argv, verb);
    struct slice title = has_verb ? format("See what `{}` takes", verb) : TEXT("List the verbs");
    return cli_fix_command(title, APPLICABILITY_MACHINE_APPLICABLE, argv);
}

static void push_joined(struct builder *out, struct slice prefix, struct slice_list items) {
    for (uint32_t i = 0; i < items.count; i++) {
        if (i)
            put(out, TEXT(", "));
        put(out, prefix);
        put(out, items.at[i]);
    }
}

static struct slice one_of(struct slice prefix, struct slice_list items) {
    struct builder out = {};
    put(&out, TEXT("one of: "));
    push_joined(&out, prefix, items);
    return built(&out);
}

static struct slice_list flag_names(const struct cli_op_spec *op) {
    const struct cli_table *table = cli_table();
    struct slice_list out = {};
    EACH (f, table->flags)
        PUSH(&out, f->name);
    if (op)
        EACH (f, op->flags)
            PUSH(&out, f->name);
    return out;
}

static uint32_t edit_distance(struct slice a, struct slice b) {
    uint32_t na = char_count(a), nb = char_count(b);
    uint32_t *ca = allocate((na + 1) * sizeof *ca);
    uint32_t *cb = allocate((nb + 1) * sizeof *cb);
    uint32_t at = 0, i = 0;
    while (at < a.length)
        ca[i++] = next_code_point(a, &at);
    at = 0;
    i = 0;
    while (at < b.length)
        cb[i++] = next_code_point(b, &at);
    uint32_t *row = allocate((nb + 1) * sizeof *row);
    for (uint32_t j = 0; j <= nb; j++)
        row[j] = j;
    for (uint32_t x = 0; x < na; x++) {
        uint32_t previous = row[0];
        row[0] = x + 1;
        for (uint32_t y = 0; y < nb; y++) {
            uint32_t old = row[y + 1];
            uint32_t cost = ca[x] == cb[y] ? 0 : 1;
            uint32_t best = previous + cost;
            if (row[y] + 1 < best)
                best = row[y] + 1;
            if (old + 1 < best)
                best = old + 1;
            row[y + 1] = best;
            previous = old;
        }
    }
    return row[nb];
}

static struct slice_option nearest(struct slice word, struct slice_list candidates) {
    uint32_t len = char_count(word);
    uint32_t limit = len / 3 > 1 ? len / 3 : 1;
    struct slice_option best = {};
    uint32_t best_distance = UINT32_MAX;
    EACH (candidate, candidates) {
        uint32_t clen = char_count(*candidate);
        uint32_t diff = len > clen ? len - clen : clen - len;
        if (diff > limit)
            continue;
        uint32_t distance = edit_distance(word, *candidate);
        if (distance <= limit && distance < best_distance) {
            best_distance = distance;
            best = (struct slice_option){true, *candidate};
        }
    }
    return best;
}

static struct slice_list argv_without(struct slice_list argv, const uint32_t *drop,
                                      uint32_t drop_count) {
    struct slice_list out = {};
    for (uint32_t i = 0; i < argv.count; i++) {
        bool dropped = false;
        for (uint32_t j = 0; j < drop_count; j++)
            if (drop[j] == i)
                dropped = true;
        if (!dropped)
            PUSH(&out, argv.at[i]);
    }
    return out;
}

static void suggest(struct json *diagnostic, const struct cli_line *line, uint32_t at,
                    struct slice_option guess) {
    if (!guess.some)
        return;
    struct slice_list argv = {};
    for (uint32_t i = 0; i < line->argv.count; i++)
        PUSH(&argv, i == at ? guess.value : line->argv.at[i]);
    add_fix(diagnostic, cli_fix_command(format("Did you mean `{}`?", guess.value),
                                        APPLICABILITY_POSSIBLY_WRONG, argv));
}

static void add_dropping(struct json *diagnostic, const struct cli_op_spec *op,
                         const struct cli_line *line, const uint32_t *drop, uint32_t drop_count,
                         struct slice title) {
    struct slice_list argv = argv_without(line->argv, drop, drop_count);
    bool writes = op->side_effects.count != 0;
    add_fix(diagnostic,
            cli_fix_command(title,
                            writes ? APPLICABILITY_POSSIBLY_WRONG : APPLICABILITY_MACHINE_APPLICABLE,
                            argv));
    if (writes)
        add_fix(diagnostic, help_fix(true, op->verb));
}

static struct json unknown_verb(const struct cli_line *line, uint32_t at) {
    const struct cli_table *table = cli_table();
    struct slice word = line->argv.at[at];
    struct slice_list names = {};
    EACH (op, table->operations)
        PUSH(&names, op->verb);
    struct json diagnostic =
        refusal(&CLI_UNKNOWN_VERB, format("`{}` is not a verb", word), line_token(line, at));
    set_expected(&diagnostic, one_of((struct slice){}, names));
    set_actual(&diagnostic, format("`{}`", word));
    suggest(&diagnostic, line, at, nearest(word, names));
    add_fix(&diagnostic, help_fix(false, (struct slice){}));
    return diagnostic;
}

static struct json missing_verb(const struct cli_line *line) {
    struct json diagnostic =
        refusal(&CLI_MISSING_VERB, TEXT("no verb was given"), line_end(line));
    set_expected(&diagnostic, TEXT("`exact <verb> [host] [target]`"));
    set_actual(&diagnostic, format("`{}`", line->text));
    add_fix(&diagnostic, help_fix(false, (struct slice){}));
    return diagnostic;
}

static struct json missing_argument(const struct cli_op_spec *op, const struct cli_line *line,
                                    struct slice what) {
    struct json diagnostic =
        refusal(&CLI_MISSING_ARGUMENT, format("`{}` needs {}", op->verb, what), line_end(line));
    struct builder usage = {};
    cli_op_usage_into(&usage, op);
    set_expected(&diagnostic, built(&usage));
    set_actual(&diagnostic, format("`{}`", line->text));
    add_fix(&diagnostic, help_fix(true, op->verb));
    return diagnostic;
}

static struct json host_unsupported(const struct cli_op_spec *op, const struct cli_line *line,
                                    uint32_t at, struct slice host) {
    struct slice message, fact, expected;
    if (!op->hosts.count && op->engine) {
        message = format("`{}` acts on the session's engine, and the session holds no `{}`",
                         op->verb, host);
        fact = format("the session holds no `{}`", host);
        expected = TEXT("no host: the session's engine");
    } else if (!op->hosts.count) {
        message = format("`{}` takes no host, and `{}` is one", op->verb, host);
        fact = format("`{}` takes no host", op->verb);
        expected = TEXT("no host");
    } else {
        struct builder list = {};
        push_joined(&list, (struct slice){}, (struct slice_list){op->hosts.at, op->hosts.count, 0});
        // Hosts are separated by ", " as the row lists them.
        struct builder joined = {};
        for (uint32_t i = 0; i < op->hosts.count; i++) {
            if (i)
                put(&joined, TEXT(", "));
            put(&joined, op->hosts.at[i]);
        }
        (void)list;
        message = format("`{}` does not run on `{}`", op->verb, host);
        fact = format("`{}` runs on {} only", op->verb, built(&joined));
        expected = format("one of: {}", built(&joined));
    }
    struct json diagnostic =
        refusal(&CLI_HOST_UNSUPPORTED, message, line_token(line, at));
    set_expected(&diagnostic, expected);
    set_actual(&diagnostic, format("`{}`", host));
    set_host_fact(&diagnostic, host, fact);
    uint32_t drop[] = {at};
    if (op->engine) {
        add_fix(&diagnostic,
                cli_fix_command(TEXT("Run it on the session's engine"),
                                APPLICABILITY_POSSIBLY_WRONG, argv_without(line->argv, drop, 1)));
        add_fix(&diagnostic, help_fix(true, op->verb));
    } else if (!op->hosts.count)
        add_dropping(&diagnostic, op, line, drop, 1, TEXT("Run it without the host"));
    else
        add_fix(&diagnostic, help_fix(true, op->verb));
    return diagnostic;
}

static struct slice flag_name(struct slice word) {
    if (slice_is(word, "-h"))
        return TEXT("help");
    if (slice_is(word, "--"))
        return word;
    if (slice_starts(word, TEXT("--")))
        return slice_from(word, 2);
    return word;
}

static struct json unknown_flag_diagnostic(const struct cli_op_spec *op,
                                           const struct cli_line *line, uint32_t at) {
    struct slice word = line->argv.at[at];
    struct slice_list flags = flag_names(op);
    struct json diagnostic =
        refusal(&CLI_UNKNOWN_FLAG, format("`{}` is not a flag of `{}`", word, op->verb),
                line_token(line, at));
    set_expected(&diagnostic, one_of(TEXT("--"), flags));
    set_actual(&diagnostic, format("`{}`", word));
    struct slice trimmed = word;
    while (trimmed.length && trimmed.at[0] == '-')
        trimmed = slice_from(trimmed, 1);
    struct slice_option guess = nearest(trimmed, flags);
    struct slice_option as_flag = {};
    if (guess.some)
        as_flag = (struct slice_option){true, format("--{}", guess.value)};
    suggest(&diagnostic, line, at, as_flag);
    add_fix(&diagnostic, help_fix(true, op->verb));
    return diagnostic;
}

static bool has_flag(struct slice_list argv, struct u32_list flags, struct slice name) {
    EACH (at, flags)
        if (slice_equal(flag_name(argv.at[*at]), name))
            return true;
    return false;
}


static bool declared_option(const struct cli_op_spec *op, struct slice word) {
    if (!slice_starts(word, TEXT("--")))
        return slice_is(word, "-h");
    struct slice body = slice_from(word, 2);
    uint32_t eq = slice_find(body, TEXT("="), 0);
    if (eq != NONE)
        body.length = eq;
    struct slice_list names = flag_names(op);
    for (uint32_t i = 0; i < names.count; i++)
        if (slice_equal(names.at[i], body))
            return true;
    if (op)
        EACH (a, op->args)
            if (slice_equal(a->name, body))
                return true;
    return false;
}

static bool private_argument_name(struct slice name) {
    return slice_in(name, "sign-identity", "provisioning-profile", "device", "text");
}

static bool list_has(struct slice_list list, struct slice item) {
    for (uint32_t i = 0; i < list.count; i++)
        if (slice_equal(list.at[i], item))
            return true;
    return false;
}

struct cli_value_token {
    uint32_t first, last;
    const struct cli_arg_spec *spec;
    struct slice value;
    bool has_value;
};
LIST(cli_value_token_list, struct cli_value_token);

static struct json arg_refusal(const struct cli_op_spec *op, const struct cli_line *line,
                               uint32_t first, uint32_t last, const struct id *id,
                               struct slice message, struct slice expected) {
    struct json diagnostic = refusal(id, message, line_span(line, first, last));
    set_expected(&diagnostic, expected);
    struct builder joined = {};
    for (uint32_t i = first; i <= last && i < line->argv.count; i++) {
        if (i > first)
            put_byte(&joined, ' ');
        put(&joined, line->argv.at[i]);
    }
    set_actual(&diagnostic, format("`{}`", built(&joined)));
    add_fix(&diagnostic, help_fix(true, op->verb));
    return diagnostic;
}

// ---- Parsed request -------------------------------------------------------------

struct cli_request {
    const struct cli_op_spec *op;
    bool has_host;
    struct slice host;
    bool has_target;
    struct slice target;
    struct slice_list more;
    struct json input;
    struct json args;
    bool flag_json, flag_strict, flag_help;
    struct slice_list argv;
    struct cli_line line;
};

struct cli_parse_result {
    bool ok;
    bool has_verb;
    struct slice verb;
    struct json_list errors;
    struct cli_request request;
    struct cli_line line;
};

static struct slice_list redacted_argv(struct slice_list raw, const struct cli_op_spec *op);

static struct cli_parse_result parse_command(int argc, char **argv) {
    const struct cli_table *table = cli_table();
    struct cli_parse_result result = {};
    struct slice_list argv_list = {};
    PUSH(&argv_list, TEXT("exact"));
    for (int i = 1; i < argc; i++)
        PUSH(&argv_list, slice_of(argv[i]));
    result.has_verb = false;

    uint32_t count = argv_list.count;
    uint32_t at0 = 0;
    for (uint32_t i = 1; i < count; i++) {
        struct slice a = argv_list.at[i];
        if (!(a.length > 1 && a.at[0] == '-')) {
            at0 = i;
            break;
        }
    }
    const struct cli_op_spec *matched = nullptr;
    if (at0) {
        EACH (op, table->operations) {
            struct slice_list words = slice_split(op->verb, TEXT(" "));
            bool fits = at0 + words.count <= count;
            for (uint32_t k = 0; fits && k < words.count; k++)
                fits = slice_equal(argv_list.at[at0 + k], words.at[k]);
            if (fits && (!matched || op->verb.length > matched->verb.length))
                matched = op;
        }
    }
    struct slice_list display_list = redacted_argv(argv_list, matched);
    struct cli_line line = make_line(display_list);
    result.line = line;
    struct u32_list flags = {}, words = {};
    struct cli_value_token_list values = {};
    uint32_t verb_words_count = 0;
    if (matched)
        verb_words_count = slice_split(matched->verb, TEXT(" ")).count;
    for (uint32_t i = 1; i < count; i++) {
        struct slice a = argv_list.at[i];
        bool named = false;
        if (matched && at0 && i > at0 && slice_starts(a, TEXT("--"))) {
            struct slice body = slice_from(a, 2);
            uint32_t eq = slice_find(body, TEXT("="), 0);
            struct slice name = eq != NONE ? (struct slice){body.at, eq} : body;
            const struct cli_arg_spec *spec = nullptr;
            EACH (candidate, matched->args)
                if (!candidate->positional && slice_equal(candidate->name, name))
                    spec = candidate;
            if (spec) {
                named = true;
                struct cli_value_token token = {.first = i, .last = i, .spec = spec};
                if (eq != NONE) {
                    token.has_value = true;
                    token.value = slice_from(a, 3 + eq);
                } else if (i + 1 < count && !declared_option(matched, argv_list.at[i + 1])) {
                    token.has_value = true;
                    token.value = argv_list.at[i + 1];
                    token.last = ++i;
                }
                PUSH(&values, token);
            }
        }
        if (named)
            continue;
        (void)verb_words_count;
        if (a.length > 1 && a.at[0] == '-')
            PUSH(&flags, i);
        else
            PUSH(&words, i);
    }
    bool asked_help = has_flag(argv_list, flags, TEXT("help"));
    const struct cli_op_spec *op = nullptr;
    uint32_t word_start = 0;
    if (words.count) {
        if (!matched) {
            PUSH(&result.errors, unknown_verb(&line, words.at[0]));
            result.ok = false;
            return result;
        }
        op = matched;
        struct slice_list verb_words = slice_split(op->verb, TEXT(" "));
        word_start = verb_words.count;
    } else if (asked_help) {
        op = cli_table_operation(TEXT("help"));
    } else if (has_flag(argv_list, flags, TEXT("version"))) {
        struct u32_list kept = {};
        EACH (at, flags)
            if (!slice_equal(flag_name(argv_list.at[*at]), TEXT("version")))
                PUSH(&kept, *at);
        flags = kept;
        op = cli_table_operation(TEXT("version"));
    } else {
        PUSH(&result.errors, missing_verb(&line));
        result.ok = false;
        return result;
    }
    result.has_verb = true;
    result.verb = op->verb;
    struct json parsed_args = json_object();

    struct u32_list rest = {};
    for (uint32_t i = word_start; i < words.count; i++)
        PUSH(&rest, words.at[i]);

    bool required = !asked_help && words.count != 0;
    bool has_host = false;
    struct slice host = {};
    if (rest.count) {
        struct slice first = argv_list.at[rest.at[0]];
        bool is_host = false;
        EACH (h, table->hosts)
            if (slice_equal(*h, first))
                is_host = true;
        if (is_host) {
            uint32_t at = rest.at[0];
            rest.at++;
            rest.count--;
            bool supported = false;
            EACH (h, op->hosts)
                if (slice_equal(*h, first))
                    supported = true;
            if (supported) {
                has_host = true;
                host = first;
            } else
                PUSH(&result.errors, host_unsupported(op, &line, at, first));
        }
    }
    if (required && cli_op_requires_host(op) && !has_host && !result.errors.count) {
        struct builder joined = {};
        for (uint32_t i = 0; i < op->hosts.count; i++) {
            if (i)
                put(&joined, TEXT(", "));
            put(&joined, op->hosts.at[i]);
        }
        struct json diagnostic = refusal(&CLI_MISSING_ARGUMENT,
                                         format("`{}` needs a host", op->verb), line_end(&line));
        set_expected(&diagnostic, format("one of: {}", built(&joined)));
        set_actual(&diagnostic, TEXT("no host"));
        add_fix(&diagnostic, help_fix(true, op->verb));
        PUSH(&result.errors, diagnostic);
    }
    bool has_target = false;
    struct slice target = {};
    if (op->has_target) {
        if (rest.count) {
            has_target = true;
            target = argv_list.at[rest.at[0]];
            rest.at++;
            rest.count--;
        }
        if (!has_target && op->target.required && required)
            PUSH(&result.errors,
                 missing_argument(op, &line, format("<{}>", op->target.name)));
    }
    EACH (a, op->args) {
        if (!a->positional || !rest.count)
            continue;
        uint32_t at = rest.at[0];
        PUSH(&values, ((struct cli_value_token){at, at, a, argv_list.at[at], true}));
        if (rest.count > 1)
            memmove(rest.at, rest.at + 1, (rest.count - 1) * sizeof *rest.at);
        rest.count--;
    }
    struct slice_list more = {};
    if (op->has_target && op->target.many) {
        for (uint32_t i = 0; i < rest.count; i++)
            PUSH(&more, argv_list.at[rest.at[i]]);
        rest.count = 0;
    }
    if (rest.count) {
        uint32_t first = rest.at[0], last = rest.at[rest.count - 1];
        struct builder joined = {};
        for (uint32_t i = 0; i < rest.count; i++) {
            if (i)
                put_byte(&joined, ' ');
            put(&joined, argv_list.at[rest.at[i]]);
        }
        struct slice takes = op->has_target ? TEXT("one target") : TEXT("no target");
        struct json diagnostic =
            refusal(&CLI_UNEXPECTED_ARGUMENT,
                    format("`{}` takes {}, but was given `{}`", op->verb, takes, built(&joined)),
                    line_span(&line, first, last));
        struct builder usage = {};
        cli_op_usage_into(&usage, op);
        set_expected(&diagnostic, built(&usage));
        set_actual(&diagnostic, format("`{}`", built(&joined)));
        uint32_t *drop = allocate(rest.count * sizeof *drop);
        for (uint32_t i = 0; i < rest.count; i++)
            drop[i] = rest.at[i];
        add_dropping(&diagnostic, op, &line, drop, rest.count,
                     TEXT("Run it without the extra words"));
        PUSH(&result.errors, diagnostic);
    }
    struct slice_list names = flag_names(op);
    EACH (at, flags) {
        struct slice name = flag_name(argv_list.at[*at]);
        bool declared_flag = false;
        EACH (n, names)
            if (slice_equal(*n, name))
                declared_flag = true;
        if (!declared_flag)
            PUSH(&result.errors, unknown_flag_diagnostic(op, &line, *at));
    }
    if (words.count) {
        struct slice_list present = {};
        EACH (tok, values) {
            const struct cli_arg_spec *spec = tok->spec;
            struct slice name = spec->name;
            bool seen = list_has(present, name);
            if (seen && !spec->many) {
                PUSH(&result.errors,
                     arg_refusal(op, &line, tok->first, tok->last, &CLI_UNEXPECTED_ARGUMENT,
                                 format("`--{}` is given twice", name),
                                 format("`--{} <{}>`", name, spec->kind)));
                continue;
            }
            if (!seen)
                PUSH(&present, name);
            if (!json_get(&parsed_args, name))
                json_set(&parsed_args, name, json_null());
            if (!tok->has_value) {
                struct slice message = tok->last + 1 < line.argv.count
                                           ? format("`--{}` needs a value; `{}` is an option", name,
                                                    line.argv.at[tok->last + 1])
                                           : format("`--{}` needs a value", name);
                PUSH(&result.errors,
                     arg_refusal(op, &line, tok->first, tok->last, &CLI_MISSING_ARGUMENT, message,
                                 format("`--{} <{}>`", name, spec->kind)));
                continue;
            }
            struct slice value = tok->value;
            bool valid = true;
            struct slice want = {};
            struct json converted = json_null();
            if (slice_is(spec->kind, "integer")) {
                int64_t number = 0;
                if (!slice_i64(value, &number)
                    || (spec->ranged && (number < spec->minimum || number > spec->maximum))) {
                    valid = false;
                    want = spec->ranged ? format("an integer from {} to {}", spec->minimum,
                                                  spec->maximum)
                                        : TEXT("an integer");
                } else
                    converted = json_i64(number);
            } else if (slice_is(spec->kind, "path")) {
                if (!path_is_file(path_join(cli_cwd(), value))) {
                    valid = false;
                    want = TEXT("a file that exists");
                } else
                    converted = json_text(value);
            } else
                converted = json_text(value);
            if (valid) {
                if (spec->many) {
                    struct json *slot = json_get(&parsed_args, name);
                    if (slot && slot->kind == JSON_ARRAY)
                        PUSH(&slot->array, converted);
                    else
                        json_set(&parsed_args, name, JSON_LIST(converted));
                } else
                    json_set(&parsed_args, name, converted);
            } else {
                struct slice shown = tok->first == tok->last ? value : line.argv.at[tok->last];
                PUSH(&result.errors,
                     arg_refusal(op, &line, tok->first, tok->last, &CLI_ARGUMENT_MALFORMED,
                                 format("`--{}` takes {}, not `{}`", name, want, shown), want));
            }
        }
        EACH (spec, op->args) {
            if (list_has(present, spec->name))
                continue;
            json_set(&parsed_args, spec->name, json_null());
            if (!asked_help && spec->required)
                PUSH(&result.errors,
                     missing_argument(op, &line, format("`--{}`", spec->name)));
        }
    }
    if (result.errors.count) {
        result.ok = false;
        return result;
    }

    const struct cli_op_spec *final_op = op;
    bool final_has_host = has_host;
    struct slice final_host = host;
    bool final_has_target = has_target;
    struct slice final_target = target;
    if (asked_help && words.count) {
        final_op = cli_table_operation(TEXT("help"));
        final_has_host = false;
        final_host = (struct slice){};
        final_has_target = true;
        final_target = op->verb;
        more = (struct slice_list){};
    }
    struct slice_list final_names = flag_names(final_op);
    struct json flags_json = json_object();
    EACH (name, final_names)
        json_set(&flags_json, *name, json_bool(has_flag(argv_list, flags, *name)));
    struct json args_json = json_object();
    if (!(asked_help && words.count)) {
        EACH (entry, parsed_args.object) {
            struct slice name = entry->key;
            const struct cli_arg_spec *spec = nullptr;
            EACH (a, op->args)
                if (slice_equal(a->name, name))
                    spec = a;
            if (spec && spec->omit_if_absent && !json_get(&parsed_args, name) == false) {
                // Present values were set above; absence is the stored null from a malformed
                // occurrence, which Rust also counts as given, so only skip true absences.
            }
            bool absent = false;
            {
                bool found = false;
                EACH (a, op->args)
                    found |= slice_equal(a->name, name);
                // parsed_args holds every declared name by now (null when absent); a stored
                // null from an absent argument must be omitted only when omit_if_absent kept it.
                absent = entry->value.kind == JSON_NULL && spec != nullptr;
                (void)found;
            }
            if (spec && spec->omit_if_absent && absent) {
                // Distinguish absence by checking that no value token named it.
                bool named = false;
                EACH (tok, values)
                    named |= slice_equal(tok->spec->name, name);
                if (!named)
                    continue;
            }
            struct json value = entry->value;
            if (spec && slice_is(name, "text") && value.kind != JSON_NULL)
                value = json_text(TEXT("[redacted]"));
            else if (spec && private_argument_name(name))
                value = json_null();
            json_set(&args_json, name, value);
        }
    }
    struct json input = json_object();
    json_set(&input, TEXT("host"), final_has_host ? json_text(final_host) : json_null());
    json_set(&input, TEXT("target"), final_has_target ? json_text(final_target) : json_null());
    json_set(&input, TEXT("flags"), flags_json);
    json_set(&input, TEXT("args"), args_json);
    if (more.count)
        json_set(&input, TEXT("more"), json_texts(more));

    result.request = (struct cli_request){
        .op = final_op,
        .has_host = final_has_host,
        .host = final_host,
        .has_target = final_has_target,
        .target = final_target,
        .more = more,
        .input = input,
        .args = (asked_help && words.count) ? json_object() : parsed_args,
        .flag_json = has_flag(argv_list, flags, TEXT("json")),
        .flag_strict = has_flag(argv_list, flags, TEXT("strict")),
        .flag_help = has_flag(argv_list, flags, TEXT("help")),
        .argv = display_list,
        .line = line,
    };
    result.ok = true;
    result.has_verb = true;
    result.verb = final_op->verb;
    return result;
}


static bool private_argument(struct slice name) {
    return slice_in(name, "sign-identity", "provisioning-profile", "device", "text");
}

static struct slice_list redacted_argv(struct slice_list raw, const struct cli_op_spec *op) {
    struct slice_list out = {};
    PUSH(&out, raw.at[0]);
    bool redact_next = false;
    for (uint32_t i = 1; i < raw.count; i++) {
        struct slice arg = raw.at[i];
        struct slice option = slice_starts(arg, TEXT("--")) ? slice_from(arg, 2) : (struct slice){};
        uint32_t cut = NONE;
        for (uint32_t k = 0; k < option.length; k++)
            if (option.at[k] == '=' || option.at[k] == ' ' || option.at[k] == '\t') {
                cut = k;
                break;
            }
        struct slice key = cut != NONE ? slice_to(option, cut) : option;
        struct slice value = cut != NONE ? slice_from(option, cut + 1) : (struct slice){};
        bool declared = false;
        if (slice_starts(arg, TEXT("--"))) {
            struct slice body = slice_from(arg, 2);
            uint32_t eq = slice_find(body, TEXT("="), 0);
            struct slice name = eq != NONE ? slice_to(body, eq) : body;
            struct slice_list names = flag_names(op);
            EACH (f, names)
                declared |= slice_equal(*f, name);
            if (op)
                EACH (a, op->args)
                    declared |= slice_equal(a->name, name);
        } else if (slice_is(arg, "-h"))
            declared = true;
        if (cut != NONE && private_argument(key))
            PUSH(&out, format("{}[redacted]", slice_to(arg, arg.length - value.length)));
        else if (redact_next && !declared)
            PUSH(&out, TEXT("[redacted]"));
        else
            PUSH(&out, arg);
        redact_next = private_argument(option);
    }
    return out;
}

static uint32_t target_at(const struct cli_line *line, bool has_target, struct slice target) {
    uint32_t last = line->argv.count - 1;
    if (has_target) {
        for (uint32_t i = last; i >= 2; i--)
            if (slice_equal(line->argv.at[i], target))
                return i;
    } else {
        for (uint32_t i = 1; i < last; i++) {
            struct slice word = line->argv.at[i];
            if (!(word.length > 1 && word.at[0] == '-'))
                return i;
        }
    }
    return last;
}

static struct cli_outcome describe(const struct cli_request *request) {
    struct cli_outcome outcome = {};
    if (request->has_target) {
        const struct cli_op_spec *described = cli_table_operation(request->target);
        if (!described) {
            uint32_t at = target_at(&request->line, true, request->target);
            PUSH(&outcome.findings, unknown_verb(&request->line, at));
            return outcome;
        }
        if (slice_is(request->op->verb, "help")) {
            outcome.result = cli_help_result(true, described);
            outcome.text = cli_help_verb(described);
        } else {
            struct cli_op_list single = {.at = (struct cli_op_spec *)described, .count = 1};
            outcome.result = cli_ops_result(&single);
            outcome.text = cli_ops_text(&single);
        }
        return outcome;
    }
    if (slice_is(request->op->verb, "help")) {
        outcome.result = cli_help_result(false, nullptr);
        outcome.text = cli_help_top();
    } else {
        const struct cli_table *table = cli_table();
        outcome.result = cli_ops_result(&table->operations);
        outcome.text = cli_ops_text(&table->operations);
    }
    return outcome;
}


static struct cli_outcome run_explain(const struct cli_request *request) {
    struct cli_explain_result found = cli_explain_run(request->has_target, request->target);
    if (found.found)
        return cli_outcome_new(found.result, found.text);
    uint32_t at = target_at(&request->line, true, request->target);
    struct json diagnostic =
        refusal(&EXPLAIN_UNKNOWN_ID, format("no diagnostic has the id `{}`", request->target),
                line_token(&request->line, at));
    set_expected(&diagnostic,
                 slice_starts(request->target, TEXT("web."))
                     ? TEXT("a diagnostic id; the static web build's `web.*` ids are in "
                            "web/REFERENCE.md#refusals")
                     : TEXT("a diagnostic id"));
    set_actual(&diagnostic, format("`{}`", request->target));
    suggest(&diagnostic, &request->line, at, nearest(request->target, cli_explain_ids()));
    add_fix(&diagnostic,
            cli_fix_command(TEXT("List the ids"), APPLICABILITY_MACHINE_APPLICABLE,
                            TEXTS(TEXT("exact"), TEXT("explain"))));
    struct json_list findings = {};
    PUSH(&findings, diagnostic);
    return cli_outcome_refused(findings);
}

static bool argv_has_flag(const struct cli_request *request, struct slice name) {
    EACH (word, request->argv) {
        if (!slice_starts(*word, TEXT("--")))
            continue;
        struct slice body = slice_from(*word, 2);
        uint32_t eq = slice_find(body, TEXT("="), 0);
        if (eq != NONE)
            body.length = eq;
        if (slice_equal(body, name))
            return true;
    }
    return false;
}

static struct cli_outcome run_fix(const struct cli_request *request) {
    struct cli_fix_request fix = {
        .cwd = cli_cwd(),
        .target = request->target,
        .dry_run = argv_has_flag(request, TEXT("dry-run")),
        .argv = request->argv,
    };
    struct cli_fix_result out = {};
    cli_fix_run(&fix, &out);
    struct cli_outcome outcome = {.result = out.result, .text = out.text};
    EACH (finding, out.findings)
        PUSH(&outcome.findings, cli_fix_diagnostic_json(finding));
    EACH (item, out.next)
        PUSH(&outcome.next, ((struct cli_next){item->argv, item->why, item->applicability}));
    EACH (item, out.artifacts)
        PUSH(&outcome.artifacts,
             ((struct cli_artifact){item->path, item->revision, item->bytes}));
    return outcome;
}

static struct cli_outcome run_feedback(const struct cli_request *request) {
    struct cli_feedback_request feedback =
        cli_feedback_request_new(cli_cwd(), request->has_target ? request->target : (struct slice){});
    EACH (spec, request->op->args) {
        const struct json *value = json_get(&request->args, spec->name);
        if (!value || value->kind == JSON_NULL)
            continue;
        if (slice_is(spec->kind, "integer")) {
            int64_t number = value->kind == JSON_SIGNED ? value->negative : (int64_t)value->whole;
            cli_feedback_request_set_integer(&feedback, spec->name, number);
        } else if (value->kind == JSON_STRING)
            cli_feedback_request_set_string(&feedback, spec->name, value->string);
    }
    const struct slice names[] = {TEXT("surface"), TEXT("include-surface"), TEXT("yes")};
    for (size_t i = 0; i < sizeof names / sizeof *names; i++)
        if (argv_has_flag(request, names[i]))
            cli_feedback_request_set_flag(&feedback, names[i]);
    return cli_feedback_run(&feedback);
}

// ---- Entry points ---------------------------------------------------------------

bool cli_builtin_wants(int argc, char **argv) {
    if (argc < 2)
        return true;
    uint32_t at = 0;
    for (int i = 1; i < argc; i++) {
        struct slice word = slice_of(argv[i]);
        if (!(word.length > 1 && word.at[0] == '-')) {
            at = (uint32_t)i;
            break;
        }
    }
    if (!at)
        return true;
    struct slice first = slice_of(argv[at]);
    if (slice_is(first, "module")) {
        for (uint32_t i = at + 1; i < (uint32_t)argc; i++) {
            struct slice word = slice_of(argv[i]);
            if (word.length > 1 && word.at[0] == '-')
                continue;
            return !slice_is(word, "install");
        }
        return true;
    }
    if (slice_in(first, "plan", "build", "mobile", "test", "check", "site",
                 "site-game", "macos-stage"))
        return false;
    const struct cli_table *table = cli_table();
    const struct cli_op_spec *matched = nullptr;
    EACH (op, table->operations) {
        struct slice_list words = slice_split(op->verb, TEXT(" "));
        bool fits = at + words.count <= (uint32_t)argc;
        for (uint32_t k = 0; fits && k < words.count; k++)
            fits = slice_equal(slice_of(argv[at + k]), words.at[k]);
        if (fits && (!matched || op->verb.length > matched->verb.length))
            matched = op;
    }
    if (!matched)
        return true;
    if (slice_is(matched->verb, "select")) {
        // The plan selector helper keeps its own `select` spelling.
        for (int i = 1; i < argc; i++) {
            struct slice word = slice_of(argv[i]);
            if (slice_is(word, "--font-stacks") || slice_ends(word, TEXT(".plan")))
                return false;
        }
        return true;
    }
    if (slice_is(matched->verb, "why")) {
        // Only the build-record branch is ported: a path-like subject (or the macOS
        // publication record). Session subjects belong to the session port.
        const struct cli_table *table2 = cli_table();
        uint32_t verb_end = at + slice_split(matched->verb, TEXT(" ")).count;
        for (uint32_t i = verb_end; i < (uint32_t)argc; i++) {
            struct slice word = slice_of(argv[i]);
            if (slice_starts(word, TEXT("--property")))
                return false;
            if (word.length > 1 && word.at[0] == '-')
                continue;
            bool is_host = false;
            EACH (h, table2->hosts)
                if (slice_equal(*h, word))
                    is_host = true;
            if (is_host)
                return false;
            return slice_is(word, "macos/publication") || slice_is(word, ".")
                   || slice_is(word, "..") || slice_starts(word, TEXT("/"))
                   || slice_starts(word, TEXT("./")) || slice_starts(word, TEXT("../"));
        }
        return false;
    }
    return slice_in(matched->verb, "help", "version", "ops", "explain", "fix", "governs",
                    "feedback", "cache", "why", "lsp", "leases", "checkpoint", "handles", "close",
                    "requests", "answer", "wait", "press", "type", "back", "show", "scroll",
                    "clock", "select", "deselect", "reopen", "open", "set-token", "set-style",
                    "undo", "dev", "verify", "migrate", "symbolicate");
}

int cli_builtin_run(int argc, char **argv) {
    int64_t started = clock_monotonic();
    struct arena *arena = arena_begin();
    struct cli_parse_result parsed = parse_command(argc, argv);
    struct slice_list receipt_argv = parsed.line.argv;
    if (!receipt_argv.count) {
        PUSH(&receipt_argv, TEXT("exact"));
        for (int i = 1; i < argc; i++)
            PUSH(&receipt_argv, slice_of(argv[i]));
    }
    bool strict = false;
    bool json = false;
    for (int i = 1; i < argc; i++) {
        strict |= slice_is(slice_of(argv[i]), "--strict");
        json |= slice_is(slice_of(argv[i]), "--json");
    }
    struct cli_outcome outcome = {};
    struct cli_receipt receipt = {.argv = receipt_argv, .input = json_null()};
    bool has_verb = parsed.has_verb;
    struct slice verb = parsed.verb;
    if (!parsed.ok) {
        outcome = cli_outcome_refused(parsed.errors);
    } else {
        receipt.input = parsed.request.input;
        strict = parsed.request.flag_strict;
        json = parsed.request.flag_json;
        struct slice op_verb = parsed.request.op->verb;
        if (slice_is(op_verb, "version")) {
            outcome.result = cli_version_result();
            outcome.text = cli_version_text();
        } else if (slice_is(op_verb, "help") || slice_is(op_verb, "ops"))
            outcome = describe(&parsed.request);
        else if (slice_is(op_verb, "explain"))
            outcome = run_explain(&parsed.request);
        else if (slice_is(op_verb, "fix"))
            outcome = run_fix(&parsed.request);
        else if (slice_is(op_verb, "governs"))
            outcome = cli_governs_run(
                parsed.request.has_target
                    ? (struct slice_option){true, parsed.request.target}
                    : (struct slice_option){},
                cli_cwd());
        else if (slice_is(op_verb, "feedback"))
            outcome = run_feedback(&parsed.request);
        else if (slice_is(op_verb, "why"))
            outcome = cli_why_run(parsed.request.has_target, parsed.request.target);
        else if (slice_is(op_verb, "migrate")) {
            struct cli_session_params params = {
                .cwd = cli_cwd(),
                .op = parsed.request.op,
                .has_host = parsed.request.has_host,
                .host = parsed.request.host,
                .has_target = parsed.request.has_target,
                .target = parsed.request.target,
                .args = parsed.request.args,
                .argv = parsed.request.argv,
            };
            outcome = cli_migrate(&params);
        } else if (slice_is(op_verb, "symbolicate")) {
            struct cli_session_params params = {
                .cwd = cli_cwd(),
                .op = parsed.request.op,
                .has_host = parsed.request.has_host,
                .host = parsed.request.host,
                .has_target = parsed.request.has_target,
                .target = parsed.request.target,
                .args = parsed.request.args,
                .argv = parsed.request.argv,
            };
            outcome = cli_symbolicate(&params);
        } else if (slice_is(op_verb, "module")) {
            struct cli_session_params params = {
                .cwd = cli_cwd(),
                .op = parsed.request.op,
                .has_host = parsed.request.has_host,
                .host = parsed.request.host,
                .has_target = parsed.request.has_target,
                .target = parsed.request.target,
                .args = parsed.request.args,
                .argv = parsed.request.argv,
            };
            outcome = cli_module_actions(&params);
        } else if (slice_in(op_verb, "open", "checkpoint", "handles", "close", "requests", "answer",
                            "wait", "press", "type", "back", "show", "scroll", "clock", "select",
                            "deselect", "reopen", "set-token", "set-style", "undo")) {
            struct cli_session_params params = {
                .cwd = cli_cwd(),
                .op = parsed.request.op,
                .has_host = parsed.request.has_host,
                .host = parsed.request.host,
                .has_target = parsed.request.has_target,
                .target = parsed.request.target,
                .args = parsed.request.args,
                .argv = parsed.request.argv,
            };
            outcome = cli_session_run(&params);
            if (slice_is(op_verb, "wait"))
                cli_verify_replay_next(&outcome);
        } else if (slice_is(op_verb, "verify")) {
            struct cli_session_params params = {
                .cwd = cli_cwd(),
                .op = parsed.request.op,
                .has_host = parsed.request.has_host,
                .host = parsed.request.host,
                .has_target = parsed.request.has_target,
                .target = parsed.request.target,
                .args = parsed.request.args,
                .argv = parsed.request.argv,
            };
            outcome = cli_verify_run(&params);
        } else if (slice_is(op_verb, "dev")) {
            struct cli_session_params params = {
                .cwd = cli_cwd(),
                .op = parsed.request.op,
                .has_host = parsed.request.has_host,
                .host = parsed.request.host,
                .has_target = parsed.request.has_target,
                .target = parsed.request.target,
                .args = parsed.request.args,
                .argv = parsed.request.argv,
            };
            outcome = cli_dev_run(&params);
        } else if (slice_is(op_verb, "leases"))
            outcome = cli_leases_run();
        else if (slice_is(op_verb, "cache"))
            outcome = cli_cache_run(parsed.request.has_target
                                        ? (struct slice_option){true, parsed.request.target}
                                        : (struct slice_option){});
        else
            outcome = describe(&parsed.request);
    }
    if (parsed.ok && slice_is(parsed.request.op->verb, "lsp") && parsed.request.flag_json)
        outcome = cli_outcome_new(cli_lsp_capabilities(false), (struct slice){});
    else if (parsed.ok && slice_is(parsed.request.op->verb, "lsp") && !parsed.request.flag_json) {
        struct cli_lsp_result served = cli_lsp_run(cli_cwd(), false);
        if (served.served) {
            arena_end(arena);
            return 0;
        }
        outcome = served.outcome;
        receipt.input = parsed.request.input;
        strict = parsed.request.flag_strict;
        json = false;
    }
    receipt.elapsed_ms = cli_elapsed_ms(started);
    struct cli_envelope envelope =
        cli_envelope_new(has_verb, verb, outcome, receipt, strict);
    if (parsed.ok)
        cli_feedback_record_cli_exit(cli_cwd(), verb,
                                     parsed.request.has_host
                                         ? (struct slice_option){true, parsed.request.host}
                                         : (struct slice_option){},
                                     &envelope);
    int status = cli_emit(&envelope, json);
    arena_end(arena);
    return status;
}
