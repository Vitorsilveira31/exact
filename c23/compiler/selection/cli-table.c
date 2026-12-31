// cli/src/spec.rs and the operation rows generated from cli/tables/operations.toml
#include "cli-table.h"
#include "../base/outside.h"

static const char OPERATIONS_TOML[] = {
#embed "../../../cli/tables/operations.toml" suffix(, 0)
};

static struct slice text_or(const struct json *object, struct slice key) {
    const struct json *value = json_get(object, key);
    return value && value->kind == JSON_STRING ? value->string : (struct slice){};
}

static bool bool_or(const struct json *object, struct slice key, bool fallback) {
    const struct json *value = json_get(object, key);
    return value && value->kind == JSON_BOOL ? value->boolean : fallback;
}

static struct slice_list texts(const struct json *object, struct slice key) {
    struct slice_list out = {};
    const struct json *value = json_get(object, key);
    if (!value || value->kind != JSON_ARRAY)
        return out;
    EACH (item, value->array)
        if (item->kind == JSON_STRING)
            PUSH(&out, item->string);
    return out;
}

static bool integer(const struct json *value, int64_t *out) {
    if (!value)
        return false;
    if (value->kind == JSON_SIGNED) {
        *out = value->negative;
        return true;
    }
    if (value->kind == JSON_UNSIGNED) {
        *out = (int64_t)value->whole;
        return true;
    }
    return false;
}

static void read_flags_key(const struct json *object, struct slice key, struct cli_flag_list *out) {
    const struct json *value = json_get(object, key);
    if (!value || value->kind != JSON_ARRAY)
        return;
    EACH (item, value->array) {
        if (item->kind != JSON_OBJECT)
            continue;
        PUSH(out, ((struct cli_flag_spec){text_or(item, TEXT("name")), text_or(item, TEXT("help"))}));
    }
}

static void read_flags(const struct json *object, struct cli_flag_list *out) {
    read_flags_key(object, TEXT("flags"), out);
}

static void read_args(const struct json *object, struct cli_arg_list *out) {
    const struct json *value = json_get(object, TEXT("args"));
    if (!value || value->kind != JSON_ARRAY)
        return;
    EACH (item, value->array) {
        if (item->kind != JSON_OBJECT)
            continue;
        struct cli_arg_spec arg = {
            .name = text_or(item, TEXT("name")),
            .kind = text_or(item, TEXT("type")),
            .help = text_or(item, TEXT("help")),
            .required = bool_or(item, TEXT("required"), false),
            .positional = bool_or(item, TEXT("positional"), false),
            .many = bool_or(item, TEXT("many"), false),
            .omit_if_absent = bool_or(item, TEXT("omit_if_absent"), false),
        };
        int64_t minimum, maximum;
        if (integer(json_get(item, TEXT("min")), &minimum)
            && integer(json_get(item, TEXT("max")), &maximum)) {
            arg.ranged = true;
            arg.minimum = minimum;
            arg.maximum = maximum;
        }
        PUSH(out, arg);
    }
}

static void read_target(const struct json *object, struct cli_op_spec *op) {
    const struct json *target = json_get(object, TEXT("target"));
    if (!target || target->kind != JSON_OBJECT)
        return;
    op->has_target = true;
    op->target.name = text_or(target, TEXT("name"));
    op->target.help = text_or(target, TEXT("help"));
    op->target.required = bool_or(target, TEXT("required"), false);
    op->target.many = bool_or(target, TEXT("many"), false);
}

static struct slice option_text(const struct json *object, struct slice key, bool *some) {
    const struct json *value = json_get(object, key);
    *some = value && value->kind == JSON_STRING;
    return *some ? value->string : (struct slice){};
}

static void read_operation(const struct json *item, struct cli_op_spec *op) {
    op->verb = text_or(item, TEXT("verb"));
    op->summary = text_or(item, TEXT("summary"));
    op->description = text_or(item, TEXT("description"));
    op->handler = text_or(item, TEXT("handler"));
    op->hosts = texts(item, TEXT("hosts"));
    op->engine = bool_or(item, TEXT("engine"), false);
    op->without_host = option_text(item, TEXT("without_host"), &op->has_without_host);
    read_target(item, op);
    read_flags(item, &op->flags);
    read_args(item, &op->args);
    op->side_effects = texts(item, TEXT("side_effects"));
    op->progress = text_or(item, TEXT("progress"));
    op->cancellation = text_or(item, TEXT("cancellation"));
    op->refusals = texts(item, TEXT("refusals"));
    op->output = text_or(item, TEXT("output"));
    op->output_defs = option_text(item, TEXT("output_defs"), &op->has_output_defs);
    op->refused = option_text(item, TEXT("refused"), &op->has_refused);
}

static void read_sections(const struct json *doc, struct cli_section_list *out) {
    const struct json *value = json_get(doc, TEXT("section"));
    if (!value || value->kind != JSON_ARRAY)
        return;
    EACH (item, value->array) {
        if (item->kind != JSON_OBJECT)
            continue;
        PUSH(out, ((struct cli_section_spec){text_or(item, TEXT("title")),
                                             texts(item, TEXT("verbs"))}));
    }
}

static void build_table(struct cli_table *table, const struct json *doc) {
    table->hosts = texts(doc, TEXT("hosts"));
    read_flags_key(doc, TEXT("flag"), &table->flags);
    table->refusals = texts(doc, TEXT("refusals"));
    const struct json *budget = json_get(doc, TEXT("budget"));
    int64_t verbs = 0, help_bytes = 0;
    if (integer(json_get(budget, TEXT("verbs")), &verbs))
        table->budget.verbs = (uint32_t)verbs;
    if (integer(json_get(budget, TEXT("help_bytes")), &help_bytes))
        table->budget.help_bytes = (uint32_t)help_bytes;
    const struct json *ops = json_get(doc, TEXT("operation"));
    if (ops && ops->kind == JSON_ARRAY)
        EACH (item, ops->array) {
            if (item->kind != JSON_OBJECT)
                continue;
            struct cli_op_spec op = {};
            read_operation(item, &op);
            PUSH(&table->operations, op);
        }
    read_sections(doc, &table->sections);
    const struct json *output_defs = json_get(doc, TEXT("output_defs"));
    if (output_defs && output_defs->kind == JSON_OBJECT)
        EACH (entry, output_defs->object)
            if (entry->value.kind == JSON_STRING)
                slice_json_map_put(&table->output_defs, entry->key, entry->value);
}

static thread_local bool READY;
static thread_local struct cli_table TABLE;

const struct cli_table *cli_table(void) {
    if (!READY) {
        struct json doc = {};
        struct slice error = {};
        if (!toml_parse((struct slice){OPERATIONS_TOML, sizeof OPERATIONS_TOML - 1}, &doc, &error))
            panic(format("tables/operations.toml does not parse: {}", error));
        if (doc.kind != JSON_OBJECT)
            panic(TEXT("tables/operations.toml is not a table"));
        clear_at_end(&TABLE, sizeof TABLE);
        clear_at_end(&READY, sizeof READY);
        build_table(&TABLE, &doc);
        READY = true;
    }
    return &TABLE;
}

const struct cli_op_spec *cli_table_operation(struct slice verb) {
    const struct cli_table *table = cli_table();
    EACH (op, table->operations)
        if (slice_equal(op->verb, verb))
            return op;
    return nullptr;
}

bool cli_op_requires_host(const struct cli_op_spec *op) {
    return op->hosts.count && !op->engine && !op->has_without_host;
}
