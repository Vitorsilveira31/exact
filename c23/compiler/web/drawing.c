// web/src/drawing.rs
#include "drawing.h"
#include "drawing-module.h"
#include "emit-expr.h"
#include "publish.h"
#include "resources.h"
#include "../base/command.h"
#include "../base/file.h"

struct web_drawings {
    struct slice_u32_map by_name;
    struct slice carrier;
};

LIST(served_modules, struct web_drawing_module);

static bool read_module(struct web_projection *context, const struct drawing_layout_entry *entry,
                        const struct json *row, struct web_drawing_module *out, struct slice *error) {
    if (json_get(row, TEXT("args"))) {
        *error = format("Drawer {}: remove args from web_drawers; the Contract call supplies the layout",
                        entry->name);
        return false;
    }
    struct json path = json_member(row, TEXT("wasm"));
    if (path.kind != JSON_STRING) {
        *error = TEXT("web_drawers needs a wasm file");
        return false;
    }
    struct file_error reason;
    struct slice file;
    if (!path_canonical(path_join(context->directory, path.string), &file, &reason)) {
        *error = format("Drawer {}: {}", entry->name, reason.text);
        return false;
    }
    struct slice_option relative = path_strip_prefix(file, context->directory);
    if (!relative.some) {
        *error = TEXT("Keep the drawer inside the app");
        return false;
    }
    struct u8_list data;
    if (!file_read(file, &data, &reason)) {
        *error = format("Drawer {}: {}", entry->name, reason.text);
        return false;
    }
    struct json memory = json_member(row, TEXT("memory_pages"));
    uint64_t pages;
    if (!json_is_u64(&memory, &pages) || !pages || pages > 65536) {
        *error = format("Drawer {}: declare the fixed memory in memory_pages", entry->name);
        return false;
    }
    struct slice bytes = text_of_bytes(data);
    if (!web_drawing_module_check(bytes, pages, entry->layout, out, error)) {
        *error = format("Drawer {}: {}", entry->name, *error);
        return false;
    }
    if (context->recording)
        slice_slice_map_put(&context->recording->inputs, relative.value, bytes);
    return true;
}

static bool build_carrier(struct drawing_layouts layouts, struct served_modules modules, uint32_t writers,
                          struct slice *out, struct slice *error) {
    static const char wasm_source[] = {
#embed "../../../web/src/drawing-wasm.js"
    };
    static const char worker_source[] = {
#embed "../../../web/src/drawing-worker.js"
    };
    static const char transport_source[] = {
#embed "../../../web/src/drawing-transport.js"
    };
    static const char drawing_source[] = {
#embed "../../../web/src/drawing.js"
    };
    bool pixels = false;
    EACH (module, modules)
        pixels |= module->pixels;
    struct slice wasm = {wasm_source, sizeof wasm_source};
    struct slice drawing = {drawing_source, sizeof drawing_source};
    TRY(web_alternative(&wasm, TEXT("pixels"), pixels, error));
    TRY(web_alternative(&drawing, TEXT("pixels"), pixels, error));
    struct builder worker = {}, carrier = {};
    put(&worker, wasm);
    put(&worker, (struct slice){worker_source, sizeof worker_source});
    put(&carrier, TEXT("const drawingWorker="));
    TRY(web_emit_value(plan_value_str(built(&worker)), &carrier, error));
    put(&carrier, TEXT(",drawingStyle='position:absolute;z-index:-1;pointer-events:none;"
                       "border-radius:inherit;',drawLayouts=["));
    struct slice arguments = drawing_writer_args(writers);
    for (uint32_t i = 0; i < layouts.count; i++) {
        const struct drawing_layout_entry *entry = &layouts.at[i];
        put_byte(&carrier, '[');
        TRY(web_emit_value(plan_value_str(entry->name), &carrier, error));
        put_byte(&carrier, ',');
        put(&carrier, drawing_layout_js(entry->layout, arguments));
        if (modules.at[i].pixels)
            put(&carrier, TEXT(",true"));
        put(&carrier, TEXT("],"));
    }
    put(&carrier, TEXT("];"));
    drawing_writers_emit(&carrier, writers, arguments);
    put(&carrier, (struct slice){transport_source, sizeof transport_source});
    put(&carrier, drawing);
    *out = built(&carrier);
    return true;
}

static void hash_module(struct sha256 *hash, struct slice bytes) {
    struct u8_x32 digest = sha256(bytes);
    sha256_add(hash, (struct slice){(const char *)digest.at, sizeof digest.at});
}

bool web_drawings_prepare(struct web_projection *context, struct slice *error) {
    const struct json *rows = json_get(&context->manifest->json, TEXT("web_drawers"));
    if (!rows)
        return true;
    if (rows->kind != JSON_OBJECT) {
        *error = TEXT("web_drawers needs an object keyed by surface name");
        return false;
    }
    struct drawing_layouts layouts = {};
    uint32_t writers;
    TRY(drawing_layout_select(context->plan, context->sites, rows, &layouts, &writers, error));
    if (!layouts.count)
        return true;
    struct web_drawings *drawings = NEW(struct web_drawings);
    struct served_modules modules = {};
    EACH (entry, layouts) {
        const struct json *row = json_get(rows, entry->name);
        struct web_drawing_module module;
        TRY(read_module(context, entry, row, &module, error));
        slice_u32_map_put(&drawings->by_name, entry->name, modules.count);
        PUSH(&modules, module);
    }
    struct slice carrier;
    TRY(build_carrier(layouts, modules, writers, &carrier, error));

    // The JS carrier and every Wasm file share one address prefix. Any module
    // change invalidates the entire table of indices, including cached pages.
    struct sha256 hash = sha256_start();
    hash_module(&hash, carrier);
    EACH (module, modules)
        hash_module(&hash, module->bytes);
    struct u8_x32 digest = sha256_finish(&hash);
    struct slice stem = base64_text((struct slice){(const char *)digest.at, 16}, BASE64_WEB_BARE);
    struct slice address = format("drawers/{}", stem);
    for (uint32_t i = 0; i < modules.count; i++)
        slice_slice_map_put(&context->assets.files, format("{}{}.wasm", address, i), modules.at[i].bytes);
    slice_slice_map_put(&context->assets.files, format("{}.js", address), carrier);
    drawings->carrier = format("/{}", address);
    context->drawings = drawings;
    return true;
}

static const uint32_t *drawing_index(const struct web_projection *context, uint32_t surface) {
    if (!context->drawings)
        return nullptr;
    const struct surfaces_row *row = plan_surface(context->plan, surface);
    return slice_u32_map_get(context->drawings->by_name, plan_str(context->plan, row->name));
}

bool web_drawing_surface(const struct web_projection *context, uint32_t surface) {
    return drawing_index(context, surface) != nullptr;
}

bool web_drawing_values(struct web_projection *context, uint32_t surface, uint32_t node, struct slice guard,
                        struct builder *values, struct builder *updates,
                        bool (*depends)(struct web_projection *, struct plan_code, bool),
                        struct slice *error) {
    const uint32_t *index = drawing_index(context, surface);
    const struct surfaces_row *row = plan_surface(context->plan, surface);
    put_format(values, "const dv{}=", node);
    if (guard.length)
        put_format(values, "{}?", guard);
    put_byte(values, '[');
    for (uint32_t i = 0; i < row->args.len; i++) {
        struct plan_code expr = plan_surface_arg(context->plan, row->args.start + i)->expr;
        if (i)
            put_byte(values, ',');
        depends(context, expr, true);
        TRY(web_emit_expr(context, expr, values, error));
    }
    put(values, guard.length ? TEXT("]:null;") : TEXT("];"));
    if (guard.length)
        put_format(updates, "if({})", guard);
    put_format(updates, "$draw.queue(n{},[{},dv{}]);", node, *index, node);
    context->page.draws = true;
    return true;
}

void web_drawing_runtime(const struct web_projection *context, struct builder *out) {
    if (!context->page.draws)
        return;
    static const char stub[] = {
#embed "../../../web/src/drawing-stub.js"
    };
    put_format(out, "const $draw=(()=>{{const r=document.body,drawURL='{}';", context->drawings->carrier);
    EACH (line, slice_split(((struct slice){stub, sizeof stub}), TEXT("\n")))
        put(out, slice_trim(*line));
    // A failed drawing can return a detached field to its original pane.
    // Focusing it alone would lose the selection direction and scroll offsets.
    put(out, TEXT("function capture(){const field=document.activeElement;"
                  "if(!field||field===r)return()=>{};"
                  "const selection=field.selectionStart==null?null:"
                  "[field.selectionStart,field.selectionEnd,field.selectionDirection],scroll=[];"
                  "for(let e=field;e;e=e.parentElement)scroll.push([e,e.scrollLeft,e.scrollTop]);"
                  "return()=>{if(!field.isConnected)return;"
                  "if(document.activeElement!==field)field.focus({preventScroll:true});"
                  "if(selection)field.setSelectionRange(...selection);"
                  "for(const [e,x,y]of scroll){if(e.scrollLeft!==x)e.scrollLeft=x;"
                  "if(e.scrollTop!==y)e.scrollTop=y}}}"));
    // An application turn can include nested paints. Only the outermost success
    // may start workers or attach a canvas to a newly mounted row.
    put(out, TEXT("const canvases=new WeakMap;"
                  "function flush(){if(drawDepth)return;"
                  "try{for(const entry of drawBatch){const parent=entry[0];"
                  "let canvas=canvases.get(parent);"
                  "if(!canvas||canvas.parentNode!==parent){canvas=document.createElement('canvas');"
                  "canvas.hidden=true;parent.prepend(canvas);canvases.set(parent,canvas)}"
                  "entry[0]=canvas}}catch(error){drawBatch.length=0;throw error}finishDraw()}"
                  "return{capture,queue(parent,args){drawBatch.push([parent,args]);flush()},"
                  "run(run){const start=drawBatch.length;drawDepth++;"
                  "try{return run()}catch(error){drawBatch.length=start;throw error}"
                  "finally{drawDepth--;flush()}}}})();"));
}

// Coordinates in the source map are byte columns. Diagnostics use byte
// offsets and report the starting column in Unicode characters.
struct json web_node_range(const struct web_projection *context, uint32_t site) {
    const struct sources_sources *sources = context->sources;
    if (!context->sites || !sources || site >= context->sites->nodes.count)
        return json_null();
    const struct node_site *node = &context->sites->nodes.at[site];
    uint32_t id = node->span.source_id;
    if (id >= sources->paths.count || id >= sources->texts.count)
        return json_null();
    struct slice file = sources->paths.at[id];
    if (!slice_starts(file, TEXT("exact:"))) {
        struct slice_option parent = path_parent(context->directory);
        struct slice base = parent.some ? parent.value : context->directory, canonical;
        struct slice_option name = path_strip_prefix(file, base);
        if (!name.some && path_canonical(file, &canonical, nullptr))
            name = path_strip_prefix(canonical, base);
        if (!name.some)
            return json_null();
        file = name.value;
    }
    struct slice text = sources->texts.at[id];
    struct size_size_pair_option start = edits_span_byte_range(text, node->span);
    struct size_size_pair_option end = edits_span_byte_range(text, node->end);
    if (!start.some || !end.some)
        return json_null();
    uint32_t column = 1;
    for (uint32_t offset = start.value.first; offset && text.at[offset - 1] != '\n'; offset--)
        column += slice_is_boundary(text, offset - 1);
    return OBJECT(
        {TEXT("file"), json_text(file)}, {TEXT("start"), json_u64(start.value.first)},
        {TEXT("end"), json_u64(end.value.second > start.value.first ? end.value.second : start.value.first)},
        {TEXT("line"), json_u64(node->span.line)}, {TEXT("column"), json_u64(column)});
}

void web_drawing_notes(const struct web_projection *context, struct json_list *findings) {
    const struct plan *plan = context->plan;
    if (!plan->surfaces.count)
        return;
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_CANVAS)
            continue;
        EACH (binding, sites_node_bindings(plan, node)) {
            if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_INPUT_MODE))
                continue;
            struct plan_value_option mode = computed_scalar_value(plan, binding->expr);
            if (mode.some && mode.value.kind == PLAN_VALUE_STR && slice_is(mode.value.str, "none"))
                break;
            web_warning(
                findings, TEXT("web.canvas-keyboard"),
                TEXT("A phone browser opens its keyboard only for a field, so this canvas gets keys "
                     "from a hardware keyboard alone. On the web, add an `input` for typing on a phone."),
                TEXT("docs/site/pages/interactions.md#type-into-a-canvas"),
                web_node_range(context, (uint32_t)(node - plan->nodes.at)));
            break;
        }
    }
}
