// web/src/option_lines.rs, web/src/control.rs and kernel/style/src/style_tree.rs
#include "select.h"
#include "css-sheet.h"
#include "action-body.h"
#include "emit-expr.h"
#include <string.h>

struct web_select {
    struct slice_option target;
    uint32_t hidden, first, chosen, node, before_children;
    struct slice model;
    bool lines, refresh, attributes;
};

void web_select_open(struct web_projection *context, struct slice_option value, bool several) {
    context->selection = (struct web_selection){};
    if (several)
        return;
    struct web_select *menu = allocate(sizeof *menu);
    menu->target = value;
    menu->hidden = context->page.hidden;
    if (context->actions)
        menu->before_children = context->actions->updates.length;
    context->selection.menu = menu;
}

// The browser uses the option's whitespace-normalized text when it has no value attribute.
void web_select_option(struct web_projection *context, struct slice_option value, struct slice text,
                       bool disabled) {
    struct web_select *menu = context->selection.menu;
    if (!menu || menu->chosen || menu->hidden != context->page.hidden)
        return;
    uint32_t pos = context->page.markup.length;
    if (menu->target.some) {
        struct slice actual = value.some ? value.value : slice_join(slice_split_ascii_whitespace(text), TEXT(" "));
        if (slice_equal(actual, menu->target.value))
            menu->chosen = pos;
    } else {
        if (!menu->first)
            menu->first = pos;
        if (!disabled && !context->selection.group_disabled)
            menu->chosen = pos;
    }
}

bool web_option_lines(const struct web_projection *context, uint32_t site) {
    if (!context->selection.menu)
        return false;
    EACH (binding, sites_node_bindings(context->plan, &context->plan->nodes.at[site]))
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_ROWS))
            return true;
    return false;
}

void web_option_markup(struct web_projection *context, uint32_t site, struct slice text) {
    struct builder *out = &context->page.markup;
    context->selection.menu->lines = true;
    if (!context->page.option_lines) {
        context->page.option_lines = true;
        put(&context->page.look_css,
            TEXT("@supports(appearance:base-select){"
                 ":where(select:has(>button)){font:-webkit-small-control;background:Field}"
                 ":where(select:enabled:has(>button)){color:FieldText}"
                 "select:has(>button),select:has(>button)::picker(select){appearance:base-select}"
                 "select:has(>button)::picker(select){color:CanvasText;background:Canvas;max-width:min(24em,100vw)}"
                 "select:has(>button) option:not([hidden]){display:grid;grid-template-columns:auto 1fr;"
                 "gap:0 .5em;align-content:center;padding-block:.35em}"
                 "select:has(>button) option small{grid-column:2;font-size:.85em;white-space:normal;"
                 "color:color-mix(in srgb,currentColor 65%,transparent)}"
                 "selectedcontent small{display:none}}"));
    }
    struct slice title, line;
    if (!slice_split_once(text, TEXT("\t\n"), &title, &line)) {
        title = text;
        line = TEXT("");
    }
    put_format(out, "<span data-k=\"t{}\">", site);
    web_escape(out, title);
    put_format(out, "\t\n</span><small data-k=\"l{}\">", site);
    web_escape(out, line);
    put(out, TEXT("</small>"));
}

bool web_select_bind(struct web_projection *context, uint32_t site, uint32_t node, struct slice *error) {
    struct web_select *menu = context->selection.menu;
    struct web_actions *live = context->actions;
    menu->node = node;
    menu->model = TEXT("undefined");
    const struct nodes_row *row = &context->plan->nodes.at[site];
    // The select's own attributes can change while its native choice stays fixed.
    menu->attributes = menu->before_children != live->updates.length;
    menu->before_children = live->updates.length;
    menu->refresh = live->template || live->guard.length || row->handlers.len;
    EACH (binding, sites_node_bindings(context->plan, row)) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_VALUE))
            continue;
        if (!web_action_depends(context, binding->expr, false)) {
            if (menu->target.some) {
                struct builder literal = {};
                TRY(web_emit_value(plan_value_str(menu->target.value), &literal, error));
                menu->model = built(&literal);
            }
            break;
        }
        menu->refresh = true;
        web_action_depends(context, binding->expr, true);
        menu->model = format("v{}", live->value_count++);
        put_format(&live->values, "const {}=", menu->model);
        if (live->guard.length)
            put_format(&live->values, "{}?", live->guard);
        TRY(web_emit_expr(context, binding->expr, &live->values, error));
        put(&live->values, live->guard.length ? TEXT(":null;") : TEXT(";"));
        break;
    }
    // A refused change or an unchanged model can finish a turn without a repaint.
    if (row->handlers.len)
        put_format(&live->listeners, "$selectListen(n{});", node);
    return true;
}

// The winning option and the need for a customizable button are known only after the children.
static void insert_markup(struct web_projection *context, uint32_t position, struct slice text) {
    struct builder *out = &context->page.markup;
    web_css_insert(context->sheet, position, text.length);
    uint32_t tail = out->length - position;
    put_bytes(out, ' ', text.length);
    memmove(out->at + position + text.length, out->at + position, tail);
    memcpy(out->at + position, text.at, text.length);
}

void web_select_close(struct web_projection *context, uint32_t site, uint32_t start) {
    struct web_select *menu = context->selection.menu;
    if (!menu)
        return;
    struct builder prefix = {};
    if (menu->lines)
        put_format(&prefix, "<button type=\"button\" data-k=\"s{}\"><selectedcontent data-k=\"c{}\">"
                            "</selectedcontent></button>", site, site);
    uint32_t choice = menu->chosen ? menu->chosen : menu->first;
    put_format(&prefix, "<option data-k=\"b{}\" data-control-blank role=\"none\" hidden disabled{}></option>",
               site, choice ? TEXT("") : TEXT(" selected"));
    if (choice)
        insert_markup(context, choice, TEXT(" selected"));
    insert_markup(context, start, built(&prefix));

    // Settle the choice after changed groups, keyed options and labels have reached the DOM.
    struct web_actions *live = context->actions;
    if (!live)
        return;
    bool children = menu->before_children != live->updates.length;
    bool publish = menu->refresh || children;
    if (!publish && !(menu->lines && menu->attributes))
        return;
    context->page.single_select = true;
    if (live->guard.length)
        put_format(&live->updates, "if({}){{", live->guard);
    if (menu->lines)
        put_format(&live->updates, "$optionButton(n{});", menu->node);
    if (publish)
        put_format(&live->updates, "$select(n{},{},{});", menu->node, menu->model,
                   children ? TEXT("true") : TEXT("false"));
    if (live->guard.length)
        put_byte(&live->updates, '}');
}

void web_select_runtime(const struct web_page *page, struct builder *script) {
    if (page->single_select)
        put(script, TEXT("function $select(n,v,write){let i=0;"
                         "if(v!==undefined||!n.disabled)for(let j=1;j<n.options.length;j++){"
                         "const o=n.options[j];if(v===undefined?!o.matches(':disabled'):o.value===v){i=j;break}}"
                         "n._choice=i;if(write||n.selectedIndex!==i)"
                         "n.selectedIndex=i}"
                         "function $selectListen(n){n._choice=n.selectedIndex;n.addEventListener('change',()=>{"
                         "if(n.selectedIndex!==n._choice)n.selectedIndex=n._choice})}"));
    if (page->single_select && page->option_lines)
        put(script, TEXT("const optionTags=(()=>{const s=document.createElement('select');"
                         "s.innerHTML='<option><small>';return s.querySelector('small')})();"
                         "function optionLines(key,text){if(!optionTags)return {text};"
                         "const line=text.indexOf('\\t\\n')+2;"
                         "return {children:[{tag:'span',key:'t'+key,text:text.slice(0,line)},"
                         "{tag:'small',key:'l'+key,text:text.slice(line)}]}}"
                         "function $optionPatch(n,row){if(row.text!==undefined){"
                         "if(n.textContent!==row.text)n.textContent=row.text}"
                         "else if(row.tag==='selectedcontent'){}"
                         "else{let i=0;for(const part of row.children){let child=n.children[i++];"
                         "if(child?.localName!==part.tag){const next=document.createElement(part.tag);"
                         "if(child)child.replaceWith(next);else n.append(next);child=next}"
                         "if(part.key)child.dataset.k=part.key;$optionPatch(child,part)}"
                         "while(n.children.length>i)n.lastElementChild.remove()}}"
                         "function $optionButton(n){const b=n.firstElementChild;"
                         "if(b?.localName==='button')$optionPatch(b,{children:[{tag:'selectedcontent',children:[]}]})}"
                         "function $option(n,text){$optionPatch(n,optionLines(n.dataset.k,text))}"));
    if (page->option_rows)
        put(script, TEXT("function $optionMarks(root,id){"
                         "const get=k=>root.querySelector('[data-k=\"'+k+id+'\"]'),"
                         "a=document.createComment(''),b=document.createComment('');"
                         "a.dataset={k:'t'+id};"
                         "const t=root.querySelector('template[data-k=\"t'+id+'\"]');"
                         "if(t){a.content=t.content;a.content.firstElementChild.remove();"
                         "a.content.lastElementChild.remove();t.replaceWith(a);get('e').replaceWith(b)}"
                         "else{const start=get('ot'),end=get('ox'),range=document.createRange();"
                         "range.setStartAfter(start);range.setEndBefore(end);a.content=range.extractContents();"
                         "start.replaceWith(a);end.remove();get('oe').replaceWith(b)}return [a,b]}"));
}
