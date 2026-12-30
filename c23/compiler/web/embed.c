// web/src/embed_build.rs (LLP 1212.002)
#include "embed.h"
#include "fragment.h"
#include "routes.h"
#include "../driver/sources/ts-source.h"

static bool custom_element(struct slice tag) {
    if (tag.length < 3 || !is_ascii_lower(tag.at[0]) || !slice_contains(tag, TEXT("-"))
        || slice_in(tag, "annotation-xml", "color-profile", "font-face", "font-face-src",
                    "font-face-uri", "font-face-format", "font-face-name", "missing-glyph"))
        return false;
    for (uint32_t i = 0; i < tag.length; ++i) {
        char c = tag.at[i];
        if (!is_ascii_lower(c) && !is_ascii_digit(c) && c != '-' && c != '.' && c != '_')
            return false;
    }
    return true;
}

bool web_embed_options(const struct web_recording *options, struct slice *error) {
    if (options->has_fragment) {
        *error = TEXT("--embed cannot be combined with --fragment");
        return false;
    }
    if (options->element.some && !custom_element(options->element.value)) {
        *error = format("--element {:?} must be a valid custom element name containing `-`",
                        options->element.value);
        return false;
    }
    return true;
}

// Match at token boundaries so literals, comments and qualified receivers survive verbatim.
bool web_rewrite_code(struct slice js, struct slice_list from, struct slice_list to,
                      struct slice *out, struct slice *error) {
    struct ts_tokens tokens = {};
    if (from.count != to.count || !ts_lex(js, &tokens)) {
        *error = TEXT("Cannot parse the embedded activation");
        return false;
    }
    struct builder result = {};
    uint32_t copied = 0;
    for (uint32_t i = 0; i < tokens.count; ++i) {
        const struct ts_token *token = tokens.at + i;
        if (token->kind != TS_WORD || token->start < copied
            || (i && (ts_is(tokens, i - 1, ".") || ts_is(tokens, i - 1, "?."))))
            continue;
        struct slice rest = slice_from(js, token->start);
        for (uint32_t j = 0; j < from.count; ++j) {
            if (!slice_starts(rest, from.at[j]))
                continue;
            put(&result, slice_range(js, copied, token->start));
            put(&result, to.at[j]);
            copied = token->start + from.at[j].length;
            break;
        }
    }
    if (!copied) {
        *out = js;
        return true;
    }
    put(&result, slice_from(js, copied));
    *out = built(&result);
    return true;
}

static bool sanitize(struct slice source, struct slice history, struct slice *out, struct slice *error) {
    struct slice_list from = {}, to = {};
#define RULE(a, b) do { PUSH(&from, TEXT(a)); PUSH(&to, TEXT(b)); } while (0)
    RULE("const s=document.currentScript,r=s.parentNode;", "const s={remove(){}},r=container;");
    RULE("const r=document.body,T=[", "const T=[");
    RULE("document.currentScript.remove();", "");
    RULE("document.currentScript.parentElement", "container");
    RULE("document.currentScript.previousElementSibling", "r.firstElementChild");
    RULE("document.currentScript.previousSibling", "r.firstChild");
    RULE("document.currentScript", "null");
    // Several C helpers bind their own r inside an IIFE. Avoid referring to it in its initializer.
    RULE("document.body", "container");
    RULE("document.documentElement", "container");
    RULE("document.activeElement.", "__activeEl()?.");
    RULE("document.activeElement", "__activeEl()");
    RULE("document.getElementById(", "__byId(");
    RULE("document.querySelectorAll(", "container.querySelectorAll(");
    RULE("document.querySelector(", "container.querySelector(");
    RULE("document.head", "container");
    RULE("document.addEventListener('beforetoggle',", "__on(r,'beforetoggle',");
    RULE("document.addEventListener('click',", "__on(r,'click',");
    RULE("document.addEventListener('keydown',", "__on(r,'keydown',");
    RULE("document.addEventListener('pointerdown',", "__on(r,'pointerdown',");
    RULE("document.addEventListener('focusin',", "__on(r,'focusin',");
    RULE("document.addEventListener(", "__on(document,");
    RULE("document.addEventListener?.(", "__on(document,");
    RULE("window.addEventListener(", "__on(window,");
    RULE("window.visualViewport?.addEventListener(", "__on(window.visualViewport,");
    RULE("r.addEventListener(", "__on(r,");
    RULE("root.addEventListener(", "__on(root,");
    RULE("pointerRoot.addEventListener(", "__on(pointerRoot,");
    RULE("routeSplitMedia.addEventListener(", "__on(routeSplitMedia,");
    RULE("const domId=node.id", "const domId=__ownId(node.id)");
    // The point query reads the DOM directly when there is no focus table.
    RULE("const id=node.id;", "const id=__ownId(node.id);");
    RULE("new ResizeObserver(", "new __RO(");
    RULE("new MutationObserver(", "new __MO(");
    RULE("new IntersectionObserver(", "new __IO(");
    RULE("new BroadcastChannel(", "new __BC(");
    if (slice_is(history, "memory")) {
        RULE("window.scrollTo(", "__noop(");
        RULE("scrollTo(", "__noop(");
        RULE("place(window,", "__noop(");
        RULE("window).scrollTo(", "{scrollTo:__noop}).scrollTo(");
        RULE("scrollX!==left||scrollY!==top", "false");
        RULE("scrollX!==left||Math.abs(scrollY-top)>=1", "false");
        RULE("scrollX!==saved.window[0]||scrollY!==saved.window[1]", "false");
        RULE("location.replace(", "__noop(");
        RULE("localStorage.setItem(routeAfKey,raw)", "void 0");
        RULE("localStorage.getItem(routeAfKey)", "null");
    } else if (slice_is(history, "document")) {
        RULE("current()!==fresh", "current()!==fresh||location.hash");
    }
#undef RULE
    return web_rewrite_code(source, from, to, out, error);
}

// Setup scripts share the activation lifetime. An innerHTML assignment cannot run them.
static bool activation(struct slice rest, struct slice js, struct slice history, struct slice *html,
                       struct slice *script, struct slice *error) {
    struct builder markup = {}, raw = {};
    struct slice prefix, setup;
    while (slice_split_once(rest, TEXT("<script>"), &prefix, &rest)) {
        put(&markup, prefix);
        if (!slice_split_once(rest, TEXT("</script>"), &setup, &rest)) {
            *error = TEXT("Cannot parse the embedded activation");
            return false;
        }
        put(&raw, setup);
        put(&raw, TEXT("\n;"));
    }
    put(&markup, rest);
    *html = built(&markup);
    if (js.length) {
        struct slice body = js;
        if (!slice_strip_prefix(body, TEXT("(()=>{"), &body) || !slice_strip_suffix(body, TEXT("})();"), &body)) {
            *error = TEXT("Cannot unwrap the embedded activation");
            return false;
        }
        put(&raw, body);
    }
    return sanitize(built(&raw), history, script, error);
}

static void mount_root(struct builder *out, bool prepend, bool split_reader, bool form, bool own_id) {
    put(out, TEXT("const __IDREF_ATTRS=new Set(['aria-actions','aria-details','aria-controls','aria-labelledby',"
                  "'aria-describedby','aria-activedescendant','popovertarget','commandfor','for'"));
    if (form)
        put(out, TEXT(",'form'"));
    put(out, TEXT("]);\n"
                  "export function mount(host,opts={}){\n"
                  "const {initialUrl='/',shadow=true,storageKey,signal}=opts;\n"));
    if (split_reader)
        put(out, TEXT("if(signal?.aborted)return {url:initialUrl,navigate(){},destroy(){}};"));
    put(out, TEXT("const routeEmbedInitUrl=String(initialUrl||'/');\n"
                  "const routeEmbedStorageKey=typeof storageKey==='string'?storageKey:'';\n"
                  "const instId='ex'+(++__exactInstSeq);\n"
                  "const instPrefix=id=>shadow?id:(id?instId+'-'+id:id);\n"));
    if (own_id)
        put(out, TEXT("const __ownId=id=>!shadow&&id.startsWith(instId+'-')?id.slice(instId.length+1):id;\n  "));
    put(out, TEXT("let container;\n"
                  "if(shadow){\n"
                  "const sr=host.shadowRoot||host.attachShadow({mode:'open'});\n"
                  "sr.textContent='';\n"
                  "const st=document.createElement('style');\n"
                  "st.textContent=__SHADOW_CSS;\n"
                  "sr.appendChild(st);\n"
                  "container=document.createElement('div');\n"
                  "container.dataset.exactApp=__APP_HASH;\n"
                  "container.dataset.exactInst=instId;\n"
                  "sr.appendChild(container);\n"
                  "}else{\n"
                  "const rootNode=host.getRootNode();\n"
                  "const styleHost=rootNode instanceof ShadowRoot?rootNode:(rootNode.querySelector?.('head')||host);\n"
                  "if(styleHost&&!styleHost.querySelector?.('style[data-exact-scope=\"'+__APP_HASH+'\"]')){\n"
                  "const st=document.createElement('style');\n"
                  "st.setAttribute('data-exact-scope',__APP_HASH);\n"
                  "st.textContent=__LIGHT_CSS;\n"
                  "styleHost."));
    put(out, prepend ? TEXT("prepend") : TEXT("appendChild"));
    put(out, TEXT("(st);\n"
                  "}\n"
                  "container=document.createElement('div');\n"
                  "container.dataset.exactApp=__APP_HASH;\n"
                  "container.dataset.exactInst=instId;\n"
                  "host.appendChild(container);\n"
                  "}\n"
                  "const r=container;\n"
                  "r.innerHTML=__INITIAL_HTML;\n"
                  "const __prefixTree=root=>{\n"
                  "if(shadow||!root||!root.querySelectorAll)return;\n"
                  "for(const el of root.querySelectorAll('[id]')){\n"
                  "const cur=el.getAttribute('id');\n"
                  "if(cur&&!cur.startsWith(instId+'-'))el.setAttribute('id',instPrefix(cur));\n"
                  "}\n"
                  "for(const attr of __IDREF_ATTRS){\n"
                  "for(const el of root.querySelectorAll('['+attr+']')){\n"
                  "const cur=el.getAttribute(attr);\n"
                  "if(!cur)continue;\n"
                  "const next=cur.split(/\\s+/).map(tok=>tok&&!tok.startsWith(instId+'-')?instPrefix(tok):tok).join(' ');\n"
                  "if(next!==cur)el.setAttribute(attr,next);\n"
                  "}\n"
                  "}\n"
                  "};\n"
                  "__prefixTree(r);\n"
                  "const doc=r.getRootNode();\n"
                  "const __activeEl=()=>{const a=doc.activeElement;return a&&r.contains(a)?a:null;};\n"
                  "const __byId=id=>{const pid=instPrefix(id);return (typeof doc.getElementById==='function'?"
                  "doc.getElementById(pid):null)||r.querySelector('[id=\"'+String(pid).replace(/\\\\/g,'\\\\\\\\')"
                  ".replace(/\"/g,'\\\\\"')+'\"]');};\n"
                  "const __noop=()=>{};\n"));
}

static void lifetime(struct builder *out, bool split_reader, bool intersections) {
    put(out, TEXT("\nif(signal){\n"
                  "if(signal.aborted)routeEmbedAc.abort(signal.reason);\n"
                  "else signal.addEventListener('abort',()=>routeEmbedAc.abort(signal.reason),"
                  "{once:true,signal:routeEmbedAc.signal});\n"
                  "}\n"
                  "const __obs=[],__chans=[],__timers=new Set();\n"
                  "const __RO=typeof ResizeObserver==='function'?class extends ResizeObserver{"
                  "constructor(cb){super(cb);__obs.push(this);}}:class{observe(){}disconnect(){}};\n"
                  "const __MO=typeof MutationObserver==='function'?class extends MutationObserver{"
                  "constructor(cb){super(cb);__obs.push(this);}}:class{observe(){}disconnect(){}};\n"));
    if (intersections)
        put(out, TEXT("const __IO=typeof IntersectionObserver==='function'?class extends IntersectionObserver{"
                      "constructor(cb,area){super((...a)=>routeEmbedAc.signal.aborted?this.disconnect():cb(...a),area);"
                      "__obs.push(this);}observe(n){if(!routeEmbedAc.signal.aborted)super.observe(n);}"
                      "}:class{observe(){}unobserve(){}disconnect(){}};\n"));
    put(out, TEXT("const __BC=typeof BroadcastChannel==='function'?class extends BroadcastChannel{"
                  "constructor(n){super(n);__chans.push(this);}}:class{postMessage(){}close(){}};\n"
                  "const __sig=s=>{if(!s)return routeEmbedAc.signal;"
                  "if(typeof AbortSignal!=='undefined'&&typeof AbortSignal.any==='function')"
                  "return AbortSignal.any([routeEmbedAc.signal,s]);"
                  "const ac=new AbortController(),end=e=>ac.abort(e?.target?.reason);"
                  "if(routeEmbedAc.signal.aborted||s.aborted)ac.abort(routeEmbedAc.signal.aborted?"
                  "routeEmbedAc.signal.reason:s.reason);else{"
                  "routeEmbedAc.signal.addEventListener('abort',end,{once:true,signal:ac.signal});"
                  "s.addEventListener('abort',end,{once:true,signal:ac.signal});}return ac.signal;};\n"
                  "const __on=(t,ev,fn,opt)=>t?.addEventListener?.(ev,fn,typeof opt==='object'&&opt?"
                  "{...opt,signal:__sig(opt.signal)}:{capture:!!opt,signal:routeEmbedAc.signal});\n"
                  "const addEventListener=(t,fn,opt)=>__on(window,t,fn,opt);\n"
                  "const setTimeout=(fn,ms,...a)=>{const id=globalThis.setTimeout(()=>{"
                  "__timers.delete(id);fn(...a);},ms);__timers.add(id);return id;};\n"
                  "const setInterval=(fn,ms,...a)=>{const id=globalThis.setInterval(fn,ms,...a);"
                  "__timers.add(id);return id;};\n"
                  "const clearTimeout=id=>{__timers.delete(id);globalThis.clearTimeout(id);};\n"
                  "const clearInterval=id=>{__timers.delete(id);globalThis.clearInterval(id);};\n"
                  "if(!shadow){\n"
                  "const __idMo=new __MO(()=>__prefixTree(r));\n"
                  "__idMo.observe(r,{childList:true,subtree:true,attributes:true,attributeFilter:['id',...__IDREF_ATTRS]});\n"
                  "}\n"
                  "const __baseDestroy=r.exactDestroy;\n"
                  "routeEmbedAc.signal.addEventListener('abort',()=>{"
                  "for(const o of __obs)try{o.disconnect();}catch{}"
                  "for(const c of __chans)try{c.close();}catch{}"
                  "for(const id of __timers)try{globalThis.clearTimeout(id);globalThis.clearInterval(id);}catch{}"
                  "__timers.clear();"));
    if (!split_reader)
        put(out, TEXT("if(typeof routeSplitCleanup==='function')routeSplitCleanup();"));
    put(out, TEXT("},{once:true});\n"));
}

static void intercept(const struct web_projection *context, struct builder *out) {
    put(out, TEXT("r.addEventListener('click',e=>{\n"
                  "if(e.defaultPrevented||e.button!==0||e.metaKey||e.ctrlKey||e.shiftKey||e.altKey)return;\n"
                  "const path=typeof e.composedPath==='function'?e.composedPath():[e.target];\n"
                  "const a=path.find(n=>n&&n.nodeType===1&&n.tagName==='A'&&n.hasAttribute('href'));\n"
                  "if(!a||a.matches('[target]:not([target=\"\"],[target=_self i]),[download]'))return;\n"
                  "const href=a.getAttribute('href');\n"
                  "if(!href||!href.startsWith('/')||href.startsWith('//'))return;"));
    if (context->external.exact.count || context->external.prefixes.count) {
        put(out, TEXT("{const path=href.split(/[?#]/,1)[0];if(a.dataset.exactLocal!=='1'&&("));
        web_external_paths(context, out);
        put(out, TEXT("))return;}"));
    }
    put(out, TEXT("\nconst ev=new CustomEvent('exact-navigate',{detail:{url:href},"
                  "cancelable:true,bubbles:true,composed:true});\n"
                  "if(!host.dispatchEvent(ev))return;\n"
                  "e.preventDefault();\n"
                  "navigate(href);\n"
                  "},{signal:routeEmbedAc.signal});\n"));
}

static void register_element(struct builder *out, struct slice tag) {
    struct slice name = json_print(json_text(tag));
    put_format(out, "if(typeof customElements!=='undefined'&&!customElements.get({})){{\n"
                    "customElements.define({},class extends HTMLElement{{\n", name, name);
    put(out, TEXT("connectedCallback(){this._exact=mount(this,{initialUrl:this.getAttribute('initial-url')||'/',"
                  "shadow:this.getAttribute('shadow')!=='false',storageKey:this.getAttribute('storage-key')||undefined});}\n"
                  "disconnectedCallback(){this._exact?.destroy();this._exact=null;}\n"
                  "navigate(url){return this._exact?.navigate(url);}\n"
                  "get url(){return this._exact?.url?" "?'/';}\n"
                  "});\n}\n"));
}

bool web_bundle_module(const struct web_projection *context, struct slice css, struct slice markup,
                       struct slice *out, struct slice *error) {
    const struct web_recording *options = context->recording;
    const struct web_page *page = &context->page;
    struct slice history = options->history.length ? options->history : TEXT("memory");
    struct slice html, body;
    TRY(activation(markup, page->activation, history, &html, &body, error));
    struct slice hash = web_route_app_key(context);
    struct builder module = {};
    put_format(&module, "// Exact3 embedded Web module (LLP 1212.002 D4)\n"
                        "let __exactInstSeq=0;\n"
                        "const __SHADOW_CSS={};\n"
                        "const __LIGHT_CSS={};\n"
                        "const __INITIAL_HTML={};\n"
                        "const __APP_HASH={};\n",
               json_print(json_text(web_shadow_css(css))), json_print(json_text(web_light_scope_css(hash, css))),
               json_print(json_text(html)), json_print(json_text(hash)));
    bool split_reader = false;
    EACH (row, context->plan->resources)
        split_reader |= slice_equal(plan_str(context->plan, plan_type(context->plan, row->ty)->name), PLAN_SPLIT_READ);
    mount_root(&module, page->covered || context->split || page->joined_height, split_reader,
               slice_contains(html, TEXT(" form=\"")), slice_contains(body, TEXT("__ownId(")));
    put(&module, web_history_adapter(history));
    lifetime(&module, split_reader, slice_contains(body, TEXT("new __IO(")));
    intercept(context, &module);
    put(&module, body);
    bool routed = context->plan->router.some && !context->snapshot;
    put(&module, TEXT("\nfunction navigate(url){"));
    if (routed)
        put(&module, TEXT("if(routeEmbedAc.signal.aborted)return;routeInput(String(url||'/'));"));
    else
        put(&module, TEXT("void url;"));
    put(&module, TEXT("}\nfunction destroy(){__baseDestroy?.();"
                      "if(shadow&&host.shadowRoot)host.shadowRoot.textContent='';else r.remove();}\n"
                      "return {destroy,navigate,get url(){"));
    put(&module, routed ? TEXT("return routeTop()?.[2]||'/';") : TEXT("return '/';"));
    put(&module, TEXT("}};\n}\n"));
    if (options->element.some)
        register_element(&module, options->element.value);
    *out = built(&module);
    return true;
}
