static void theme_tokens(void) {
    int level=block(0);
    while(indent==level){
        if(token_count==TOKENS)fail("too many tokens");
        Paint *t=&tokens[token_count++];
        t->key=design_name();
        need("=");
        t->light=t->dark=string();
        check_motion_token(t);
        next();
    }
}
static void active_style(Node *n);
static void view_attributes(Node *n,int level) {
    attrs(n);
    next();
    // An indented attribute line continues the opening tag. Leave actual
    // child lines for recursive view parsing.
    bool active=false, disabled=false;
    while (indent > level && (alpha(*p) || *p == '-' || *p == ':')) {
        if (web_target && take(":disabled")) {
            if (disabled) fail("syntax-state: duplicate :disabled");
            disabled=true;
            disabled_style(n);
            continue;
        }
        if (take(":active")) {
            if (active) fail("syntax-state: duplicate :active");
            active=true;
            active_style(n);
            continue;
        }
        if (*p==':') break;
        char *save = p;
        take("-");
        name();
        bool continuation = take("=");
        p = save;
        if (!continuation) break;
        attrs(n);
        next();
    }
}

static void active_style(Node *n) {
    int nested=block(indent);
    while (indent==nested) {
        char *key=name();
        if (!(eq(key,"scale") || eq(key,"opacity") || eq(key,"translate") ||
              eq(key,"rotate"))) fail("unsupported :active property '%s'",key);
        need("=");
        Expr x=atom();
        if (check_only && (eq(key,"translate") || eq(key,"rotate")))
            fail("lower-state-row: '%s' cannot change inside :active",key);
        if (x.type==NUMBER && eq(key,"scale")) {
            char *end;
            bool negative=!strncmp(x.code,"(-(double)",10);
            double literal=strtod(x.code+(negative ? 10 : 0),&end);
            if (negative ? eq(end,")") && literal>=0 : !*end && literal<=0)
                fail("lower-attr-value: :active scale must be positive");
        }
        char *value=x.type==NUMBER ? style_number(x.code,false) : as(x,STRING);
        put_style(n,format("active-%s",key),value);
        next();
    }
}

static bool known_role(const char *token);
static const char *first_role(const char *code,char roles[CAP]) {
    if (!decoded_bytes(code,roles)) return "";
    const char *space=" \t\n\r\f";
    char *at=roles+strspn(roles,space);
    if (!*at) return "";
    while (*at) {
        char *token=at;
        at+=strcspn(at,space);
        if (*at) *at++=0;
        if (known_role(token)) return token;
        at+=strspn(at,space);
    }
    fail("lower-unknown-role: no recognized ARIA role");
}

// Use authored tags. Host lowering can omit a tag or replace it with the
// projection used to draw a control. Component calls have no wrapper here.
static const char *view_tag(const Node *n) {
    return n->source_tag ? n->source_tag : n->tag ? n->tag : "";
}
static const Node *view_parent(const Node *n) {
    return n->parent>=0 && n->parent<n-nodes ? &nodes[n->parent] : NULL;
}
static bool table_section(const char *tag) {
    return eq(tag,"thead") || eq(tag,"tbody") || eq(tag,"tfoot");
}
static bool table_cell(const char *tag) {
    return eq(tag,"th") || eq(tag,"td");
}
static bool dl_group(const char *tag) {
    return eq(tag,"column") || eq(tag,"row") || eq(tag,"view");
}
static void check_table_position(const Node *n) {
    const Node *parent=view_parent(n);
    const Node *outer=parent ? view_parent(parent) : NULL;
    const char *tag=view_tag(n), *in=parent ? view_tag(parent) : "";
    bool section=table_section(tag) || eq(tag,"caption");
    bool row=eq(tag,"tr");
    if ((section && !eq(in,"table")) || (row && !eq(in,"table") && !table_section(in)) ||
        (table_cell(tag)!=eq(in,"tr")) || (eq(in,"table") && !section && !row) ||
        (table_section(in) && !row))
        fail("lower-table-content: invalid '%s' under '%s'",tag,in);
    bool group=outer && eq(view_tag(outer),"dl") && dl_group(in);
    bool item=eq(tag,"dt") || eq(tag,"dd");
    if ((item && !eq(in,"dl") && !group) || (group && !item) ||
        (eq(in,"dl") && !item && !dl_group(tag)))
        fail("lower-dl-content: invalid '%s' under '%s'",tag,in);
}

static bool view_literal(const char *code,const char *word) {
    if (!code) return false;
    char text[CAP];
    if (decoded_bytes(code,text)) return eq(text,word);
    size_t len=strlen(word);
    return code[0]=='"' && !strncmp(code+1,word,len) && eq(code+len+1,"\"");
}
static void check_view_context(const Node *n) {
    bool lock=style_value(n,"orientationlock");
    if (!(lock || n->native_button || n->is_heading)) return;
    const Node *child=NULL, *grandchild=NULL;
    for (const Node *a=n; a; grandchild=child,child=a,a=view_parent(a)) {
        bool popover=style_value(a,"popover");
        if (lock && (popover || eq(view_tag(a),"dialog")))
            fail("orientationlock-in-top-layer: orientationlock belongs outside dialogs and popovers");
        if (!child) continue;
        if (n->is_heading && a->button_style)
            fail("lower-button-style: a styled button cannot contain a heading");
        if (!n->native_button) continue;
        if (eq(view_tag(a),"canvas") || eq(view_tag(a),"button"))
            fail("lower-button-context: native button inside '%s'",view_tag(a));
        if (popover && grandchild && !view_literal(a->role,"alertdialog") &&
            !(grandchild==n && view_literal(child->role,"group")))
            fail("lower-button-context: place the button directly in the popover or its section");
    }
}

static void check_scroll_start(const Node *n) {
    const char *start=style_value(n,"scroll-start");
    if (!start) return;
    if (!(view_literal(start,"start") || view_literal(start,"end")))
        fail("lower-attr-value: scroll-start must be a literal start or end");
    if (!eq(view_tag(n),"scroll")) return;
    if (style_value(n,"scrollLeft") || style_value(n,"scrollTop"))
        fail("lower-scroll-start: specify either scroll-start or an offset");
    // Apply the shorthand and both longhands in source order.
    char x[CAP]="scroll",y[CAP]="scroll";
    for (int j=0;j<n->style_count;++j) {
        const char *key=n->styles[j].key, *value=n->styles[j].value;
        if (eq(key,"overflow")) {
            char words[CAP];
            if (!decoded_bytes(value,words)) return;
            int axes=sscanf(words,"%1023s %1023s",x,y);
            if (axes==1) strcpy(y,x);
        } else if (eq(key,"overflow-x") && !decoded_bytes(value,x)) return;
        else if (eq(key,"overflow-y") && !decoded_bytes(value,y)) return;
    }
    if (!(eq(x,"scroll") || eq(x,"auto")) || !(eq(y,"hidden") || eq(y,"clip")))
        fail("lower-scroll-start: scroll-start needs a horizontal scroll with clipped y");
}

static bool route_has_id(const Node *owner,const char *id) {
    for (int k=(int)(owner-nodes); k<count; ++k) {
        const Node *n=&nodes[k], *ancestor=n;
        while (ancestor && ancestor>owner) ancestor=view_parent(ancestor);
        if (ancestor!=owner) break;
        char literal[CAP];
        if (n->dom_id && (!decoded_bytes(n->dom_id,literal) || eq(id,literal))) return true;
    }
    return false;
}
static bool web_sibling(const char *url);
static void check_route_node(const Node *n) {
    if (style_value(n,"navigationBar") && (!n->nav_key || n->nav_back))
        fail("lower-route-bar: navigationBar belongs on a route");
    if (n->nav_key && n!=nodes && nodes[0].nav_key) {
        const Node *parent=view_parent(n);
        if (!n->outlet_route && parent && parent!=nodes && !view_literal(parent->role,"tabpanel"))
            fail("lower-route-place: route must be a child of the navigation root or a tab panel");
        char id[CAP];
        if (decoded_bytes(style_value(n,"navigationScroll"),id) && *id && !route_has_id(n,id))
            fail("lower-route-scroll: no element with id '%s' in this route",id);
    }
    char href[CAP];
    if (route_count && routes[0].component && !n->svg &&
        decoded_bytes(style_value(n,"href"),href) && *href=='/' && href[1]!='/' && href[1]!='\\') {
        if (web_sibling(href)) return;
        char *address=location_path(href);
        for (int i=0;i<route_count;++i)
            if (covers_path(routes[i].match_path,address)) return;
        for (int i=0;i<redirect_count;++i)
            if (covers_path(redirects[i].source.match_path,address)) return;
        fail("type-link-href: no declared route for '%s'",href);
    }
}

#include "compile-collections-check.h"

static Component *inactive_component(char *id) {
    LocalName ref=resolve_local(id);
    for (int i=0;i<component_count;++i)
        if (components[i].at.path==ref.owner && eq(ref.name,components[i].id)) return &components[i];
    return NULL;
}

// A component need not be mounted for its named arguments to be checked.
// Use the same parameter lookup as the expander. Advance past expressions
// without evaluating them, since their bindings belong to an inactive view.
static int inactive_call(Component *def, char **keys) {
    int count=0;
    while (!end() && !take(")")) {
        if (!keys && !alpha(*p)) return 0;
        char *key=name();
        if (keys) {
            if (count==64) fail("too many component arguments");
            for (int j=0;j<count;++j)
                if (eq(keys[j],key)) fail("duplicate argument '%s'",key);
            need("=");
            space();
            if (end() || *p==',' || *p==')') fail("missing value for prop '%s'",key);
            if (eq(key,"bind")) {
                binding_keys(def,keys,count);
                count+=2;
            } else keys[count++]=key;
        } else if (!take("=")) return 0;
        if (!eq(key,"bind") && !eq(key,"key")) {
            Position at=position();
            enum ParameterKind kind=parameter_kind(def,key);
            restore(at);
            if (kind==NO_PARAMETER) fail("type-unknown-prop: unknown prop '%s' on '%s'",key,def->id);
        }
        int nested=0;
        char quote=0;
        while (*p) {
            char c=*p++;
            if (quote) {
                if (c=='\\' && *p) ++p;
                else if (c==quote) quote=0;
            } else if (c=='"' || c==96) quote=c;
            else if (strchr("([{",c)) ++nested;
            else if (strchr(")]}",c)) {
                if (!nested) return count;
                --nested;
            } else if (!nested && c==',') break;
        }
    }
    return count;
}
static void check_inactive_calls(void) {
    Position after=position();
    for (int j=0;j<component_count;++j) {
        if (expanded_component[j]) continue;
        restore(components[j].at);
        skip_line();
        int member=indent;
        bool in_view=false;
        while (indent>0) {
            if (indent==member) in_view=take("view");
            else if (in_view && isupper((unsigned char)*p)) {
                char *id=name();
                if (take("(")) {
                    Component *def=inactive_component(id);
                    if (def) inactive_call(def,NULL);
                }
            }
            skip_line();
        }
    }
    restore(after);
}

// A grid or row can size a child along its cross axis. A stacking
// container needs a bounded column for a shrinking scroll to fit.
static bool bounded_scroll_parent(const Node *n) {
    const Node *parent=view_parent(n);
    if (!parent) return false;
    const char *tag=view_tag(parent), *display=style_value(parent,"display");
    const char *axis=style_value(parent,"flex-direction");
    if (eq(tag,"canvas") || eq(tag,"dialog") || view_literal(display,"grid") ||
        view_literal(display,"inline-grid")) return true;
    bool column=eq(tag,"column") || eq(tag,"button");
    if (display && !(view_literal(display,"flex") || view_literal(display,"inline-flex")))
        return display[0]!='"';
    if (!display && !column && !eq(tag,"row")) return false;
    if (axis ? !(view_literal(axis,"column") || view_literal(axis,"column-reverse")) : !column)
        return true;
    if (view_literal(style_value(n,"flex-shrink"),"0") || view_literal(style_value(n,"flex"),"none"))
        return false;
    return collection_bound(parent) || (parent->absolute && parent->inset) ||
           ((parent->min_zero&2) && bounded_scroll_parent(parent));
}
static void check_scroll_bounds(const Node *n) {
    if (!eq(view_tag(n),"scroll") || collection_bound(n) || bounded_scroll_parent(n) ||
        view_literal(style_value(n,"overflow-y"),"hidden")) return;
    if (n->absolute && (n->inset || ((n->top || style_value(n,"top")) && style_value(n,"bottom"))))
        return;
    if ((n->width || n->full_width || n->dimensions[0]) && style_value(n,"aspect-ratio")) return;
    fail("lower-scroll-unbounded: add a height, a max-height or a flex bound to scroll");
}

static bool given_dialog_name(const char *code);
static bool widget_content(const char *role) {
    static const char *roles[]={"button","checkbox","gridcell","link","menuitem","menuitemcheckbox",
                                "menuitemradio","option","radio","switch","tab","treeitem",NULL};
    for (int i=0;roles[i];++i) if (same_tag(roles[i],role)) return true;
    return false;
}

static void check_structure(void) {
    int saved=line;
    if (check_only) check_inactive_calls();
    if (check_only)
        for (int j=0;j<bound;++j)
            if (bindings[j].writable && bindings[j].value.type==OPEN_OPTION)
                fail("type-cannot-infer: annotate the type of '%s'",bindings[j].name);
    check_collections();
    bool spoken[MAX_NODES]={0}, merged[MAX_NODES]={0};
    for (int i=count-1;i>=0;--i) {
        const Node *n=&nodes[i];
        if (!n->source_tag) continue;
        line=n->source_line;
        char roles[CAP];
        const char *role=first_role(n->role,roles);
        check_table_position(n);
        check_view_context(n);
        check_scroll_start(n);
        check_scroll_bounds(n);
        check_route_node(n);
        if (n->svg_child && style_value(n,"color-scheme"))
            fail("lower-svg-attr: color-scheme is not allowed inside SVG");
        // The experimental native editor also exercises submit on textarea.
        if (check_only && n->submit && eq(view_tag(n),"textarea"))
            fail("lower-handler-tag: submit is not supported on textarea");
        if ((n->release_mask&(1<<EX_PAN_CANCEL)) &&
            (!(n->mask&EX_PAN) || style_value(n,"gesture")))
            fail("lower-layout-pan-cancel: pancancel needs a layout pan on the same element");
        if (n->merge && n->label)
            fail("lower-a11y-merge-conflict: use either aria-label or a11y-merge");
        const char *hidden=style_value(n,"aria-hidden"), *alt=style_value(n,"alt");
        bool text=(n->kind==EX_TEXT || n->kind==EX_BUTTON) && given_dialog_name(n->text);
        bool name=given_dialog_name(n->label) || given_dialog_name(style_value(n,"aria-labelledby"));
        bool content=spoken[i] || text || given_dialog_name(alt);
        if (n->merge && !n->collapsed_caption && !merged[i])
            fail("lower-a11y-merge-empty: no content to merge");
        if (check_only && *role && !hidden && !name && !n->svg && !n->merge &&
            n->kind!=EX_INPUT && n->kind!=EX_TOGGLE && !style_value(n,"-exact-button-role") &&
            ((!content && widget_content(role)) || same_tag(role,"slider") || same_tag(role,"scrollbar") ||
             same_tag(role,"textbox") || same_tag(role,"spinbutton") || same_tag(role,"searchbox")))
            fail("lower-control-unnamed: give '%s' an accessible name",role);
        if (!view_parent(n)) continue;
        spoken[n->parent]|=name || content;
        if (view_literal(hidden,"true") || (hidden && eq(hidden,"(1?\"true\":\"false\")")) ||
            view_literal(style_value(n,"display"),"none")) continue;
        if (n->label || alt) merged[n->parent]|=given_dialog_name(n->label ? n->label : alt);
        else merged[n->parent]|=merged[i] || text;
    }
    line=saved;
}
