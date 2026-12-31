// cli/src/help.rs, cli/src/schema.rs and cli/src/ops/{help,version,operations}.rs
#include "cli-help.h"
#include "../base/outside.h"

static const char ENVELOPE_SCHEMA[] = {
#embed "../../../cli/tables/envelope.schema.json" suffix(, 0)
};
static const char RECORD_SCHEMA[] = {
#embed "../../../diag/tables/record.schema.json" suffix(, 0)
};

static void push_joined(struct builder *out, struct slice prefix, struct slice_list items) {
    for (uint32_t i = 0; i < items.count; i++) {
        if (i)
            put(out, TEXT(", "));
        put(out, prefix);
        put(out, items.at[i]);
    }
}

static void flag_lines(struct builder *out, struct cli_flag_list flags) {
    uint32_t width = 0;
    EACH (f, flags)
        if (f->name.length > width)
            width = f->name.length;
    EACH (f, flags) {
        put(out, TEXT("  --"));
        put(out, f->name);
        put_bytes(out, ' ', width - f->name.length + 2);
        put(out, f->help);
        put_byte(out, '\n');
    }
}

void cli_op_usage_into(struct builder *out, const struct cli_op_spec *op) {
    put(out, TEXT("exact "));
    put(out, op->verb);
    if (op->hosts.count)
        put(out, cli_op_requires_host(op) ? TEXT(" <host>") : TEXT(" [host]"));
    if (op->has_target) {
        put(out, op->target.required ? TEXT(" <") : TEXT(" ["));
        put(out, op->target.name);
        put(out, op->target.required ? TEXT(">") : TEXT("]"));
        if (op->target.many)
            put(out, TEXT("..."));
    }
    EACH (a, op->args) {
        put(out, a->required ? TEXT(" ") : TEXT(" ["));
        put(out, a->positional ? TEXT("<") : TEXT("--"));
        put(out, a->name);
        if (!a->positional) {
            put(out, TEXT(" <"));
            put(out, a->kind);
        }
        put(out, TEXT(">"));
        if (!a->required)
            put(out, TEXT("]"));
        if (a->many)
            put(out, TEXT("..."));
    }
    EACH (f, op->flags) {
        put(out, TEXT(" [--"));
        put(out, f->name);
        put(out, TEXT("]"));
    }
}

struct slice cli_help_top(void) {
    const struct cli_table *table = cli_table();
    struct builder out = {};
    uint32_t width = 0;
    EACH (op, table->operations)
        if (op->verb.length > width)
            width = op->verb.length;
    put(&out, TEXT("exact: Exact's one command.\n\nUsage: exact <verb> [host] [target] [--flag]...\n\nVerbs:\n"));
    EACH (op, table->operations) {
        put(&out, TEXT("  "));
        put(&out, op->verb);
        put_bytes(&out, ' ', width - op->verb.length + 2);
        put(&out, op->summary);
        put_byte(&out, '\n');
    }
    put(&out, TEXT("\nHosts: "));
    push_joined(&out, (struct slice){}, table->hosts);
    put(&out, TEXT(". Each verb's help names the hosts it runs on.\n\nFlags, for every verb:\n"));
    flag_lines(&out, table->flags);
    put(&out, TEXT("\nExit codes: 0 pass, 1 findings, 2 usage, 3 environment, 4 internal error.\n"
                   "`exact help <verb>` describes a verb; `exact ops` prints the table with its schemas.\n"));
    return built(&out);
}

struct slice cli_help_verb(const struct cli_op_spec *op) {
    const struct cli_table *table = cli_table();
    struct builder out = {};
    put(&out, TEXT("exact "));
    put(&out, op->verb);
    put(&out, TEXT(": "));
    put(&out, op->summary);
    put(&out, TEXT("\n\nUsage: "));
    cli_op_usage_into(&out, op);
    put(&out, TEXT("\n\n"));
    put(&out, op->description);
    put(&out, TEXT("\n\nHosts: "));
    if (!op->hosts.count && !op->engine)
        put(&out, TEXT("none; it takes no host.\n"));
    else if (!op->hosts.count)
        put(&out, TEXT("the session's engine.\n"));
    else if (!op->engine && op->has_without_host) {
        push_joined(&out, (struct slice){}, op->hosts);
        put(&out, TEXT("; optional (with none, "));
        put(&out, op->without_host);
        put(&out, TEXT(").\n"));
    } else {
        push_joined(&out, (struct slice){}, op->hosts);
        put(&out, op->engine ? TEXT("; or none, for the session's engine.\n")
                             : TEXT("; it needs one.\n"));
    }
    if (op->has_target) {
        put(&out, TEXT("Target: <"));
        put(&out, op->target.name);
        put(&out, TEXT(">, "));
        put(&out, op->target.required ? TEXT("required") : TEXT("optional"));
        put(&out, TEXT(". "));
        put(&out, op->target.help);
        put(&out, TEXT("\n"));
    } else
        put(&out, TEXT("Target: none.\n"));
    if (op->args.count) {
        put(&out, TEXT("Arguments:\n"));
        EACH (a, op->args) {
            put(&out, a->positional ? TEXT("  <") : TEXT("  --"));
            put(&out, a->name);
            if (!a->positional) {
                put(&out, TEXT(" <"));
                put(&out, a->kind);
            }
            put(&out, TEXT(">  "));
            put(&out, a->required ? TEXT("required") : TEXT("optional"));
            put(&out, TEXT(". "));
            put(&out, a->help);
            put(&out, TEXT("\n"));
        }
    }
    if (op->flags.count) {
        put(&out, TEXT("Flags:\n"));
        flag_lines(&out, op->flags);
    }
    put(&out, TEXT("Global flags: "));
    EACH (f, table->flags) {
        if (f != table->flags.at)
            put(&out, TEXT(", "));
        put(&out, TEXT("--"));
        put(&out, f->name);
    }
    put(&out, TEXT(".\nSide effects: "));
    if (!op->side_effects.count)
        put(&out, TEXT("none"));
    else
        push_joined(&out, (struct slice){}, op->side_effects);
    put_format(&out, ".\nProgress: {}. Cancellation: {}.\nRefusals: ", op->progress, op->cancellation);
    if (op->refusals.count) {
        push_joined(&out, (struct slice){}, op->refusals);
        put(&out, TEXT(", and "));
    }
    put(&out, TEXT("the parser's.\n`exact explain <id>` explains a refusal.\n"));
    return built(&out);
}

static struct slice hosts_text(const struct cli_op_spec *op) {
    if (!op->hosts.count)
        return op->engine ? TEXT("engine") : TEXT("-");
    struct builder out = {};
    for (uint32_t i = 0; i < op->hosts.count; i++) {
        if (i)
            put_byte(&out, ',');
        put(&out, op->hosts.at[i]);
    }
    return built(&out);
}

struct slice cli_ops_text(const struct cli_op_list *rows) {
    uint32_t width = 4;
    EACH (op, *rows)
        if (op->verb.length > width)
            width = op->verb.length;
    struct builder out = {};
    EACH (op, *rows) {
        put(&out, op->verb);
        put_bytes(&out, ' ', width - op->verb.length);
        put(&out, TEXT("  "));
        struct slice hosts = hosts_text(op);
        put(&out, hosts);
        if (hosts.length < 8)
            put_bytes(&out, ' ', 8 - hosts.length);
        put(&out, TEXT("  "));
        put(&out, op->summary);
        put_byte(&out, '\n');
    }
    put(&out, TEXT("\n`exact help <verb>` or `exact ops --json` gives each row whole.\n"));
    return built(&out);
}

// ---- Schemas --------------------------------------------------------------------

static struct json parse_json(struct slice text, struct slice what) {
    struct json value = {};
    struct slice error = {};
    if (!json_parse(text, &value, &error))
        panic(format("{} is not JSON: {}", what, error));
    return value;
}

static struct slice_json_map map_without(struct slice_json_map map, struct slice key) {
    struct slice_json_map out = {};
    EACH (entry, map)
        if (!slice_equal(entry->key, key))
            slice_json_map_put(&out, entry->key, entry->value);
    return out;
}

static struct json flag_schema_entry(struct slice help) {
    struct json value = json_object();
    json_set(&value, TEXT("type"), json_text(TEXT("boolean")));
    json_set(&value, TEXT("description"), json_text(help));
    return value;
}

struct json cli_schema_input(const struct cli_op_spec *op) {
    const struct cli_table *table = cli_table();
    struct json host = json_object();
    if (!op->hosts.count) {
        json_set(&host, TEXT("type"), json_text(TEXT("null")));
        json_set(&host, TEXT("description"),
                 json_text(op->engine ? TEXT("None: the session's engine.") : TEXT("It takes no host.")));
    } else if (!op->engine && !op->has_without_host) {
        json_set(&host, TEXT("enum"), json_texts(op->hosts));
    } else {
        struct json_list list = {};
        EACH (h, op->hosts)
            PUSH(&list, json_text(*h));
        PUSH(&list, json_null());
        json_set(&host, TEXT("enum"), json_array(list));
        struct slice description = op->has_without_host
                                      ? format("When the host is null, the command {}.", op->without_host)
                                      : TEXT("None: the session's engine.");
        json_set(&host, TEXT("description"), json_text(description));
    }
    struct json target = json_object();
    struct json more = {};
    bool has_more = false;
    if (!op->has_target) {
        json_set(&target, TEXT("type"), json_text(TEXT("null")));
        json_set(&target, TEXT("description"), json_text(TEXT("It takes no target.")));
    } else {
        if (op->target.required)
            json_set(&target, TEXT("type"), json_text(TEXT("string")));
        else
            json_set(&target, TEXT("type"),
                     JSON_LIST(json_text(TEXT("string")), json_text(TEXT("null"))));
        json_set(&target, TEXT("description"), json_text(op->target.help));
        if (op->target.many) {
            has_more = true;
            more = json_object();
            json_set(&more, TEXT("type"), json_text(TEXT("array")));
            json_set(&more, TEXT("items"), OBJECT({TEXT("type"), json_text(TEXT("string"))}));
            json_set(&more, TEXT("description"),
                     json_text(format("Each further `{}`, when there is more than one.",
                                      op->target.name)));
        }
    }
    struct json flags = json_object();
    EACH (f, table->flags)
        json_set(&flags, f->name, flag_schema_entry(f->help));
    EACH (f, op->flags)
        json_set(&flags, f->name, flag_schema_entry(f->help));
    struct json_list flag_names = {};
    EACH (entry, flags.object)
        PUSH(&flag_names, json_text(entry->key));
    struct json args = json_object();
    struct json_list arg_names = {};
    EACH (a, op->args) {
        if (!a->omit_if_absent)
            PUSH(&arg_names, json_text(a->name));
        struct slice kind = slice_is(a->kind, "integer") ? TEXT("integer") : TEXT("string");
        struct json type = {};
        if (a->many)
            type = JSON_LIST(json_text(TEXT("array")), json_text(TEXT("null")));
        else if (a->required)
            type = json_text(kind);
        else
            type = JSON_LIST(json_text(kind), json_text(TEXT("null")));
        struct json arg = json_object();
        json_set(&arg, TEXT("type"), type);
        json_set(&arg, TEXT("description"), json_text(a->help));
        if (a->many)
            json_set(&arg, TEXT("items"), OBJECT({TEXT("type"), json_text(TEXT("string"))}));
        if (a->ranged) {
            json_set(&arg, TEXT("minimum"), json_i64(a->minimum));
            json_set(&arg, TEXT("maximum"), json_i64(a->maximum));
        }
        json_set(&args, a->name, arg);
    }
    struct json properties = json_object();
    json_set(&properties, TEXT("host"), host);
    json_set(&properties, TEXT("target"), target);
    struct json flags_prop = json_object();
    json_set(&flags_prop, TEXT("type"), json_text(TEXT("object")));
    json_set(&flags_prop, TEXT("additionalProperties"), json_bool(false));
    json_set(&flags_prop, TEXT("required"), json_array(flag_names));
    json_set(&flags_prop, TEXT("properties"), flags);
    json_set(&properties, TEXT("flags"), flags_prop);
    struct json args_prop = json_object();
    json_set(&args_prop, TEXT("type"), json_text(TEXT("object")));
    json_set(&args_prop, TEXT("additionalProperties"), json_bool(false));
    json_set(&args_prop, TEXT("required"), json_array(arg_names));
    json_set(&args_prop, TEXT("properties"), args);
    json_set(&properties, TEXT("args"), args_prop);
    if (has_more)
        json_set(&properties, TEXT("more"), more);
    struct json schema = json_object();
    json_set(&schema, TEXT("$schema"), json_text(TEXT("https://json-schema.org/draft/2020-12/schema")));
    json_set(&schema, TEXT("title"), json_text(format("exact {}: input", op->verb)));
    json_set(&schema, TEXT("type"), json_text(TEXT("object")));
    json_set(&schema, TEXT("additionalProperties"), json_bool(false));
    json_set(&schema, TEXT("required"),
             JSON_LIST(json_text(TEXT("host")), json_text(TEXT("target")), json_text(TEXT("flags")),
                       json_text(TEXT("args"))));
    json_set(&schema, TEXT("properties"), properties);
    return schema;
}

struct json cli_schema_output(const struct cli_op_spec *op) {
    struct json schema = parse_json((struct slice){ENVELOPE_SCHEMA, sizeof ENVELOPE_SCHEMA - 1},
                                    TEXT("tables/envelope.schema.json"));
    struct json result = parse_json(op->output, format("the output of `{}`", op->verb));
    if (op->has_output_defs) {
        const struct cli_table *table = cli_table();
        struct json *shared = slice_json_map_get(table->output_defs, op->output_defs);
        if (!shared)
            panic(format("unknown output_defs `{}`", op->output_defs));
        if (json_get(&result, TEXT("$defs")))
            panic(format("`{}`: output defines $defs twice", op->verb));
        json_set(&result, TEXT("$defs"), parse_json(shared->string, op->output_defs));
    }
    struct json record = parse_json((struct slice){RECORD_SCHEMA, sizeof RECORD_SCHEMA - 1},
                                    TEXT("the record schema"));
    struct json *record_defs = json_get(&record, TEXT("$defs"));
    if (!record_defs || record_defs->kind != JSON_OBJECT)
        panic(TEXT("the record schema has no $defs"));
    struct json defs = json_object();
    EACH (entry, record_defs->object)
        slice_json_map_put(&defs.object, entry->key, entry->value);
    if (result.kind == JSON_OBJECT) {
        struct json *own = json_get(&result, TEXT("$defs"));
        if (own && own->kind == JSON_OBJECT) {
            EACH (entry, own->object) {
                if (json_get(&defs, entry->key))
                    panic(format("`{}` output's $defs.{} shadows the record's", op->verb,
                                 entry->key));
                json_set(&defs, entry->key, entry->value);
            }
            result.object = map_without(result.object, TEXT("$defs"));
        }
    }
    struct json request = cli_schema_input(op);
    request.object = map_without(request.object, TEXT("$schema"));
    json_set(&defs, TEXT("input"), request);
    struct json *props = json_get(&schema, TEXT("properties"));
    if (!props || props->kind != JSON_OBJECT)
        panic(TEXT("the envelope schema has properties"));
    json_set(props, TEXT("verb"), OBJECT({TEXT("const"), json_text(op->verb)}));
    struct json_list results = {};
    PUSH(&results, OBJECT({TEXT("type"), json_text(TEXT("null"))}));
    PUSH(&results, result);
    if (op->has_refused)
        PUSH(&results, parse_json(op->refused, format("the refused result of `{}`", op->verb)));
    json_set(props, TEXT("result"), OBJECT({TEXT("anyOf"), json_array(results)}));
    struct json *receipt = json_get(props, TEXT("receipt"));
    struct json *receipt_props =
        receipt && receipt->kind == JSON_OBJECT ? json_get(receipt, TEXT("properties")) : nullptr;
    if (receipt_props)
        json_set(receipt_props, TEXT("input"),
                 OBJECT({TEXT("anyOf"),
                         JSON_LIST(OBJECT({TEXT("type"), json_text(TEXT("null"))}),
                                   OBJECT({TEXT("$ref"),
                                           json_text(TEXT("#/$defs/input"))}))}));
    json_set(&schema, TEXT("title"), json_text(format("exact {}: output", op->verb)));
    json_set(&schema, TEXT("$defs"), defs);
    return schema;
}

static struct json flags_json(struct cli_flag_list flags) {
    struct json_list out = {};
    EACH (f, flags)
        PUSH(&out, OBJECT({TEXT("name"), json_text(f->name)}, {TEXT("help"), json_text(f->help)}));
    return json_array(out);
}

struct json cli_ops_row(const struct cli_op_spec *op) {
    struct json row = json_object();
    json_set(&row, TEXT("verb"), json_text(op->verb));
    json_set(&row, TEXT("summary"), json_text(op->summary));
    json_set(&row, TEXT("description"), json_text(op->description));
    json_set(&row, TEXT("hosts"), json_texts(op->hosts));
    json_set(&row, TEXT("engine"), json_bool(op->engine));
    if (op->has_target)
        json_set(&row, TEXT("target"),
                 OBJECT({TEXT("name"), json_text(op->target.name)},
                        {TEXT("required"), json_bool(op->target.required)},
                        {TEXT("many"), json_bool(op->target.many)},
                        {TEXT("help"), json_text(op->target.help)}));
    else
        json_set(&row, TEXT("target"), json_null());
    json_set(&row, TEXT("flags"), flags_json(op->flags));
    struct json_list args = {};
    EACH (a, op->args)
        PUSH(&args, OBJECT({TEXT("name"), json_text(a->name)}, {TEXT("type"), json_text(a->kind)},
                           {TEXT("required"), json_bool(a->required)},
                           {TEXT("help"), json_text(a->help)}));
    json_set(&row, TEXT("args"), json_array(args));
    json_set(&row, TEXT("side_effects"), json_texts(op->side_effects));
    json_set(&row, TEXT("progress"), json_text(op->progress));
    json_set(&row, TEXT("cancellation"), json_text(op->cancellation));
    json_set(&row, TEXT("refusals"), json_texts(op->refusals));
    json_set(&row, TEXT("input_schema"), cli_schema_input(op));
    json_set(&row, TEXT("output_schema"), cli_schema_output(op));
    return row;
}

struct json cli_ops_result(const struct cli_op_list *rows) {
    const struct cli_table *table = cli_table();
    struct json result = json_object();
    json_set(&result, TEXT("hosts"), json_texts(table->hosts));
    json_set(&result, TEXT("flags"), flags_json(table->flags));
    json_set(&result, TEXT("refusals"), json_texts(table->refusals));
    json_set(&result, TEXT("budget"),
             OBJECT({TEXT("verbs"), json_u64(table->budget.verbs)},
                    {TEXT("help_bytes"), json_u64(table->budget.help_bytes)}));
    struct json_list operations = {};
    EACH (op, *rows)
        PUSH(&operations, cli_ops_row(op));
    json_set(&result, TEXT("operations"), json_array(operations));
    return result;
}

struct json cli_version_result(void) {
    const struct cli_table *table = cli_table();
    struct json result = json_object();
    json_set(&result, TEXT("tool"), json_text(TEXT("exact")));
    json_set(&result, TEXT("version"), json_text(TEXT("0.1.0")));
    json_set(&result, TEXT("envelope"), json_u64(1));
    json_set(&result, TEXT("verbs"), json_u64(table->operations.count));
    json_set(&result, TEXT("diagnostics"), json_u64(IDS_ALL.count));
    return result;
}

struct slice cli_version_text(void) {
    const struct cli_table *table = cli_table();
    return format("exact 0.1.0 (envelope 1; {} verbs, {} diagnostic ids)", table->operations.count,
                  IDS_ALL.count);
}

struct json cli_help_result(bool has_verb, const struct cli_op_spec *op) {
    struct json result = json_object();
    json_set(&result, TEXT("verb"), has_verb ? json_text(op->verb) : json_null());
    json_set(&result, TEXT("text"), json_text(has_verb ? cli_help_verb(op) : cli_help_top()));
    return result;
}
