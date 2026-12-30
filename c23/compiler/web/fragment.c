// web/src/{embed_build,route_embed}.rs
#include "fragment.h"
#include "embed.h"
#include "sdui.h"
#include "route-split.h"
#include "../core-plan/core-plan.h"

struct slice web_history_adapter(struct slice mode) {
    struct builder out = {};
    put(&out, TEXT("const routeEmbedAc=new AbortController(),routeEmbedRoot=()=>r.getRootNode();"));
    if (slice_is(mode, "hash")) {
        put(&out, TEXT("const routeHashLockSym=Symbol.for('exact.hash');"
                       "if(globalThis[routeHashLockSym])throw new Error('Only one active Exact hash-history mount "
                       "is allowed per window; call destroy() on the existing mount first.');"
                       "globalThis[routeHashLockSym]=routeEmbedAc;"
                       "routeEmbedAc.signal.addEventListener('abort',()=>{if(globalThis[routeHashLockSym]===routeEmbedAc)"
                       "delete globalThis[routeHashLockSym];},{once:true});"
                       "const routeHashInit=typeof routeEmbedInitUrl==='string'?routeEmbedInitUrl:\"/\";"
                       "let routeHashState=null,routeLastStampedHash=null;"
                       "const routeHashFull=()=>{const h=location.hash.slice(1);return h.startsWith('/')?h:routeHashInit;};"
                       "const routeHashRead=()=>routeHashFull().split('#',1)[0];"
                       "const routeNavApi={currentEntry:{key:'h0',index:0,getState:()=>routeHashState},"
                       "entries(){return[this.currentEntry];},updateCurrentEntry(o){routeHashState=o?.state??null;},"
                       "addEventListener(t,f){if(t==='currententrychange')window.addEventListener('hashchange',()=>{"
                       "if(location.hash===routeLastStampedHash){routeLastStampedHash=null;return;}"
                       "routeLastStampedHash=null;f({navigationType:'traverse'});},{signal:routeEmbedAc.signal});},"
                       "removeEventListener(){},traverseTo(){}};"
                       "const routeEmbedAddress=routeHashRead;"
                       "function routeEmbedStamp(url,push){const f=typeof routeTop==='function'?routeTop()?.[5]:'';"
                       "const full=url+(f?'#'+f:'');const target='#'+full;if(location.hash!==target){"
                       "routeLastStampedHash=target;if(push)location.hash=target;"
                       "else try{location.replace(location.pathname+location.search+target);}catch{location.hash=target;}}}"));
    } else if (!slice_is(mode, "document")) {
        put(&out, TEXT("const routeMemOrigin=(typeof location==='object'&&location.origin&&location.origin!=='null')?"
                       "location.origin:'https://exact.invalid';"
                       "const routeMemNorm=u=>{const s=String(u||'/');return s.startsWith('/')?s:'/'+s;};"
                       "const routeMemEntries=[{key:'m0',index:0,url:routeMemOrigin+routeMemNorm("
                       "typeof routeEmbedInitUrl==='string'?routeEmbedInitUrl:\"/\"),state:null,getState(){return this.state;}}];"
                       "let routeMemIdx=0;"
                       "const routeMemListeners=new Map();"
                       "const routeNavApi={get currentEntry(){return routeMemEntries[routeMemIdx];},"
                       "entries(){return routeMemEntries.slice();},"
                       "updateCurrentEntry(o){routeMemEntries[routeMemIdx].state=o?.state??null;},"
                       "addEventListener(t,f){if(!routeMemListeners.has(t))routeMemListeners.set(t,new Set());"
                       "routeMemListeners.get(t).add(f);},"
                       "removeEventListener(t,f){routeMemListeners.get(t)?.delete(f);},"
                       "traverseTo(k){const i=routeMemEntries.findIndex(e=>e.key===k);if(i<0)return;"
                       "const from=routeMemEntries[routeMemIdx];routeMemIdx=i;"
                       "for(const f of routeMemListeners.get('currententrychange')||[])f({navigationType:'traverse',from});"
                       "return{committed:Promise.resolve(routeMemEntries[i]),finished:Promise.resolve(routeMemEntries[i])};}};"
                       "const routeEmbedAddress=()=>{try{const u=new URL(routeMemEntries[routeMemIdx].url);"
                       "return u.pathname+u.search;}catch{return '/';}};"
                       "function routeEmbedStamp(url,push){const f=typeof routeTop==='function'?routeTop()?.[5]:'';"
                       "const full=routeMemOrigin+routeMemNorm(url)+(f?'#'+f:'');if(push){"
                       "routeMemEntries.splice(routeMemIdx+1);const k='m'+routeMemEntries.length;"
                       "routeMemEntries.push({key:k,index:routeMemEntries.length,url:full,state:null,getState(){return this.state;}});"
                       "routeMemIdx=routeMemEntries.length-1;}else{routeMemEntries[routeMemIdx].url=full;}}"
                       "r.exactDestroy=()=>{routeEmbedAc.abort();routeMemListeners.clear();};"));
        return built(&out);
    }
    put(&out, TEXT("r.exactDestroy=()=>{routeEmbedAc.abort();};"));
    return built(&out);
}

static struct slice rooted_css(struct slice css, struct slice root) {
    css = slice_replace(css, TEXT("html,body"), root);
    css = slice_replace(css, TEXT(":root"), root);
    css = slice_replace(css, TEXT("@media (min-width:"), TEXT("@container (min-width:"));
    css = slice_replace(css, TEXT("html{color-scheme:light}"), format("{}{{color-scheme:light;color:CanvasText}}", root));
    return slice_replace(css, TEXT("html{color-scheme:dark}"), format("{}{{color-scheme:dark;color:CanvasText}}", root));
}

struct slice web_shadow_css(struct slice css) {
    return format(":host{{display:block}}{}", rooted_css(css, TEXT(":host")));
}

struct slice web_light_scope_css(struct slice hash, struct slice css) {
    return format("@scope ([data-exact-app=\"{}\"]) to ([data-exact-app]){{{}}}", hash, rooted_css(css, TEXT(":scope")));
}

bool web_fragment_root_valid(struct slice id) {
    if (!id.length || !(is_ascii_letter(id.at[0]) || id.at[0] == '_'))
        return false;
    for (uint32_t i = 1; i < id.length; i++)
        if (!is_ascii_alphanumeric(id.at[i]) && id.at[i] != '_' && id.at[i] != '-')
            return false;
    return true;
}

bool web_mount_admit(struct web_projection *context, struct slice *error) {
    const struct plan *plan = context->plan;
    bool fragment = context->recording->has_fragment;
    if (fragment && !web_fragment_root_valid(context->recording->fragment)) {
        *error = TEXT("The fragment root must be an element id using letters, digits, _ or -");
        return false;
    }
    if (plan->faces.count) {
        *error = TEXT("Plan needs an external font in an embedded document");
        return false;
    }
    // A mount starts with fresh state. Keep the original plan for the publication receipt.
    EACH (slot, plan->slots)
        if (slot->persist && !slot->owner.some) {
            struct plan *local = BOX(*plan);
            local->slots = slots_row_list_clone(plan->slots);
            EACH (row, local->slots)
                if (!row->owner.some)
                    row->persist = false;
            context->plan = local;
            break;
        }
    if (!fragment)
        return true;
    if (plan->keyframes.count) {
        *error = TEXT("Plan needs standalone document scope for CSS keyframes");
        return false;
    }
    EACH (node, plan->nodes)
        if (node->surface.some) {
            *error = format("Node {} needs a drawing surface", (uint32_t)(node - plan->nodes.at));
            return false;
        }
    if (core_plan_binds_property(plan, GENERATED_PROP_ID_INTERACTIVE_WIDGET)) {
        *error = TEXT("interactive-widget belongs on the first root of a standalone document");
        return false;
    }
    EACH (row, plan->resources) {
        struct slice source = plan_str(plan, row->source);
        if (slice_is(source, "exactTime")) {
            *error = TEXT("Publish a standalone document to read exactTime() in the browser.");
            return false;
        }
        if (slice_is(source, "exactViewport")) {
            *error = slice_equal(plan_str(plan, plan_type(plan, row->ty)->name), PLAN_SPLIT_READ)
                ? TEXT("A fragment has no split outlet. Publish a document or use --embed to read splitCollapsed.")
                : TEXT("an embedded mount does not measure itself yet; publish a standalone document to read viewport width and height");
            return false;
        }
    }
    if (web_split_selected(plan)) {
        *error = TEXT("A fragment has no split outlet. Publish a document or use --embed for navigationSplit.");
        return false;
    }
    return true;
}

// Only rewrite host operations in executable tokens. A label may contain the same bytes.
static bool scoped_script(struct slice js, struct slice id, struct builder *html, struct slice *error) {
    struct slice from[] = {
        TEXT("document.activeElement."), TEXT("document.activeElement"),
        TEXT("document.currentScript.parentElement"), TEXT("document.currentScript.parentNode"),
        TEXT("document.currentScript.remove()"), TEXT("const s=document.currentScript,r=s.parentNode;"),
        TEXT("document.querySelectorAll("), TEXT("document.querySelector("), TEXT("document.getElementById("),
        TEXT("document.addEventListener('click',"), TEXT("document.addEventListener('beforetoggle',"),
        TEXT("document.body"), TEXT("document.documentElement.style.colorScheme"),
    };
    struct slice to[] = {
        TEXT("focusHere()?."), TEXT("focusHere()"),
        TEXT("$fragmentRoot"), TEXT("$fragmentRoot"),
        TEXT("document.currentScript?.remove()"), TEXT("const s=document.currentScript??{remove(){}},r=$fragmentRoot;"),
        TEXT("$fragmentRoot.querySelectorAll("), TEXT("$fragmentRoot.querySelector("), TEXT("$fragmentById("),
        TEXT("$fragmentRoot.addEventListener('click',"), TEXT("$fragmentRoot.addEventListener('beforetoggle',"),
        TEXT("$fragmentRoot"), TEXT("$fragmentRoot.style.colorScheme"),
    };
    static_assert(sizeof from == sizeof to);
    enum { rules = sizeof from / sizeof from[0] };
    struct slice body;
    TRY(web_rewrite_code(js, (struct slice_list){from, rules, rules}, (struct slice_list){to, rules, rules},
                         &body, error));
    bool main = slice_starts(js, TEXT("(()=>{'use strict';let state=[];"));
    if (body.at == js.at && !main) {
        put(html, js);
        return true;
    }
    put_format(html, "{{const $fragmentRoot=document.currentScript?.parentElement??document.getElementById({}).shadowRoot;",
               json_print(json_text(id)));
    if (main) {
        // A host can append a newer fragment after a placeholder or a previous publication.
        put(html, TEXT("(r=>{const sheet=[...r.children].findLast(n=>'exactSheet'in n.dataset);"
                       "if(sheet)for(const node of [...r.children]){if(node!==sheet)node.remove();else break}})($fragmentRoot);"));
    }
    if (slice_contains(body, TEXT("focusHere()")))
        put(html, TEXT("const focusHere=()=>$fragmentRoot.getRootNode().activeElement??document.activeElement;"));
    if (slice_contains(body, TEXT("$fragmentById(")))
        put(html, TEXT("const $fragmentById=id=>$fragmentRoot.querySelector('#'+CSS.escape(id));"));
    put(html, body);
    if (main) put(html, TEXT("document.currentScript?.remove();"));
    put_byte(html, '}');
    return true;
}

static bool scoped_markup(struct builder *out, struct slice markup, struct slice id, struct slice *error) {
    uint32_t start = 0;
    for (;;) {
        uint32_t open = slice_find(markup, TEXT("<script>"), start);
        if (open == NONE) break;
        uint32_t script = open + TEXT("<script>").length;
        uint32_t end = slice_find(markup, TEXT("</script>"), script);
        if (end == NONE) {
            *error = TEXT("Unclosed fragment script");
            return false;
        }
        put(out, slice_range(markup, start, script));
        TRY(scoped_script(slice_range(markup, script, end), id, out, error));
        start = end;
    }
    put(out, slice_from(markup, start));
    return true;
}

bool web_fragment_document(const struct web_projection *context, struct slice layout, struct slice markup,
                           struct slice *html, struct slice *error) {
    const struct web_page *page = &context->page;
    struct slice root = context->recording->fragment;
    struct builder css = {};
    put_format(&css, "@scope (#{}){{:scope{{font:1rem system-ui,sans-serif", root);
    if (page->paired_paint || page->scheme.length)
        put_format(&css, ";color-scheme:{}", page->scheme.length ? page->scheme : TEXT("light dark"));
    put_byte(&css, '}');
    put(&css, slice_replace(layout, TEXT(":root{"), TEXT(":scope{")));
    struct slice theme = slice_replace(context->theme_css, TEXT(":root"), TEXT(":scope"));
    put(&css, slice_replace(theme, TEXT("html,body"), TEXT(":scope")));
    put_byte(&css, '}');
    struct builder out = {};
    bool live = slice_contains(markup, TEXT("<script>(()=>{'use strict';let state=[];"));
    put(&out, live ? TEXT("<style data-exact-sheet>") : TEXT("<style>"));
    web_escape_style(&out, built(&css));
    put(&out, TEXT("</style>"));
    TRY(scoped_markup(&out, markup, root, error));
    *html = built(&out);
    return true;
}
