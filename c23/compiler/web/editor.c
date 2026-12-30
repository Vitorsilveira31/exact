// web/src/live_replies.rs. Text fields and live readers on the same page share one parser.
#include "editor.h"
#include "markdown.h"
#include "emit-expr.h"
#include "resources.h"
#include "../base/command.h"

bool web_editor_option(const struct web_projection *context, bool *styled, struct slice *error) {
    *styled = false;
    const struct json *option =
        context->manifest ? json_get(&context->manifest->json, TEXT("web_styled_markdown")) : nullptr;
    if (!option || json_is_bool(option, styled))
        return true;
    *error = TEXT("web_styled_markdown must be a boolean");
    return false;
}

bool web_editor_site(const struct plan *plan, const struct nodes_row *row) {
    if (row->node_type != GENERATED_NODE_TYPE_TEXT_INPUT)
        return false;
    struct slice_option tag = sites_literal_text(plan, row, GENERATED_PROP_ID_SEMANTIC_TAG);
    return tag.some && slice_is(tag.value, "textarea")
           && (sites_literal_text(plan, row, GENERATED_PROP_ID_MARKUP).some
               || sites_literal_text(plan, row, GENERATED_PROP_ID_ATOMS).some);
}

bool web_editor_enabled(const struct plan *plan) {
    EACH (row, plan->nodes)
        if (web_editor_site(plan, row))
            return true;
    return false;
}

bool web_editor_listener(const struct plan *plan, uint32_t site, uint32_t node, enum event_kind event,
                         struct builder *out) {
    if (!web_editor_site(plan, &plan->nodes.at[site]))
        return false;
    if (event == EVENT_KIND_SELECT)
        put_format(out, "$editor.select(n{},'select',e=>{{", node);
    else if (event == EVENT_KIND_BEFOREINPUT)
        put_format(out, "$editor.before(n{},e=>{{", node);
    else
        return false;
    return true;
}

bool web_editor_binding(struct web_projection *context, uint32_t site, uint32_t node, struct slice guard,
                        struct builder *values, struct builder *updates,
                        bool (*depends)(struct web_projection *, struct plan_code, bool),
                        struct slice *error) {
    const struct plan *plan = context->plan;
    const struct nodes_row *row = &plan->nodes.at[site];
    struct slice_option kinds = sites_literal_text(plan, row, GENERATED_PROP_ID_ATOMS);
    if (guard.length)
        put_format(updates, "if({})", guard);
    if (!kinds.some) {
        put_format(updates, "$editor.sync(n{});", node);
        return true;
    }
    struct plan_code faces = {};
    EACH (binding, sites_node_bindings(plan, row))
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_ATOM_FACES))
            faces = binding->expr;
    put_format(values, "const $atoms{}=", node);
    if (guard.length)
        put_format(values, "{}?", guard);
    put(values, TEXT("{atoms:"));
    TRY(web_emit_value(plan_value_str(kinds.value), values, error));
    bool plain = !sites_literal_text(plan, row, GENERATED_PROP_ID_MARKUP).some;
    put_format(values, ",plain:{},atompress:{}", plain, sites_handles(plan, row, EVENT_KIND_ATOMPRESS));
    if (faces.len) {
        depends(context, faces, true);
        put(values, TEXT(",atomFaces:"));
        TRY(web_emit_expr(context, faces, values, error));
    }
    put(values, guard.length ? TEXT("}:null;") : TEXT("};"));
    put_format(updates, "$editor.sync(n{},$atoms{});", node, node);
    return true;
}

static bool block_handles(const struct plan *plan, const struct nodes_row *row) {
    EACH (binding, sites_node_bindings(plan, row)) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_DATASET))
            continue;
        EACH (step, bytecode_input_instructions(plan, plan_code(plan, binding->expr))) {
            if (!step->ok || step->value.op != OPCODE_STR)
                continue;
            struct str_id id = {(uint32_t)step->value.args.at[0]};
            if (slice_is(plan_str(plan, id), "exact-block-handles"))
                return true;
        }
    }
    return false;
}

// The handle follows the writing direction. CSS supplies the minimum only on
// the leading edge of an editable field with a hovering pointer.
bool web_editor_gutter(const struct plan *plan, const struct nodes_row *row, enum generated_style_id id) {
    return (id == GENERATED_STYLE_ID_PADDING_LEFT || id == GENERATED_STYLE_ID_PADDING_RIGHT
            || id == GENERATED_STYLE_ID_PADDING_INLINE_START)
           && web_editor_site(plan, row) && sites_literal_text(plan, row, GENERATED_PROP_ID_MARKUP).some
           && block_handles(plan, row);
}

struct slice web_editor_padding(const struct web_projection *context, const struct nodes_row *row,
                                enum generated_style_id id, struct slice value) {
    if (!web_editor_gutter(context->plan, row, id))
        return value;
    return format("max({},var(--exact-{},0px))", slice_is(value, "unset") ? TEXT("0px") : value,
                  context->css_names[id]);
}

#ifdef EXACT_EDITOR_WASM
struct features {
    bool styled, markdown, atoms, press, beforeinput, handles, moves, select;
};

static void style(struct builder *out, struct features use) {
    if (use.atoms)
        put(out, TEXT("[data-exact-editor] [data-exact-atom]{display:inline-block;white-space:pre;"
                      "border-radius:1em;padding-inline:.35em;"
                      "background:color-mix(in srgb,currentColor 14%,transparent)}"));
    if (use.handles)
        put(out,
            TEXT(
                "@media (any-hover:hover){:where([data-exact-block-handles][contenteditable=plaintext-only]){"
                "box-sizing:border-box;padding-inline-start:28px;--exact-padding-inline-start:28px;"
                "&:dir(ltr){--exact-padding-left:28px}&:dir(rtl){--exact-padding-right:28px}}}"));
    if (!use.styled && !use.atoms && !use.handles)
        return;
    put(out, TEXT("[data-exact-editor][contenteditable]{white-space:pre-wrap;overflow-wrap:anywhere}"
                  "[data-exact-editor][contenteditable]:empty::before{content:attr(placeholder);"
                  "color:GrayText;pointer-events:none}"));
    if (use.markdown)
        put(out, TEXT("@layer{"
                      "[data-exact-editor]:empty::before{display:inline-block}"
                      "[data-exact-line]{--exact-bars:calc(14px*var(--exact-quote,0));"
                      "padding-inline-start:calc(var(--exact-bars) + 40px*var(--exact-level,0));"
                      "background:var(--exact-bar,none 0)/var(--exact-bars) 100% no-repeat,"
                      "var(--exact-rule,none) 0/100% 1px no-repeat content-box}"
                      "[data-exact-level]{--exact-hang:1.5em;text-indent:calc(-1*var(--exact-hang))}"
                      "[data-exact-line=ordered]{--exact-hang:2.5em}"
                      "[data-exact-line]:not([data-exact-quote])>[data-exact-marker]{opacity:.62}"
                      "[data-exact-marker]{word-spacing:-.5ch}"
                      "[data-exact-marker]::after{content:'\\9';tab-size:var(--exact-hang);word-spacing:0}"
                      "@supports(-moz-appearance:none){[data-exact-marker]{display:inline-block;min-width:"
                      "var(--exact-hang);text-indent:0;word-spacing:0}"
                      "[data-exact-marker]::after{content:none}}"
                      "[contenteditable=plaintext-only]>:is([data-exact-line=task],[data-exact-line=done])>["
                      "data-exact-marker]{cursor:pointer}"
                      "[data-exact-quote]{opacity:.62;--exact-bar:repeating-linear-gradient(90deg,"
                      "currentColor 0 3px,transparent 3px 14px) 0}"
                      "[data-exact-quote]:dir(rtl){--exact-bar:repeating-linear-gradient(-90deg,currentColor "
                      "0 3px,transparent 3px 14px) 100%}"
                      "[data-exact-line=done]>:not([data-exact-marker]){text-decoration:line-through}"
                      "[data-exact-line=fence],[data-exact-line=code]{background-color:color-mix(in "
                      "srgb,currentColor 8%,transparent)}"
                      "[data-exact-line=rule]{--exact-rule:linear-gradient(currentColor,currentColor)}"
                      "[data-exact-line=rule]>span{color:transparent}}"));
}

// A field asks for flat, mapped runs. Its overlay draws atom labels and
// block markers separately, after the shared decoder has recovered the source ranges.
static bool mapped_runs(struct builder *out, struct slice *error) {
    static const char markdown[] = {
#embed "../../../web/src/live_markdown.js"
    };
    struct slice text = {markdown, sizeof markdown};
    TRY(web_alternative(&text, TEXT("theme"), false, error));
    TRY(web_alternative(&text, TEXT("atoms"), false, error));
    TRY(web_alternative(&text, TEXT("editor"), true, error));
    TRY(web_alternative(&text, TEXT("preview"), false, error));
    TRY(web_alternative(&text, TEXT("mapped"), false, error));
    TRY(web_alternative(&text, TEXT("ranges"), true, error));
    struct slice skip, body;
    const struct slice_list names = TEXTS(TEXT("function readerPart("), TEXT("function markdownLink("));
    EACH (name, names) {
        if (!slice_split_once(text, *name, &skip, &text)
            || !slice_split_once(text, TEXT("\n}"), &body, &text)) {
            *error = format("Missing {} in the Markdown reader template", *name);
            return false;
        }
        put(out, *name);
        put(out, body);
        put(out, TEXT("\n}\n"));
    }
    if (!slice_split_once(text, TEXT("const view=new DataView(reader.memory.buffer,start,reader.size());"),
                          &skip, &text)
        || !slice_split_once(text, TEXT("return children;"), &body, &skip)) {
        *error = TEXT("Missing the run decoder in the Markdown reader template");
        return false;
    }
    put(out, TEXT("function liveMarkdown(text,key,links){const reader=liveReader,bytes=encoder.encode(text),"
                  "at=reader.prepare(bytes.length);if(!at)return;try{"
                  "new Uint8Array(reader.memory.buffer,at,bytes.length).set(bytes);"
                  "const start=reader.runs(at);if(!start)return;"
                  "const view=new DataView(reader.memory.buffer,start,reader.length(at));"));
    put(out, body);
    put(out, TEXT("return children}finally{reader.release(at)}}"));
    return true;
}

// Take just the editor parts of the shared browser templates. The C adapter
// releases each input arena once the browser has copied the reply.
static bool templates(struct builder *out, struct features use, struct slice *error) {
    static const char editor[] = {
#embed "../../../web/src/editor.js"
    };
    struct slice source = {editor, sizeof editor};
    TRY(web_alternative(&source, TEXT("atoms"), use.atoms, error));
    TRY(web_alternative(&source, TEXT("format"), use.markdown, error));
    struct slice prefix, rest, body, suffix;
    if (!slice_split_once(source, TEXT("  const encode="), &prefix, &rest)
        || !slice_split_once(rest, TEXT("\n}"), &body, &suffix)) {
        *error = TEXT("Missing editorFacts in the editor template");
        return false;
    }
    put(out, prefix);
    put(out, TEXT("  if(!liveReader)return;return invoke([node.value,command,arg],(at,split,argument)=>"));
    if (use.atoms)
        put(out, TEXT("tokens?liveReader.tokens(at,split,argument,!node._atoms.plain):"));
    put(out, TEXT("liveReader.edit(at,node.selectionStart,node.selectionEnd,split,argument))}"));
    put(out, suffix);
    if (use.select) {
        static const char selection[] = {
#embed "../../../web/src/selection.js"
        };
        if (!slice_split_once((struct slice){selection, sizeof selection}, TEXT("  n.setAttribute("), &prefix,
                              &suffix)) {
            *error = TEXT("Missing field selection in the selection template");
            return false;
        }
        put(out, prefix);
        put_byte(out, '}');
    }
    if (use.styled || use.atoms || use.handles) {
        static const char styled[] = {
#embed "../../../web/src/styled_editor.js"
        };
        struct slice text = {styled, sizeof styled};
        TRY(web_alternative(&text, TEXT("beforeinput"), use.beforeinput, error));
        TRY(web_alternative(&text, TEXT("press"), use.press, error));
        TRY(web_alternative(&text, TEXT("task"), use.markdown, error));
        TRY(web_alternative(&text, TEXT("atoms"), use.atoms, error));
        TRY(web_alternative(&text, TEXT("upgrade"), !use.styled || use.atoms, error));
        put(out, slice_replace(text, TEXT("liveReader?.parse"), TEXT("liveReader?.runs")));
        TRY(mapped_runs(out, error));
        put(out, TEXT("function mount(field){if(field.composing)return field;"));
        if (!use.styled)
            put(out,
                TEXT("if(!field.matches('[data-exact-atoms],[data-exact-block-handles]'))return field;"));
        put(out,
            TEXT("const n=styledEditor();if(!n._styled)return field;"
                 "for(const a of field.attributes)n.setAttribute(a.name,a.value);"
                 "n.defaultValue=field.defaultValue;n.value=field.value;"
                 "const active=field===document.activeElement;"
                 "n.setSelectionRange(field.selectionStart,field.selectionEnd,field.selectionDirection);"));
        // Each edit keeps its position relative to button presses while
        // the original textarea gives way to the styled control.
        put(out, TEXT("if(r._log)for(const entry of r._log)if(entry[0]===field)entry[0]=n;"
                      "field.replaceWith(n);n._styled.sync();if(active)n.focus({preventScroll:true});return n}"));
    } else
        put(out, TEXT("const mount=n=>n;"));
    if (use.moves || use.handles) {
        static const char movement[] = {
#embed "../../../web/src/block-move.js"
        };
        struct slice text = {movement, sizeof movement};
        TRY(web_alternative(&text, TEXT("atoms"), use.atoms, error));
        TRY(web_alternative(&text, TEXT("commands"), use.moves, error));
        text = slice_replace(text, TEXT("queueBlockMove(id,"), TEXT("queueBlockMove(browserCommands,id,"));
        text = slice_replace(text, TEXT("focusById("), TEXT("$scroll.focusById("));
        text = slice_replace(text, TEXT("if(!at)return;"), TEXT("if(!at)return;try{"));
        text = slice_replace(text, TEXT("liveReader.move_block("), TEXT("liveReader.move_block(at,"));
        text = slice_replace(text, TEXT("liveReader.size()"), TEXT("liveReader.length(at)"));
        text = slice_replace(text, TEXT("selection,first,last];"),
                             TEXT("selection,first,last];}finally{liveReader.release(at)}"));
        put(out, text);
        if (use.handles) {
            static const char handles[] = {
#embed "../../../web/src/block-handles.js"
            };
            put(out, (struct slice){handles, sizeof handles});
        }
    }
    if (use.atoms) {
        static const char atoms[] = {
#embed "../../../web/src/atoms.js"
        };
        struct slice text = {atoms, sizeof atoms};
        TRY(web_alternative(&text, TEXT("press"), use.press, error));
        put(out, TEXT("const cacheEqual=(a,b)=>a===b||JSON.stringify(a)===JSON.stringify(b);"));
        put(out, text);
    }
    return true;
}
// The complete module is shared with a live reader. A standalone
// field leaves the HTML renderer and its imports out of the page.
static struct slice editor_module(struct features use, bool reads) {
#ifdef EXACT_EDITOR_FIELD_WASM
    if (!reads) {
        bool moves = use.moves || use.handles;
        if (!use.markdown) {
            static const char plain[] = {
#embed EXACT_EDITOR_PLAIN_WASM
            };
            return (struct slice){plain, sizeof plain};
        }
        if (!moves && !use.atoms) {
            static const char field[] = {
#embed EXACT_EDITOR_FIELD_WASM
            };
            return (struct slice){field, sizeof field};
        }
        if (!moves) {
            static const char atoms[] = {
#embed EXACT_EDITOR_ATOMS_WASM
            };
            return (struct slice){atoms, sizeof atoms};
        }
        if (!use.atoms) {
            static const char blocks[] = {
#embed EXACT_EDITOR_MOVES_WASM
            };
            return (struct slice){blocks, sizeof blocks};
        }
    }
#else
    (void)use;
    (void)reads;
#endif
    static const char full[] = {
#embed EXACT_EDITOR_WASM
    };
    return (struct slice){full, sizeof full};
}
#endif

bool web_editor_runtime(struct web_projection *context, struct builder *script, struct slice *error) {
#ifdef EXACT_EDITOR_WASM
    const struct plan *plan = context->plan;
    struct features use = {};
    TRY(web_editor_option(context, &use.styled, error));
    EACH (row, plan->nodes) {
        if (!web_editor_site(plan, row))
            continue;
        use.markdown |= sites_literal_text(plan, row, GENERATED_PROP_ID_MARKUP).some;
        use.atoms |= sites_literal_text(plan, row, GENERATED_PROP_ID_ATOMS).some;
        use.handles |= block_handles(plan, row);
        use.press |= sites_handles(plan, row, EVENT_KIND_ATOMPRESS);
        use.select |= sites_handles(plan, row, EVENT_KIND_SELECT);
        use.beforeinput |= sites_handles(plan, row, EVENT_KIND_BEFOREINPUT);
    }
    use.moves = context->page.scroll.moves;
    context->page.uses_wasm = true;
    context->reader = true;
    style(&context->page.look_css, use);
    put(script,
        TEXT("const $editor=(r=>{let liveReader;"
             "const ready=Promise.resolve().then(()=>WebAssembly.instantiate(Uint8Array.from(atob('"));
    put(script, base64_text(editor_module(use, context->page.live_readers.count != 0), BASE64_STANDARD));
    put(script, TEXT("'),c=>c.charCodeAt(0)))).then(({instance})=>{liveReader=instance.exports;"
                     "for(const n of r.querySelectorAll('[data-exact-editor]'))refresh(n);"
                     "const field=document.activeElement;if(field?.hasAttribute('data-exact-editor')){"
                     "field.dispatchEvent(new Event('select'));"
                     "if(field===document.activeElement)field.dispatchEvent(new Event('selectionchange'))}"
                     "return instance.exports});"
                     "ready.catch(()=>{liveReader=null;console.warn('Exact could not load live Markdown. "
                     "Showing literal text.')});"
                     "const encoder=new TextEncoder,decoder=new TextDecoder;"
                     "function invoke(parts,call){const bytes=parts.map(x=>encoder.encode(x)),"
                     "size=bytes.reduce((s,b)=>s+b.length,0),at=liveReader.prepare(size);if(!at)return;"
                     "try{const target=new Uint8Array(liveReader.memory.buffer,at,size);let i=0;"
                     "for(const part of bytes){target.set(part,i);i+=part.length}"
                     "const result=call(at,bytes[0].length,size-(bytes[2]?.length??0));"
                     "if(result)return JSON.parse(decoder.decode(new Uint8Array(liveReader.memory.buffer,"
                     "result,liveReader.length(at))))}finally{liveReader.release(at)}}"));
    TRY(templates(script, use, error));
    // A field inside an inactive template may first appear after the module loads.
    put(script, TEXT("function refresh(n){if(n._styled&&liveReader&&n._editorReader!==liveReader){"
                     "n._styled.refresh();n._editorReader=liveReader}}"
                     "function sync(n,row){"));
    if (use.atoms)
        put(script, TEXT("if(row)syncAtoms(n,row);else "));
    put(script, TEXT("n._styled?.sync();refresh(n)}"
                     "return{mount,ready,formatEditor,replaceEditor,sync,"));
    if (use.beforeinput)
        put(script, TEXT("before(n,run){n.addEventListener('beforeinput',raw=>run({target:n,raw,"
                         "preventDefault:()=>raw.preventDefault(),stopPropagation(){}}),true)},"));
    if (use.select)
        put(script, TEXT("select:attachSelection,"));
    if (use.moves)
        put(script, TEXT("queueBlockMove,"));
    // The block handle lives outside the body. Its position updates must
    // not retrigger the observer watching the editor's ancestors.
    put(script, TEXT("}})(document.body);"));
    return true;
#else
    (void)context;
    (void)script;
    *error = TEXT("Build the web publisher with the C Markdown editor");
    return false;
#endif
}
