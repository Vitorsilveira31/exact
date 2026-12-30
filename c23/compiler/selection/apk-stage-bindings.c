// android/tool/src/native_views.rs
#include "apk-stage-bindings.h"

struct kotlin_codec {
    struct slice type, read, write;
};

static struct kotlin_codec scalar(struct slice type, struct slice method, struct slice value) {
    return (struct kotlin_codec){type, format("args.{}()", method), format("out.{}({})", method, value)};
}

static bool codec(const struct type_ref *type, struct slice value, uint32_t depth, bool wire_ids,
                  struct kotlin_codec *out, struct slice *error) {
    switch (type->kind) {
    case TYPE_REF_UNIT:
        *out = scalar(TEXT("Unit"), TEXT("unit"), value);
        break;
    case TYPE_REF_BOOL:
        *out = scalar(TEXT("Boolean"), TEXT("boolean"), value);
        break;
    case TYPE_REF_INT:
        *out = scalar(TEXT("Long"), TEXT("integer"), value);
        break;
    case TYPE_REF_FLOAT:
        *out = scalar(TEXT("Double"), TEXT("number"), value);
        break;
    case TYPE_REF_ID:
        if (!wire_ids) {
            struct slice name = codegen_id_type(type->id.entity);
            *out = (struct kotlin_codec){name, format("{}(args.text())", name),
                                         format("out.text({}.value)", value)};
            break;
        }
        [[fallthrough]];
    case TYPE_REF_STRING:
        *out = scalar(TEXT("String"), TEXT("text"), value);
        break;
    case TYPE_REF_BYTES:
        *out = scalar(TEXT("ByteArray"), TEXT("bytes"), value);
        break;
    case TYPE_REF_HANDLE:
        *error = TEXT("Android local calls cannot encode handles");
        return false;
    case TYPE_REF_NAMED: {
        struct slice name = type->named.name;
        *out = (struct kotlin_codec){format("`{}`", name), format("get_{}(args)", name),
                                     format("put_{}(out, {})", name, value)};
        break;
    }
    case TYPE_REF_OPTION: {
        if (type->option.inner->kind == TYPE_REF_OPTION) {
            *error = TEXT("Android providers cannot distinguish nested options");
            return false;
        }
        struct slice item = format("item{}", depth);
        struct kotlin_codec inner;
        TRY(codec(type->option.inner, item, depth + 1, wire_ids, &inner, error));
        *out = (struct kotlin_codec){format("{}?", inner.type), format("args.option {{ {} }}", inner.read),
                                     format("out.option({}) {{ {} -> {} }}", value, item, inner.write)};
        break;
    }
    case TYPE_REF_LIST: {
        struct u32_option max = type->list.max_len;
        uint32_t limit = max.some && max.value < INT32_MAX ? max.value : INT32_MAX;
        struct slice item = format("item{}", depth);
        struct kotlin_codec inner;
        TRY(codec(type->list.item, item, depth + 1, wire_ids, &inner, error));
        *out = (struct kotlin_codec){
            format("List<{}>", inner.type), format("args.list({}) {{ {} }}", limit, inner.read),
            format("out.list({}, {}) {{ {} -> {} }}", value, limit, item, inner.write)};
        break;
    }
    }
    return true;
}

struct kotlin_call {
    struct field_decl_list args;
    const struct type_ref *result;
    struct slice expression;
    bool command;
};
MAP(kotlin_calls, struct slice, struct kotlin_call, slice_order);

static struct slice invoke(struct slice receiver, struct slice name, uint32_t count) {
    struct builder call = {};
    put_format(&call, "{}.`{}`(context", receiver, name);
    for (uint32_t i = 0; i < count; i++)
        put_format(&call, ", a{}", i);
    put(&call, TEXT(")"));
    return built(&call);
}

static bool collect_calls(const struct module_schema *schema, struct slice receiver,
                          struct kotlin_calls *calls, struct slice *error) {
    EACH (op, schema->operations)
        kotlin_calls_put(calls, op->name, (struct kotlin_call){.args = op->args, .result = &op->result});
    EACH (value, schema->published_values)
        kotlin_calls_put(calls, value->name, (struct kotlin_call){.result = &value->ty});
    EACH (stream, schema->streams) {
        struct kotlin_codec item;
        TRY(codec(&stream->item, TEXT("sample"), 0, false, &item, error));
        bool latest = stream->contract.kind == STREAM_CONTRACT_LATEST_VALUE;
        struct slice call =
            format("{} {{ sample: {} ->\n            val out = Answer()\n"
                   "            {}\n            emit(out.finish(), {})\n        }}",
                   invoke(receiver, stream->name, stream->args.count), item.type, item.write, latest);
        kotlin_calls_put(
            calls, stream->name,
            (struct kotlin_call){.args = stream->args, .result = &stream->item, .expression = call});
    }
    EACH (view, schema->views) {
        struct slice tag = local_view_tag(schema->package_id, view->name);
        EACH (cmd, view->commands) {
            struct field_decl_list fields = COPY(cmd->args);
            struct slice_list pairs = {};
            for (uint32_t i = 0; i < fields.count; i++)
                PUSH(&pairs, format("\"{}\" to a{}", fields.at[i].name, i));
            struct builder call = {};
            put_format(&call, "command(\"{}\", a{}, \"{}\", mapOf({}))", tag, fields.count, cmd->name,
                       slice_join(pairs, TEXT(", ")));
            if (view_command_decl_answers(cmd)) {
                struct kotlin_codec result;
                TRY(codec(&cmd->result, TEXT(""), 0, false, &result, error));
                put_format(&call, " as {}", result.type);
            } else {
                put(&call, TEXT(".let {}"));
            }
            PUSH(&fields, {.name = TEXT("target"), .ty = {.kind = TYPE_REF_STRING}});
            struct slice name = format("{}.{}", view->name, cmd->name);
            kotlin_calls_put(calls, name, (struct kotlin_call){fields, &cmd->result, built(&call), true});
        }
    }
    return true;
}

static int by_field(void *context, const void *a, const void *b) {
    const struct field_decl *fields = context;
    return slice_order(&fields[*(const uint32_t *)a].name, &fields[*(const uint32_t *)b].name);
}

// Contract sends the record by public name. Kotlin calls the provider in declaration order.
static struct u32_list wire_order(struct field_decl_list fields) {
    struct u32_list indices = {};
    for (uint32_t i = 0; i < fields.count; i++)
        PUSH(&indices, i);
    SORT_WITH(&indices, by_field, fields.at);
    return indices;
}

static bool put_shape(struct builder *src, const struct modules_shape_decl *shape, bool provider,
                      struct slice *error) {
    struct slice name = shape->name;
    struct field_decl_list fields = shape->fields;
    struct slice_list declarations = {}, reads = {}, writes = {};
    LIST(codecs, struct kotlin_codec) codecs = {};
    EACH (field, fields) {
        struct kotlin_codec c;
        TRY(codec(&field->ty, format("v.`{}`", field->name), 0, false, &c, error));
        PUSH(&codecs, c);
        if (!provider)
            PUSH(&declarations, format("val `{}`: {}", field->name, c.type));
    }
    EACH (index, wire_order(fields)) {
        if (!provider)
            PUSH(&reads, format("`{}` = {}", fields.at[*index].name, codecs.at[*index].read));
        PUSH(&writes, codecs.at[*index].write);
    }
    if (!provider)
        put_format(src, "{} `{}`({})\nprivate fun get_{}(args: Arguments) = args.record({}) {{ `{}`({}) }}\n",
                   fields.count ? "data class" : "class", name, slice_join(declarations, TEXT(", ")), name,
                   fields.count, name, slice_join(reads, TEXT(", ")));
    put_format(src, "private fun put_{}(out: Answer, v: `{}`) = out.record({}) {{\n    {}\n}}\n", name, name,
               fields.count, slice_join(writes, TEXT("\n    ")));
    return true;
}

static bool enum_input(const struct module_schema *schema, struct slice name) {
    EACH (op, schema->operations)
        EACH (arg, op->args) {
            const struct type_ref *type = &arg->ty;
            if (type->kind == TYPE_REF_OPTION)
                type = type->option.inner;
            if (type->kind == TYPE_REF_NAMED && slice_equal(type->named.name, name))
                return true;
        }
    return false;
}

static bool put_types(struct builder *src, const struct module_schema *schema, bool provider,
                      struct slice *error) {
    struct slice_list slices = {};
    EACH (part, schema->slices)
        PUSH(&slices, part->name);
    struct reachable_types types = codegen_reachable_types(schema, slices);
    if (provider) {
        EACH (e, types.enums) {
            struct slice name = (*e)->name;
            put_format(src, "private fun put_{}(out: Answer, v: {}) = out.text(v.wire)\n", name, name);
            if (enum_input(schema, name))
                put_format(src,
                           "private fun get_{}(args: Arguments) = args.text().let {{ text -> "
                           "{}.values().first {{ it.wire == text }} }}\n",
                           name, name);
        }
        EACH (shape, types.shapes)
            TRY(put_shape(src, *shape, true, error));
        return true;
    }
    // App-owned bindings declare all shapes, including those unreachable from a selected slice.
    EACH (shape, schema->shapes)
        EACH (field, shape->fields) {
            struct type_ref_ref_list nested = codegen_nested(&field->ty);
            const struct type_ref *leaf = *LAST(nested);
            if (leaf->kind == TYPE_REF_ID)
                slice_set_add(&types.ids, leaf->id.entity);
        }
    EACH (entity, types.ids)
        put_format(src, "@kotlin.jvm.JvmInline\nvalue class {}(val value: String)\n",
                   codegen_id_type(*entity));
    EACH (e, schema->enums)
        put_format(src,
                   "private fun put_{}(out: Answer, v: String) = out.text(v)\n"
                   "private fun get_{}(args: Arguments) = args.text()\ninternal typealias `{}` = String\n",
                   e->name, e->name, e->name);
    EACH (shape, schema->shapes)
        TRY(put_shape(src, shape, false, error));
    return true;
}

static bool put_call(struct builder *src, struct slice receiver, struct slice name,
                     const struct kotlin_call *call, struct slice *error) {
    put_format(src, "        \"{}\" -> {{\n            args.start({})\n", name, call->args.count);
    EACH (index, wire_order(call->args)) {
        struct kotlin_codec arg;
        // A view command receives a map in which IDs travel as strings.
        TRY(codec(&call->args.at[*index].ty, TEXT(""), 0, call->command, &arg, error));
        put_format(src, "            val a{}: {} = {}\n", *index, arg.type, arg.read);
    }
    struct slice expression =
        call->expression.length ? call->expression : invoke(receiver, name, call->args.count);
    struct kotlin_codec result;
    TRY(codec(call->result, TEXT("value"), 0, false, &result, error));
    put_format(src, "            args.end()\n            val value: {} = {}\n            {}\n        }}\n",
               result.type, expression, result.write);
    return true;
}

bool apk_stage_bindings(const struct module_schema *schema, struct slice pkg, struct slice owner,
                        struct slice provider, struct slice_option *out, struct slice *error) {
    struct slice receiver = provider.length ? TEXT("this") : pkg;
    struct kotlin_calls calls = {};
    TRY(collect_calls(schema, receiver, &calls, error));
    if (!calls.count) {
        *out = (struct slice_option){};
        return true;
    }
    struct builder src = {};
    put_format(&src,
               "package {}\n\nimport exact.android.ExactModuleContext\nimport exact.android.ExactCommand\n"
               "import exact.android.app.Arguments\nimport exact.android.app.Answer\n\n",
               pkg);
    if (provider.length)
        put_format(&src, "import {}.*\n\n", provider);
    TRY(put_types(&src, schema, provider.length != 0, error));
    put(&src, TEXT("internal suspend fun "));
    if (owner.length)
        put_format(&src, "{}.", owner);
    put(&src, TEXT("invokeExact(context: ExactModuleContext, operation: String, bytes: ByteArray, "
                   "command: ExactCommand, emit: suspend (ByteArray, Boolean) -> Unit): ByteArray {\n"
                   "    val args = Arguments(bytes)\n    val out = Answer()\n    when (operation) {\n"));
    EACH (entry, calls)
        TRY(put_call(&src, receiver, entry->key, &entry->value, error));
    put(&src,
        TEXT("        else -> error(\"Unknown local operation\")\n    }\n    return out.finish()\n}\n"));
    *out = (struct slice_option){true, built(&src)};
    return true;
}
