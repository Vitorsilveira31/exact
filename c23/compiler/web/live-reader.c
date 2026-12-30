// web/src/live_replies.rs and live_reader.rs
#include "markdown.h"
#include "editor.h"
#include "resources.h"
#include "emit-expr.h"
#include "../base/command.h"

bool web_reader_option(const struct web_projection *context, bool *enabled, struct slice *error) {
    *enabled = false;
    const struct json *option =
        context->manifest ? json_get(&context->manifest->json, TEXT("web_live_markdown")) : nullptr;
    if (!option || json_is_bool(option, enabled))
        return true;
    *error = TEXT("web_live_markdown must be a boolean");
    return false;
}

bool web_reader_site(struct web_projection *context, uint32_t site, struct slice *error) {
    bool enabled;
    TRY(web_reader_option(context, &enabled, error));
    if (!enabled) {
        *error = TEXT("Set web_live_markdown to true in app.json to format changing Markdown text");
        return false;
    }
    u32_set_add(&context->page.live_readers, site);
    context->page.markdown_inside = context->page.markdown_outside = true;
    return true;
}

// Capture the text and face table together. A face-only change repaints the labels
// without waiting for the text itself to change.
bool web_atom_binding(struct web_projection *context, uint32_t site, uint32_t node, struct slice guard,
                      struct builder *values, struct builder *updates,
                      bool (*depends)(struct web_projection *, struct plan_code, bool), bool *active,
                      struct slice *error) {
    const struct plan *plan = context->plan;
    const struct nodes_row *row = &plan->nodes.at[site];
    if (row->node_type != GENERATED_NODE_TYPE_TEXT)
        return true;
    struct slice_option kinds = sites_literal_text(plan, row, GENERATED_PROP_ID_ATOMS);
    if (!kinds.some)
        return true;
    struct plan_code text = {}, faces = {};
    EACH (binding, sites_node_bindings(plan, row)) {
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_TEXT))
            text = binding->expr;
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_ATOM_FACES))
            faces = binding->expr;
    }
    if (!text.len || (!depends(context, text, false) && !(faces.len && depends(context, faces, false))))
        return true;
    *active = true;
    TRY(web_reader_site(context, site, error));
    depends(context, text, true);
    put_format(values, "const $label{}=", node);
    if (guard.length)
        put_format(values, "{}?", guard);
    put(values, TEXT("[String("));
    TRY(web_emit_expr(context, text, values, error));
    put_format(values, "),{},", web_markdown_preview(plan, site));
    TRY(web_emit_value(plan_value_str(kinds.value), values, error));
    if (faces.len) {
        depends(context, faces, true);
        put_byte(values, ',');
        TRY(web_emit_expr(context, faces, values, error));
    } else {
        put(values, TEXT(",[]"));
    }
    put_format(values, ",{}]", sites_handles(plan, row, EVENT_KIND_ATOMPRESS));
    put(values, guard.length ? TEXT(":null;") : TEXT(";"));
    put_format(updates, "if($label{})patchMarkdown(n{},...$label{});", node, node, node);
    return true;
}

#ifdef EXACT_READER_WASM
// The page and the editor share a reader. Release the arena before the decoder
// asks the same instance to parse a table cell.
static bool reader_template(struct web_projection *context, struct builder *out, bool editor,
                            struct slice *error) {
    static const char markdown[] = {
#embed "../../../web/src/live_markdown.js"
    };
    static const char resource[] = {
#embed "../../../web/src/resource.js"
    };
    bool preview = false, atoms = false;
    EACH (site, context->page.live_readers) {
        preview |= web_markdown_preview(context->plan, *site);
        atoms |= sites_literal_text(context->plan, &context->plan->nodes.at[*site], GENERATED_PROP_ID_ATOMS).some;
    }
    bool mapped = preview && !editor;
    struct slice text = {markdown, sizeof markdown};
    struct slice ink = atoms ? web_markdown_ink(context->plan) : TEXT("");
    TRY(web_alternative(&text, TEXT("theme"), ink.length != 0, error));
    if (ink.length)
        text = slice_replace(text, TEXT("/*ink*/"), ink);
    TRY(web_alternative(&text, TEXT("atoms"), atoms, error));
    TRY(web_alternative(&text, TEXT("editor"), editor, error));
    TRY(web_alternative(&text, TEXT("preview"), preview, error));
    TRY(web_alternative(&text, TEXT("mapped"), mapped, error));
    TRY(web_alternative(&text, TEXT("ranges"), mapped || editor, error));
    struct slice patch, prefix, decoder;
    if (!slice_split_once((struct slice){resource, sizeof resource}, TEXT("function patch("), nullptr, &patch)
        || !slice_split_once(patch, TEXT("/*head.patch-end*/"), &patch, nullptr)
        || !slice_split_once(text, TEXT("function readerPart("), nullptr, &text)
        || !slice_split_once(text, TEXT("const bytes=new TextEncoder().encode(text);"), &prefix, &text)
        || !slice_split_once(text, TEXT("const decode=new TextDecoder()"), nullptr, &decoder)) {
        *error = TEXT("Missing the live Markdown reader template");
        return false;
    }
    put(out, TEXT("function patch("));
    put(out, patch);
    put_byte(out, '}');
    if (preview)
        put(out, TEXT("const sourceLines=(...args)=>$domEvents.sourceLines(...args),"
                      "clearSource=(...args)=>$domEvents.clearSource(...args);"));
    put(out, TEXT("function readerPart("));
    put(out, prefix);
    put(out, TEXT("const reader=liveReader,bytes=encoder.encode(text);let addr=0;try{"));
    if (editor) {
        put(out, TEXT("if(tables&&text.includes('|')){addr=reader.prepare(bytes.length);if(!addr)return;"
                      "new Uint8Array(reader.memory.buffer,addr,bytes.length).set(bytes);"
                      "const p=reader.tables(addr);if(p){const parts=new DataView("
                      "reader.memory.buffer.slice(p,p+reader.length(addr)));"
                      "reader.release(addr);addr=0;return tablePieces(text,key,links,parts"));
        if (atoms)
            put(out, TEXT(",atoms"));
        put(out, TEXT(")}reader.release(addr);addr=0}"));
    }
    put(out, TEXT("const split=bytes.length;let input=bytes,keys=split,press=-1;"));
    if (atoms)
        put(out, TEXT("if(atoms){const [kinds,faces,active]=atoms;input=encoder.encode(text+kinds+faces);"
                      "keys=encoder.encode(text+kinds).length;if(active)press=base}"));
    put(out, TEXT("addr=reader.prepare(input.length);if(!addr)return;"
                  "new Uint8Array(reader.memory.buffer,addr,input.length).set(input);"
                  "const start=reader.parse("));
    if (editor)
        put(out, TEXT("8+links+(cell?4:0)"));
    else if (mapped || atoms)
        put(out, mapped ? TEXT("mapped?8:16") : TEXT("16"));
    if (atoms)
        put(out, TEXT(",split,keys,press"));
    put(out, TEXT(");if(start){"
                  "const view=new DataView(reader.memory.buffer,start,reader.size());"
                  "const decode=new TextDecoder()"));
    put(out, slice_replace(decoder, TEXT("}catch{readerUnavailable();}"),
                           TEXT("}finally{if(addr)reader.release(addr)}}catch{readerUnavailable();}")));
    put(out, TEXT("return(node,text,mapped,kinds,faces,atompress)=>patchMarkdown(node,"
                  "{text,key:node.dataset.k||'',mapped,kinds,faces,atompress})})();"));
    return true;
}
#endif

bool web_reader_runtime(struct web_projection *context, struct builder *script, struct slice *error) {
    bool editor = web_editor_enabled(context->plan);
    if (editor)
        TRY(web_editor_runtime(context, script, error));
    EACH (handler, context->plan->handlers) {
        if (handler->event != EVENT_KIND_ATOMPRESS)
            continue;
        static const char attach[] = {
#embed "../../../web/src/atom-press.js"
        };
        struct slice source = {attach, sizeof attach};
        TRY(web_alternative(&source, TEXT("field"), editor, error));
        put(script, source);
        break;
    }
    if (!context->page.live_readers.count)
        return true;
#ifdef EXACT_READER_WASM
    context->page.uses_wasm = true;
    context->reader = true;
    static const char reader[] = {
#embed EXACT_READER_WASM
    };
    put(script, TEXT("const patchMarkdown=(()=>{let liveReader,warned=false;const ready="));
    if (editor) {
        put(script, TEXT("$editor.ready;"));
    } else {
        put(script, TEXT("Promise.resolve().then(()=>WebAssembly.instantiate(Uint8Array.from(atob('"));
        put(script, base64_text((struct slice){reader, sizeof reader}, BASE64_STANDARD));
        put(script, TEXT("'),c=>c.charCodeAt(0)))).then(({instance})=>instance.exports);"));
    }
    put(script,
        TEXT("function readerUnavailable(){liveReader=null;if(!warned)console.warn("
             "'Exact could not load live Markdown. Showing literal text.');warned=true}"
             "ready.then(exports=>{liveReader=exports;if(turn(s=>paint(s))!=='Accepted')readerUnavailable()})"
             ".catch(readerUnavailable);const encoder=new TextEncoder;"));
    return reader_template(context, script, editor, error);
#else
    (void)script;
    *error = TEXT("Build the web publisher with the C Markdown reader");
    return false;
#endif
}
