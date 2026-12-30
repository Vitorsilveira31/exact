// web/src/page_scroll.rs, LLP 1172.011.001
#include "page-scroll.h"

bool web_page_scroller(const struct plan *plan, uint32_t site) {
    EACH (binding, sites_node_bindings(plan, &plan->nodes.at[site])) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_SCROLL_DOCUMENT))
            continue;
        struct plan_value_option fixed = code_binding_literal_value(plan, *binding);
        return fixed.some && fixed.value.kind == PLAN_VALUE_BOOL && fixed.value.bool_;
    }
    return false;
}

bool web_page_selected(const struct plan *plan) {
    EACH (binding, plan->bindings) {
        if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_SCROLL_DOCUMENT))
            continue;
        struct plan_value_option fixed = code_binding_literal_value(plan, *binding);
        if (fixed.some && fixed.value.kind == PLAN_VALUE_BOOL && fixed.value.bool_)
            return true;
    }
    return false;
}

struct page_comparison {
    struct u8_list subject;
    struct u32_option arm;
    uint64_t text;
    bool equal;
};

static bool compared(const struct plan *plan, uint32_t arm, struct page_comparison *out) {
    const struct regions_row *region = plan_region(plan, plan_arm(plan, arm)->region);
    if (region->kind != REGION_KIND_WHEN)
        return false;
    struct u8_list code = plan_code(plan, region->subject);
    auto instructions = bytecode_instructions(code);
    if (instructions.count < 3)
        return false;
    EACH (inst, instructions)
        if (!inst->ok)
            return false;
    struct bytecode_instruction text = instructions.at[instructions.count - 3].value;
    enum opcode compare = instructions.at[instructions.count - 2].value.op;
    if (text.op != OPCODE_STR || (compare != OPCODE_EQ && compare != OPCODE_NE))
        return false;
    code.count = text.pc;
    *out = (struct page_comparison){code, region->arm, text.args.at[0],
                                    (region->arms.start == arm) == (compare == OPCODE_EQ)};
    return true;
}

bool web_page_exclusive(const struct plan *plan, struct u32_option a, struct u32_option b) {
    while (a.some) {
        uint32_t arm = a.value, region = plan_arm(plan, arm)->region;
        a = plan_region(plan, region)->arm;
        if (plan_region(plan, region)->kind == REGION_KIND_EACH)
            continue;
        for (struct u32_option next = b; next.some;) {
            uint32_t other = next.value, sibling = plan_arm(plan, other)->region;
            next = plan_region(plan, sibling)->arm;
            if (sibling == region) {
                if (arm != other)
                    return true;
                continue;
            }
            struct page_comparison left, right;
            if (!compared(plan, arm, &left) || !compared(plan, other, &right))
                continue;
            if (u32_option_equal(left.arm, right.arm) && u8_list_equal(left.subject, right.subject)
                && (left.text == right.text ? left.equal != right.equal : left.equal && right.equal))
                return true;
        }
    }
    return false;
}

struct u32_option web_page_header(const struct plan *plan, uint32_t site) {
    struct u32_option parent = sites_enclosing(plan, site);
    if (!parent.some)
        return (struct u32_option){};
    for (uint32_t i = 0; i < site; i++) {
        const struct nodes_row *node = &plan->nodes.at[i];
        if (!slice_is(sites_literal_text(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG).value, "header")
            || !u32_option_equal(sites_enclosing(plan, i), parent)
            || web_page_exclusive(plan, plan->nodes.at[site].arm, node->arm))
            continue;
        bool fixed = false;
        EACH (binding, sites_node_bindings(plan, node))
            fixed |= bindings_row_is_style(*binding, GENERATED_STYLE_ID_POSITION_TYPE)
                     && slice_is(bindings_row_direct_text(*binding, plan).value, "fixed");
        if (!fixed)
            return (struct u32_option){true, i};
    }
    return (struct u32_option){};
}

static bool headed(const struct plan *plan) {
    for (uint32_t i = 0; i < plan->nodes.count; i++)
        if (web_page_scroller(plan, i) && web_page_header(plan, i).some)
            return true;
    return false;
}

void web_page_styles(const struct web_projection *context, struct builder *out) {
    if (!context || !web_page_selected(context->plan))
        return;
    put(out, TEXT("html{scrollbar-gutter:stable}"
                  "@layer{body{background-color:Canvas}body :has(" WEB_DOCUMENT_PAGE "),:has(>"
                  WEB_DOCUMENT_PAGE ")>header{background-color:inherit}:has(>" WEB_DOCUMENT_PAGE
                  "):not([hidden]){display:flex;flex-direction:column}body:has(>" WEB_DOCUMENT_PAGE
                  "){min-height:100dvh}}" WEB_DOCUMENT_PAGE
                  "{overflow:clip visible!important;z-index:auto!important;height:auto!important;"
                  "max-height:none!important;flex:1 0 auto!important;isolation:isolate}"
                  "body :has(" WEB_DOCUMENT_PAGE "){position:relative!important;inset:auto!important;"
                  "width:100%!important;height:auto!important;min-height:100dvh!important;flex:1 0 auto!important;"
                  "box-sizing:border-box!important;isolation:isolate}"
                  "html:has(" WEB_DOCUMENT_PAGE ") :is([data-route-pane=\"\"][inert],"
                  "[role=tabpanel]:not([data-exact-scroll-document] *)):not(:has(" WEB_DOCUMENT_PAGE
                  ")){max-height:100dvh!important}"));
    if (headed(context->plan))
        put(out, TEXT(":has(>" WEB_DOCUMENT_PAGE ")>header{position:sticky!important;top:0!important;z-index:1!important}"
                      "html{scroll-padding-top:var(--exact-page-bar,auto)}"
                      ":has(>" WEB_DOCUMENT_PAGE ")>header *{scroll-margin:calc(-1*var(--exact-page-bar,0px)) "
                      "0 var(--exact-page-bar,0px)}"));
    EACH (node, context->plan->nodes) {
        if (!slice_is(sites_literal_text(context->plan, node, GENERATED_PROP_ID_SEMANTIC_TAG).value, "dialog"))
            continue;
        put(out, TEXT("html:has(" WEB_DOCUMENT_PAGE "):has(dialog:modal){overflow:hidden}"
                      "html:has(" WEB_DOCUMENT_PAGE ") dialog:modal{position:fixed!important}"));
        break;
    }
}

void web_page_script(const struct web_projection *context, struct builder *out) {
    if (!context || !web_page_selected(context->plan) || !headed(context->plan))
        return;
    struct slice markup = built(&context->page.markup);
    bool live = context->page.activation.length || slice_contains(markup, TEXT("<script>"));
    if (!live && (!slice_contains(markup, TEXT("<header")) || !slice_contains(markup, TEXT("data-exact-scroll-document"))))
        return;
    static const char header[] = {
#embed "../../../web/src/page-header.js"
    };
    struct slice script = slice_replace((struct slice){header, sizeof header}, TEXT("$page"), TEXT(WEB_DOCUMENT_PAGE));
    struct slice added = TEXT("new MutationObserver(later).observe(document.currentScript.parentElement,"
                              "{childList:true,subtree:true});");
    put(out, TEXT("<script>"));
    put(out, slice_replace(script, TEXT("/*added*/"), live ? added : TEXT("")));
    if (live)
        put(out, TEXT("document.currentScript.remove();"));
    put(out, TEXT("</script>"));
}

void web_page_events(const struct plan *plan, struct builder *out) {
    EACH (node, plan->nodes) {
        if (!node->handlers.len || !web_page_scroller(plan, (uint32_t)(node - plan->nodes.at)))
            continue;
        for (uint32_t i = 0; i < node->handlers.len; i++) {
            enum event_kind event = plan_handler(plan, node->handlers.start + i)->event;
            if (event != EVENT_KIND_SCROLL && event != EVENT_KIND_SCROLLEND)
                continue;
            static const char events[] = {
#embed "../../../web/src/page-events.js"
            };
            struct slice script = slice_replace((struct slice){events, sizeof events}, TEXT("$page"),
                                                 TEXT(WEB_DOCUMENT_PAGE));
            // An inactive branch holds its page in a template for the next visit.
            // Keep the weak listener until collection and reset its last reading.
            script = slice_replace(script, TEXT("if(!n?.isConnected){"),
                                   TEXT("if(n&&!n.isConnected){x=y=0;moved=false;return}if(!n){"));
            put(out, script);
            put(out, TEXT("function pageListen(node,type,run){attachPage(node,type,run);"
                          "node.addEventListener(type,e=>requestAnimationFrame(()=>{if(node.isConnected)run(e)}),"
                          "{passive:true})}"));
            return;
        }
    }
}
