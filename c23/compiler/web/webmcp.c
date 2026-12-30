// web/src/webmcp.rs and contract/cli/src/agent_manifest.rs (LLP 1213.001)
#include "webmcp.h"
#include "value-types.h"
#include "action-body.h"
#include "development.h"
#include "emit-expr.h"
#include "viewport-pointer.h"

bool web_tools_enabled(const struct web_projection *context) {
    if (context->actions)
        return context->actions->tools.count != 0;
    // Region selection runs before the first page prepares its actions. The browser
    // must see the offered tools immediately, even on a route with a small first view.
    struct web_tool_list tools = {};
    struct slice error = {};
    return !web_agent_tools(context->plan, &tools, &error) || tools.count != 0;
}

static struct slice description(const struct json *entry) {
    struct json hints = json_member(entry, TEXT("annotations"));
    struct json annotations = OBJECT(
        {TEXT("readOnlyHint"), json_member(&hints, TEXT("read_only_hint"))},
        {TEXT("destructiveHint"), json_bool(false)},
        {TEXT("consequentialHint"), json_member(&hints, TEXT("consequential_hint"))},
        {TEXT("untrustedContentHint"), json_member(&hints, TEXT("untrusted_content_hint"))});
    struct json descriptor = OBJECT(
        {TEXT("name"), json_member(entry, TEXT("name"))},
        {TEXT("title"), json_member(entry, TEXT("title"))},
        {TEXT("description"), json_member(entry, TEXT("description"))},
        {TEXT("inputSchema"), json_member(entry, TEXT("input_schema"))},
        {TEXT("outputSchema"), json_member(entry, TEXT("output_schema"))},
        {TEXT("annotations"), annotations});
    struct slice text = json_print(descriptor);
    return slice_replace(slice_to(text, text.length - 1), TEXT("<"), TEXT("\\u003c"));
}

static bool clause(struct web_projection *context, struct builder *rows, struct slice name,
                   struct u32_option id, struct slice *error) {
    if (!id.some)
        return true;
    const struct derives_row *row = &context->plan->derives.at[id.value];
    struct plan_code code = row->body;
    web_action_depends(context, code, true);
    struct builder expression = {};
    TRY(web_emit_expr(context, code, &expression, error));
    // A settled return that overflows must refuse the write before paint,
    // even when no element displays the value (web/src/derive.rs).
    if (!row->owner.some && !row->unsettled && slice_is(name, "returns")) {
        enum type_kind kind = plan_type(context->plan, row->ty)->kind;
        if (kind == TYPE_KIND_NUMBER || kind == TYPE_KIND_STRING) {
            u32_set_add(&context->actions->checks, row->ty);
            put_format(&context->actions->values, "check{}({});", web_check_id(context->plan, row->ty), built(&expression));
        }
    }
    put_format(rows, ",{}:()=>{{const s=state;return ", name);
    put(rows, built(&expression));
    put_byte(rows, '}');
    return true;
}

bool web_tool_actions(struct web_projection *context, struct slice *error) {
    struct web_actions *live = context->actions;
    struct builder rows = {};
    EACH (tool, live->tools) {
        const struct tools_row *row = &context->plan->tools.at[tool->index];
        put(&rows, description(&tool->entry));
        // A tool can name the same action as a press. Only this copy skips
        // event-only commands and reports them to the browser.
        put(&rows, TEXT(",run:(...p)=>(s,e)=>{"));
        struct builder saved = live->bodies;
        live->bodies = rows;
        live->tool = true;
        bool ok = web_action_update(context, row->action, error);
        live->tool = false;
        rows = live->bodies;
        live->bodies = saved;
        if (!ok)
            return false;
        put_byte(&rows, '}');
        TRY(clause(context, &rows, TEXT("returns"), row->returns, error));
        TRY(clause(context, &rows, TEXT("fails"), row->fails, error));
        TRY(clause(context, &rows, TEXT("available"), row->available, error));
        put(&rows, TEXT("},"));
    }
    live->tool_rows = built(&rows);
    return true;
}

bool web_tool_runtime(struct web_projection *context, struct builder *out, struct slice *error) {
    if (!web_tools_enabled(context))
        return true;
    static const char template[] = {
#embed "../../../web/src/webmcp.js"
    };
    struct slice source = {template, sizeof template};
    bool reads = context->plan->resources.count && !web_pointer_only(context);
    bool writes = context->plan->mutations.count;
    TRY(web_alternative(&source, TEXT("development"), web_development(context), error));
    TRY(web_alternative(&source, TEXT("reads"), reads, error));
    TRY(web_alternative(&source, TEXT("writes"), writes, error));
    TRY(web_alternative(&source, TEXT("work"), reads || writes, error));
    // Read identities are AbortControllers except for paged reads. Writes carry
    // their source object and queue completions on the mutation itself.
    if (reads) {
        source = slice_replace(source, TEXT("resources.filter(row =>"),
                               TEXT("resources.flatMap(row=>row.members?[...row.members.values()]:[row]).filter(row =>"));
    }
    if (reads || writes)
        source = slice_replace(source, TEXT("item.controller?.signal.aborted"),
                               writes ? TEXT("!item.answered&&(item.controller??item).signal?.aborted")
                                      : TEXT("(item.controller??item).signal?.aborted"));
    if (writes) {
        source = slice_replace(source, TEXT("sourceNames[source]"), TEXT("source.name"));
        source = slice_replace(source, TEXT("lost.mutation !== undefined"), TEXT("lost.row !== undefined"));
        source = slice_replace(source, TEXT("Number.isFinite(m.due)"), TEXT("m.completed?.length"));
    }
    struct builder script = {};
    EACH (line, slice_lines(source)) {
        struct slice text = slice_trim(*line);
        if (!slice_starts(text, TEXT("//")))
            put(&script, text);
    }
    // Remove the activation script from the page text before the browser can invoke a tool.
    put(out, context->recording && context->recording->embed
                 ? TEXT("{")
                 : TEXT("{const r=document.body;document.currentScript?.remove();"));
    put(out, slice_replace(built(&script), TEXT("/*tools*/"), context->actions->tool_rows));
    put_byte(out, '}');
    return true;
}
