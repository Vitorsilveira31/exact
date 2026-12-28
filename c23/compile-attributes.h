// Parse styles, control bindings, module props and event handlers.
#include "decimal.h"
static char *input_type_expression(void);

// Numeric literals may be exact hexadecimal C constants. Only decimal
// notation belongs in a style or SVG attribute. Fold literals here so
// static styles need no runtime conversion or string buffers.
static char *style_number(char *code, bool px) {
    if (digit(*code)) {
        char *end;
        double value = strtod(code, &end);
        if (!*end) {
            char text[32];
            return format("\"%s%s\"", decimal(text,value), px ? "px" : "");
        }
    }
    char *value = format("decimal(%s,%s)", buffer(), code);
    return px ? concat(value, "\"px\"") : value;
}

static void put_style(Node *n,char *key,char *value){
    if(n->style_count==64)fail("too many surface properties");
    n->styles[n->style_count].key=key;
    n->styles[n->style_count++].value=value;
}

// A head contributes independently bound fields at its position in the tree.
// Keep it in the projection for visibility and precedence, outside the layout.
static void document_head(int parent,int level,char *visible) {
    if (parent<0 || count==MAX_NODES) fail("expected nested page metadata");
    Node *meta=&nodes[count++];
    meta->tag="head";
    meta->kind=EX_COLUMN;
    meta->parent=parent;
    meta->visible=visible;
    do {
        while (!end()) {
            char *key=name();
            need("=");
            for (int j=0;j<meta->style_count;++j)
                if (eq(meta->styles[j].key,key)) fail("duplicate head property '%s'",key);
            if (eq(key,"status")) {
                int code=integer();
                if (code!=404 && code!=410 && code!=503) fail("expected head status 404, 410 or 503");
                put_style(meta,key,format("\"%d\"",code));
            } else if (eq(key,"title") || eq(key,"description") || eq(key,"robots") ||
                     eq(key,"canonical") || eq(key,"image")) put_style(meta,key,as(atom(),STRING));
            else fail("unsupported head property '%s'",key);
        }
        next();
    } while (indent>level);
}

static void disabled_style(Node *n) {
    int child=block(indent);
    need("opacity");
    need("=");
    put_style(n,"disabled-opacity",style_number(as(atom(),NUMBER),false));
    next();
    if(indent>=child) fail("unsupported :disabled style");
}

// Only the first direct legend is exempt. A nested fieldset can still
// be disabled by another fieldset outside its own legend.
static bool first_legend(int parent, int child) {
    if (!nodes[child].tag || !eq(nodes[child].tag,"legend")) return false;
    for (int j=parent+1; j<child; ++j)
        if (nodes[j].parent==parent && nodes[j].tag && eq(nodes[j].tag,"legend")) return false;
    return true;
}
// The headless test host records arguments without invoking a renderer.
// Surface names do not resolve as expression bindings, even inside rows.
static void observe_surface(Node *n) {
    if (!take("(") || take(")")) return;
    int count=0;
    do {
        space();
        char *before=p;
        char *key=alpha(*p) ? name() : NULL;
        space();
        bool named=key && *p=='=' && p[1]!='=';
        if (named) ++p;
        else {
            if (count) fail("expected a named surface argument");
            p=before;
            key="step";
        }
        for (int j=0;j<n->style_count;++j)
            if (eq(n->styles[j].key,key)) fail("duplicate surface argument");
        Expr x=expression(0);
        if (x.type==NUMBER) put_style(n,key,style_number(x.code,false));
        else if (x.type==BOOL) put_style(n,key,format("(%s?\"true\":\"false\")",x.code));
        else put_style(n,key,as(x,STRING));
        ++count;
        if (!named) break;
    } while (take(","));
    need(")");
}
static void train_surface(Node *n) {
    need("=");
    if(take("glass")) {
        put_style(n,"surface","\"glass\"");
        need("(");
        put_style(n,"material",as(expression(0),STRING));
        need(",");
        put_style(n,"station",as(expression(0),STRING));
    } else if(take("stack")) {
        put_style(n,"surface","\"stack\"");
        need("("); need("northBoard"); need(",");
        put_style(n,"focus",format("json_text(%s)",as(expression(0),OPTIONAL|STRING)));
        need(","); need("deck"); need(",");
        put_style(n,"now",format("decimal(%s,%s)",buffer(),as(expression(0),NUMBER)));
    } else {
        need("allStations");need(".");need("map");need("(");
        put_style(n,"surface","\"map\"");
        put_style(n,"station",as(expression(0),STRING));
        need(","); need("northBoard"); need(",");
        put_style(n,"now",format("decimal(%s,%s)",buffer(),as(expression(0),NUMBER)));
        put_style(n,"progress",format("decimal(%s,train_progress)",buffer()));
        need(",");
        put_style(n,"em",format("decimal(%s,%s)",buffer(),as(expression(0),NUMBER)));
    }
    need(")");
}
// A native button can animate only opacity and transforms. Check each
// property outside timing functions before combining motion preferences.
static bool paint_transition(const char *code) {
    char css[CAP];
    if (!decoded_bytes(code,css)) return true;
    bool native=false;
    for (char *at=css; *at;) {
        if (*at==',') {
            if (!native) return true;
            native=false;
            ++at;
            continue;
        }
        if (isspace((unsigned char)*at)) { ++at; continue; }
        char *start=at;
        int depth=0;
        while (*at && (depth || (*at!=',' && !isspace((unsigned char)*at)))) {
            if (*at=='(') ++depth;
            if (*at==')' && depth) --depth;
            *at=(char)tolower((unsigned char)*at);
            ++at;
        }
        char end=*at;
        *at=0;
        if (eq(start,"opacity") || eq(start,"translate") || eq(start,"scale") ||
            eq(start,"rotate") || eq(start,"transform") || eq(start,"none")) native=true;
        *at=end;
    }
    return !native;
}
// A root that can become narrower than the page must never paint the
// canvas, even in its full-width state. Inspect only the result arms of
// an inline choice, not literals read by the condition.
static bool panel_root;
static bool covering_choice(const char *key, const char *code) {
    for (int i=mode_count-1;i>=0;--i) {
        const ModeChoice *choice=&mode_choices[i];
        if (choice->result==code)
            return covering_choice(key,choice->yes) && covering_choice(key,choice->no);
    }
    char value[CAP];
    if (!decoded_bytes(code,value)) return true;
    if (eq(key,"display")) return eq(value,"flex") || eq(value,"block") || eq(value,"grid");
    if (eq(key,"position")) return eq(value,"relative") || eq(value,"static");
    return eq(value,"100%");
}
// Like web/src/styles.rs, a shadow can select both colour schemes.
// Only inspect result arms. A pair can first appear after activation.
static bool paired_shadow(const char *code) {
    for (int i=mode_count-1;i>=0;--i) {
        const ModeChoice *choice=&mode_choices[i];
        if (choice->result==code)
            return paired_shadow(choice->yes) || paired_shadow(choice->no);
    }
    char value[CAP];
    return decoded_bytes(code,value) && strstr(value,"light-dark(");
}
static Expr layout_atom(Node *n,char *key) {
    if (!web_target || n!=nodes || panel_root) return atom();
    mode_count=0;
    reading_mode=true;
    Expr value=atom();
    reading_mode=false;
    if (mode_count && value.type==STRING && !covering_choice(key,value.code)) panel_root=true;
    return value;
}
static Expr length_atom(Node *n,char *key) {
    mode_count=0;
    reading_mode=length_expression=true;
    Expr value=eq(key,"width") || eq(key,"max-width") ? layout_atom(n,key) : atom();
    reading_mode=length_expression=false;
    if (value.type==STRING) check_length_choices(value.code);
    return value;
}
#include "compile-box.h"
static bool style_attr(Node *n, char *key) {
    static const char *names[] = {
        "lang","field-sizing","anchor-name","position-anchor","user-select",
        "border-left-color","border-left-style",
        "-exact-additional-safe-area","-exact-directional-layout-margins","-exact-preserves-superview-layout-margins",
        "-exact-respects-system-minimum-layout-margins","-exact-safe-area-extend","-exact-safe-area-padding",
        "-exact-scroll-content-inset","-exact-scroll-edge-effect-hidden","-exact-scroll-edge-effect-style",
        "-exact-scroll-indicator-adjustment","-exact-scroll-inset-adjustment","aria-haspopup",
        "data-bar-minimization","data-content-scroll","data-edge","data-extend-under-opaque-bars",
        "data-extended-layout","data-focus-on-show","data-pane-layout","data-safe-area-adjustment",
        "data-title-display","data-vertical-bar","data-vertical-bar-compression",
        "navigationDetent","navigationDetentRequest","navigationGrabber","navigationSelectedDetent",
        "position-area","system-bars-hidden","toolbarPlacement","heightDragFor","transformDragFor","data-keyboard-screen","focusGuide","tab-bar-minimize","aspect-ratio","a11y-merge","scroll-snap-type","draggable","loading","fetchpriority","markup","scope","alt","-exact-tint-color","direction","text-decoration","listStyle","z-index","aria-busy","aria-keyshortcuts","text-wrap","inputmode","autocapitalize","pointer-events","scroll-snap-align","scroll-snap-type",
        "text-overflow","text-decoration-line","bitmap-width","bitmap-height",
        "navigationSource","sharedElement","-exact-layout-transition","-exact-exit-animation","portal","flex-basis","flex-grow",
        "-exact-safe-area-ignore","navigationScroll","viewport-fit","navigationBar","line-clamp","border-top-style","step",
        "scroll-behavior","vertical-align","aria-orientation","aria-expanded","aria-colindex","aria-rowindex","inert","overscroll-behavior","keyboardDismissMode","scrollFollowEnd","swipe-follow","retainFocus","align-self",
        "swipeContent","swipeTrailing","swipeLeading","estimated-item-width",
        "max-width","max-height","scroll-start","intersect-margin","reach-margin","content-visibility","contain-intrinsic-height",
        "row-gap","column-gap","grid-template-columns","grid-template-rows","grid-row","grid-column",
        "contextPopover","popover","popovertarget","interestfor",
        "popovertargetaction","destructive","-exact-press-haptic","href","autocomplete","maxlength",
        "enterkeyhint","rows","min","max",
        "readonly", "aria-labelledby", "aria-describedby", "aria-invalid", "aria-live", "color-scheme", "box-sizing", "-exact-mode", "background-color", "background-image", "border-style",
        "border-color", "box-shadow", "filter", "transition", "viewBox", "fill", "stroke", "hatch", "flex-wrap",
        "command", "commandfor", "navigationPresentation", "orientationlock", "wakelock",
        "font-family", "font-weight", "flex-shrink", "justify-content", "align-items", "white-space",
        "font-style", "wrap-flow", "shape-outside", "text-align", "estimated-item-width", "scrollbar-width", "scrollTop", "scrollLeft",
        "border-bottom-style", "overflow", "overflow-x", "overflow-y", "virtualized", "estimated-item-height",
        "points", "stroke-width", "stroke-linejoin", "stroke-linecap", "pathLength", "stroke-dasharray",
        "animation", "opacity", "object-fit", "transform-origin", "align-content", "clip-path",
        "gesture", "reorderFor", "reorderGroup", "corner-shape", "touch-action", "aria-hidden", "aria-valuetext", "aria-valuenow", "font-stretch", "line-height",
        "font-variation-settings", "tabindex", "border", "translate", "scale",
        "accent-color", "interactive-widget","controls","autoplay","muted","loop","playsinline","preload",
        "title","autocorrect","autofocus","backgroundMaterial","glassGroup","spellcheck","-exact-smart-dashes",
        "-exact-return-presses","-exact-menu","-exact-glass-tint","-exact-smart-quotes","-exact-text-replacement",
        "border-bottom-color","border-top-color","border-right-color","border-right-style",
        "paused","playbackRate","volume","muted","currentTime","flex-direction",NULL
    };
    bool edge=eq(key,"left") || eq(key,"top") || eq(key,"right") || eq(key,"bottom");
    if (edge) n->offsets=true;
    const char *axis=box_axis(key);
    bool length_value = axis || eq(key,"padding-inline") || eq(key,"border-top-left-radius") ||
                        eq(key,"border-bottom-left-radius") || eq(key,"border-bottom-right-radius") ||
                        eq(key,"scroll-margin-right") || eq(key,"scroll-margin-top") || eq(key,"scroll-margin-bottom") ||
                        eq(key,"scroll-padding-top") || eq(key,"scroll-padding-bottom") ||
                        eq(key,"border-top-right-radius") || eq(key,"border-right-width") || eq(key,"scroll-margin-left") || eq(key,"scroll-padding-left") ||
                        eq(key,"scroll-padding-right") || eq(key,"margin") || eq(key,"margin-bottom") || eq(key,"border-top-width") || edge || eq(key,"row-gap") || eq(key,"column-gap") || eq(key,"shape-margin") || eq(key,"letter-spacing") || eq(key, "border-radius") || eq(key, "border-width") ||
                        eq(key,"padding-left") || eq(key,"padding-right") || eq(key,"padding-bottom") ||
                        eq(key,"border-left-width") || eq(key,"border-bottom-width") ||
                        eq(key,"margin-left") || eq(key,"margin-right");
    bool geometry = n->svg && svg_attribute(key) && (n->svg_child || (!eq(key,"width") && !eq(key,"height")));
    int k = 0;
    while (names[k] && !eq(names[k], key)) ++k;
    bool dialog_policy=web_target && n->tag && eq(n->tag,"dialog") && eq(key,"closedby");
    bool span=web_target && n->tag && (eq(n->tag,"td") || eq(n->tag,"th")) &&
              (eq(key,"colspan") || eq(key,"rowspan"));
    bool disclosure=web_target && n->tag && eq(n->tag,"details") && eq(key,"open");
    bool link_option=web_target && n->tag && eq(n->tag,"link") &&
                     (eq(key,"rel") || eq(key,"target") || eq(key,"window"));
    if (!disclosure && !span && !length_value && !geometry && !names[k] && !dialog_policy &&
        !link_option && !(web_target && eq(key,"rotate"))) return false;
    if (eq(key,"-exact-return-presses")) default_button=true;
    if(duo && eq(key,"navigationPresentation"))n->layer="1";
    if (eq(key,"command") || eq(key,"commandfor") || eq(key,"orientationlock") ||
        eq(key,"wakelock") || eq(key,"navigationPresentation")) presentation = true;
    for (int j = 0; j < n->style_count; ++j)
        if (eq(n->styles[j].key, key)) fail("duplicate property '%s'", key);
    if (n->style_count == 64) fail("too many view properties");
    if (eq(key,"autofocus") || eq(key,"inert")) {
        char *value=take("=") ? as(atom(),BOOL) : "1";
        put_style(n,key,format("(%s?\"true\":\"false\")",value));
        return true;
    }
    need("=");
    int j = n->style_count++;
    n->styles[j].key = key;
    if (link_option) {
        char *code=as(atom(),STRING);
        char mode[CAP];
        if (!decoded_bytes(code,mode)) fail("link %s expects a literal",key);
        if (eq(key,"window")) {
            if (!eq(mode,"reuse") && !eq(mode,"new") && !eq(mode,"auto"))
                fail("invalid link window policy");
            window_links=window_commands=effects_used=true;
        }
        n->styles[j].value=code;
    } else if (disclosure) n->styles[j].value=format("(%s?\"true\":\"false\")",as(atom(),BOOL));
    else if (eq(key,"lang")) n->styles[j].value=as(atom(),STRING);
    else if (span) n->styles[j].value=style_number(as(atom(),NUMBER),false);
    else if (length_value || eq(key,"max-width") || eq(key,"max-height")) {
        if (axis) {
            space();
            if (*key=='p' && *p=='-' && strtod(p,NULL)<0)
                fail("lower-attr-value: `%s` expects a nonnegative length",key);
        }
        Expr x=length_atom(n,key);
        if (axis && x.type==STRING) check_box_value(key,axis,x.code);
        if (x.type==STRING) n->styles[j].value=x.code;
        else if (x.type==NUMBER) n->styles[j].value=style_number(x.code,true);
        else fail("expected a length");
    }
    else if (eq(key,"align-items") && take("\"flex-start\"")) {
        n->start=1;
        n->styles[j].value="\"flex-start\"";
    } else {
        bool shadow=web_target && eq(key,"box-shadow");
        if (shadow) {
            mode_count=0;
            reading_mode=true;
        }
        optional_style = web_target && eq(key,"color-scheme");
        Expr x = eq(key,"href") ? look_expression(&address_reads,false) :
                 web_target && eq(key,"-exact-mode") ? mode_expression() :
                 n->kind == EX_BUTTON && paint_key(key) ? look_expression(&n->paint_reads, false) : atom();
        optional_style = false;
        if (web_target && eq(key,"orientationlock"))
            fail("web.static-required: orientationlock needs host support");
        if (web_target && eq(key,"markup")) {
            char reader[CAP];
            if (!decoded_bytes(x.code,reader) || !eq(reader,"markdown"))
                fail("web.static-required: markup needs the constant markdown reader");
        }
        if (web_target && eq(key,"line-clamp")) direct_style_slot(key,x.code);
        if (shadow) {
            reading_mode=false;
            n->paired_shadow=paired_shadow(x.code);
        }
        if (web_target && eq(key,"transition")) n->paint_transition=paint_transition(x.code);
        if (eq(key,"virtualized")) n->virtualized=x.type==BOOL && eq(x.code,"1");
        if (string_type(x.type)) n->styles[j].value=x.code;
        else if (x.type==NUMBER) n->styles[j].value=style_number(x.code,false);
        else if (x.type==BOOL) n->styles[j].value=format("(%s?\"true\":\"false\")",x.code);
        else if (web_target && x.type==(OPTIONAL|STRING) && (eq(key,"text-align") || eq(key,"color-scheme")))
            n->styles[j].value=format("json_text(%s)",x.code);
        else fail("expected a scalar style value");
    }
    return true;
}
static void dimension(Node *n,int k,int *target) {
    space();
    const char *unit=p;
    if (*unit=='"') {
        ++unit;
        while(digit(*unit))++unit;
    }
    if(*unit=='.' && digit(unit[1])){ ++unit;while(digit(*unit))++unit; }
    if ((*p=='"' && digit(p[1]) && !strncmp(unit,"px",2)) || digit(*p)) {
        *target=length();
        if (!*target && web_target && k==3 && n->kind==EX_INPUT) put_style(n,"padding","\"0px\"");
        return;
    }
    static char *keys[]={"width","height","font-size","padding","gap","padding-top"};
    if(n->style_count==64) fail("too many dimensions");
    int j=n->style_count++;
    n->styles[j].key=keys[k];
    if (web_target && k==2) web_font_template=font_math(p);
    Expr value=length_atom(n,keys[k]);
    web_font_template=NULL;
    if (value.type==STRING) { n->styles[j].value=value.code; return; }
    n->dimensions[k]=as(value,NUMBER);
    n->styles[j].value=concat(format("decimal(%s,%s)",buffer(),n->dimensions[k]),"\"px\"");
}
// Only the conditions in a class expression read values from the view.
// Its leaves always name styles, even if a row binding has the same name.
typedef struct { char *key,*condition; int yes,no; } ClassBranch;
static ClassBranch class_branches[MAX_LINES];
static int branch_count;
static int class_branch(void) {
    if (branch_count==MAX_LINES-1) fail("too many class branches");
    int index=++branch_count;
    ClassBranch *branch=&class_branches[index];
    space();
    char *start=p;
    if (alpha(*p)) {
        char *id=name();
        space();
        if (*p==':' || *p==')') {
            branch->key=id;
            return index;
        }
        p=start;
    }
    enter();
    branch->condition=as(expression(-1),BOOL);
    need("?");
    branch->yes=class_branch();
    need(":");
    branch->no=class_branch();
    --depth;
    return index;
}
static char *style_value(const Node *n,const char *key);
#include "compile-atoms.h"
#include "compile-control-input.h"
static int split_width, split_index;
static void remember_alert_layout(Node *n,const char *key);
static void attrs(Node *n) {
    bool heading = n->is_heading, toggle = n->toggle;
    static const char *keys[] = {"testId",      "gap",         "padding", "flex",        "aria-label",
                                 "placeholder", "disabled",    "checked", "value",       "type",
                                 "role",        "aria-level",  "press",   "input",       "change",
                                 "switch",      "align-items", "width",   "buttonStyle",
                                 "padding-top", "name", "aria-checked", "aria-pressed",
                                 "height", "min-height", "min-width", "margin-top", "id",
                                 "font-size", "appearance", "navigationKey", "navigationBack",
                                 "position", "inset", "display", "flex-direction", "aria-selected",
                                 "aria-controls", "navigate", "font", "font-variant-numeric",
                                 "color", "message", "class", "multiple", "document", NULL};
    static_assert(sizeof keys / sizeof keys[0] <= 65);
    while (!end()) {
        if (n->kind==EX_BUTTON && !n->text && (*p=='"' || *p==96)) {
            n->text=as(atom(),STRING);
            continue;
        }
        char *k = take("-") ? format("-%s", name()) : name();
        remember_edge(n,k);
        if (web_target) remember_alert_layout(n,k);
        if (n->tag && eq(n->tag,"datalist") && !eq(k,"id") && !eq(k,"testId") && strncmp(k,"data-",5))
            fail("a datalist does not accept '%s'",k);
        if(duo && n->tag && !strncmp(n->tag,"guide-",6)) {
            if(eq(k,"prompt") || eq(k,"page") || eq(k,"text") || eq(k,"reference") || eq(k,"summary")) {
                need("=");
                Expr x=atom();
                put_style(n,k,x.type==BOOL?format("(%s?\"true\":\"false\")",x.code):as(x,STRING));
                continue;
            }
            if(eq(k,"typed") || eq(k,"picked")) {
                need("=");n->event=INPUT;
                if(eq(n->tag,"guide-segments")) {
                    Action *a=find_action(name());
                    if(!a || a->count!=1 || a->types[0]!=BOOL)fail("expected picked(bool)");
                    n->call=format("act%td(equal(value,\"true\"));",a-actions);
                } else n->call=handler(INPUT);
                continue;
            }
        }
        if(duo && eq(k,"buttonStyle")) {need("=");n->button_style=as(atom(),STRING);continue;}
        if(duo && (eq(k,"focus") || eq(k,"blur") || (eq(k,"change") && n->kind==EX_INPUT))) {
            need("=");
            if(eq(k,"change"))n->change=handler(INPUT);
            else if(eq(k,"focus"))n->focused=handler(PRESS);
            else n->blurred=handler(PRESS);
            continue;
        }
        bool native_field=native_model_target && n->kind==EX_INPUT && uses_generic_host();
        bool group_focus=native_model_target && uses_generic_host() && (eq(k,"focusin") || eq(k,"focusout"));
        bool button_focus=target && eq(target,"android") && n->kind==EX_BUTTON &&
                          uses_generic_host() && (eq(k,"focus") || eq(k,"blur"));
        if ((web_target || native_field || group_focus || button_focus) && !duo && !caltrain) {
            const char *events[]={"focus","blur","focusin","focusout","keyup","keycapture"};
            int slot=-1;
            for (int j=0;j<6;++j) if (eq(k,events[j])) slot=13+j;
            if (slot>=0) {
                need("=");
                if (!web_target) native_input_events=true;
                if (n->custom[slot]) fail("duplicate input event");
                n->custom[slot]=handler(slot>=17?INPUT:FOCUS_INPUT);
                n->mask|=EX_CHANGE<<slot;
                continue;
            }
        }
        if (n->tag && eq(n->tag, "iframe") && !eq(k, "testId")) {
            // Accept only the bundled local page. The standalone document
            // gives it an opaque origin and forwards approved strings.
            need("=");
            if (eq(k, "src") && !n->frame_source) {
                need("\"/deck/index.html\"");
                n->frame_source = true;
            } else if (eq(k, "sandbox") && !n->frame_sandbox) {
                need("\"allow-scripts allow-same-origin\"");
                n->frame_sandbox = true;
            } else if (eq(k, "load") && !n->loaded) {
                n->loaded = handler(PRESS);
            } else if (eq(k, "message") && !n->call) {
                n->message = true;
                n->event = INPUT;
                n->call = handler(INPUT);
            } else fail("unsupported or duplicate frame attribute '%s'", k);
            continue;
        }
        if(caltrain && (eq(k,"focus") || eq(k,"blur"))) {
            need("=");
            char *event=handler(PRESS);
            if(n->kind==EX_ROW){n->call=event;n->event=PRESS;}
            continue;
        }
        if(caltrain && eq(k,"keydown")){
            need("=");
            Action *a=find_action(name());
            if(!a || a->count!=1 || a->types[0]!=STRING)fail("expected key handler");
            n->custom[10]=format("act%td(data);",a-actions);
            n->mask|=EX_CHANGE<<10;
            presentation=true;
            continue;
        }
        if(caltrain && eq(k,"hover")){
            need("=");need("hover");need("(");
            char *key=as(expression(0),STRING);need(")");
            Action *a=find_action("hoverStation");
            if(!a || a->count!=2 || a->types[0]!=STRING || a->types[1]!=BOOL)fail("expected station hover handler");
            n->custom[6]=format("act%td(%s,equal(data,\"true\"));",a-actions,key);
            n->mask|=EX_HOVER;
            continue;
        }
        if(caltrain && eq(k,"surface")){
            train_surface(n);continue;
        }
        if(shop_app && eq(k,"scroll")) {need("=");need("paged");continue;}
        if(shop_app && eq(k,"prompt")) {need("=");n->placeholder=string();continue;}
        if(shop_app && eq(k,"entered")) {need("=");n->event=INPUT;n->call=handler(INPUT);continue;}
        if (files_app && eq(k,"dataTransfer")) {
            need("=");need("DataTransfer");need("(");need("text");need("=");
            if(n->style_count==64)fail("too many styles");
            n->styles[n->style_count].key=k;
            n->styles[n->style_count++].value=as(expression(0),STRING);
            need(")");continue;
        }
        if (web_target && eq(k,"atoms")) {
            bind_link_atoms(n);
            continue;
        }
        if (web_target && control_listener(n,k)) continue;
        if (web_target && eq(k,"scrollsnapchange")) {
            need("=");
            if (n->snapped) fail("duplicate snap listener");
            n->snapped=handler(SNAP_INPUT);
            n->mask|=EX_SNAP;
            continue;
        }
        if (web_target && eq(k,"resize")) {
            need("=");
            space();
            if (*p=='"') put_style(n,k,string());
            else {
                if (n->resized) fail("duplicate resize listener");
                n->resized=handler(RESIZE_INPUT);
                n->mask|=EX_RESIZE;
            }
            continue;
        }
        if (web_target && eq(k,"wheel")) {
            need("=");
            if (n->custom[21]) fail("duplicate wheel listener");
            n->custom[21]=handler(WHEEL_INPUT);
            n->mask|=EX_CHANGE<<21;
            wheel_events=presentation=true;
            continue;
        }
        if (eq(k,"keydown") || eq(k,"beforeunload")) {
            need("=");
            int index=eq(k,"keydown") ? 10 : 11;
            if (native_field && index==10) native_input_events=true;
            if (web_target && index==10 && uses_generic_host() && !fieldbook) {
                if (n->custom[10]) fail("duplicate keydown listener");
                key_events=true;
            }
            if (web_target && index==11 && uses_generic_host()) {
                if (n->custom[11]) fail("duplicate beforeunload listener");
                window_unload=true;
            }
            Action *a=find_action(name());
            if (index==10 && a && a->count==3 && a->types[0]==NUMBER &&
                a->types[1]==STRING && a->types[2]==KEYBOARD) {
                need("(");char *row=as(expression(0),NUMBER);need(")");
                n->custom[index]=format("act%td(%s,data,&shortcut_event);",a-actions,row);
                n->mask|=EX_CHANGE<<index;
                presentation=true;
                continue;
            }
            if (index==10 && a && a->count==2 && a->types[0]==STRING && a->types[1]==KEYBOARD) {
                n->custom[index]=format("act%td(data,&shortcut_event);",a-actions);
                n->mask|=EX_CHANGE<<index;
                presentation=true;
                continue;
            }
            if (!a || a->count!=(index==10) || (a->count && a->types[0]!=STRING))
                fail("incorrect window event signature");
            if (web_target && index==10 && n->kind==EX_INPUT) index=20;
            n->custom[index]=format("act%td(%s);",a-actions,index==11?"":"data");
            n->mask|=EX_CHANGE<<index;
            presentation=true;
            continue;
        }
        if (web_target && eq(k,"list") && n->kind==EX_INPUT && (!n->tag || !eq(n->tag,"textarea"))) {
            need("=");
            if (style_value(n,k)) fail("duplicate suggestion list");
            char *id=string(), text[CAP];
            if (!decoded_bytes(id,text) || !*text || strpbrk(text," \t\n\r\f"))
                fail("expected the literal id of one datalist");
            put_style(n,k,id);
            continue;
        }
        if (eq(k,"label") && n->tag && eq(n->tag,"optgroup")) {
            need("=");
            if (style_value(n,k)) fail("duplicate option group label");
            put_style(n,k,as(atom(),STRING));
            continue;
        }
        if (eq(k,"bind")) {
            need("=");
            Binding *state=lookup(name());
            if (n->call) fail("expected a writable binding");
            char *member=NULL;
            Expr value=binding_value(state,&member);
            if (web_target && n->tag && eq(n->tag,"dialog")) {
                if (n->dialog_binding || value.type!=(STRING|OPTIONAL) || strncmp(value.code,"model.",6))
                    fail("expected an optional string state for dialog binding");
                n->dialog_binding=value.code;
            } else if (n->tag && eq(n->tag,"range")) {
                n->text=format("decimal(%s,%s)",buffer(),as(value,NUMBER));
                n->event=INPUT;
                n->call=binding_edit(state,member,(Expr){NUMBER,"range_value(value)"});
            } else if (n->kind==EX_TOGGLE) {
                n->checked=as(value,BOOL);
                n->event=CHANGE;
                n->commit=web_target;
                n->call=binding_edit(state,member,(Expr){BOOL,web_target ? web_checked : format("!(%s)",value.code)});
            } else if (n->kind==EX_INPUT || (n->tag && eq(n->tag,"select"))) {
                n->text=n->kind==EX_INPUT ? as(value,STRING) : choice_value(n,value);
                n->bound_value=state->name;
                n->event=INPUT;
                n->call=binding_edit(state,member,(Expr){STRING,"value"});
            } else fail("unsupported binding target");
            continue;
        }
        if (eq(k,"style")) {
            need("=");
            bool bracketed=take("[");
            if (!bracketed && !web_target) fail("expected a style list");
            n->class_name=name();
            if (take("(")) {n->class_arg=as(look_expression(&n->class_reads, true),BOOL);need(")");}
            if (bracketed) need("]");
            continue;
        }
        if (n->tag && ((eq(n->tag,"item-label") && eq(k,"code")) ||
                       (eq(n->tag,"badge-preview") && eq(k,"token")))) {
            if(n->style_count>=64)fail("too many props");
            need("=");
            int j=n->style_count++;
            n->styles[j].key=k;n->styles[j].value=as(atom(),STRING);
            continue;
        }
        if (n->tag && eq(n->tag,"live-video")) {
            int j = eq(k,"playing") ? 10 : eq(k,"interaction") ? 11 :
                    eq(k,"stalled") ? 12 : eq(k,"unavailable") ? 9 : -1;
            if (j >= 0) {
                need("=");
                Action *a=find_action(name());
                Type t = j == 10 ? size_shape : j == 11 ? input_shape : STRING;
                if (!a || a->count!=1 || a->types[0]!=t || n->custom[j])
                    fail("expected a matching live-video callback");
                n->custom[j]=format("act%td(%s);",a-actions,t==STRING ? "data" : "camera");
                n->mask|=EX_CHANGE<<j;
                continue;
            }
            bool flag=eq(k,"paused") || eq(k,"interactive") || eq(k,"relay");
            if (flag || eq(k,"source") || eq(k,"format") || eq(k,"description") || eq(k,"rotation")) {
                need("=");
                if (n->style_count==64) fail("too many live-video props");
                int index=n->style_count++;
                n->styles[index].key=k;
                n->styles[index].value=flag ? format("(%s?\"true\":\"false\")",as(atom(),BOOL)) :
                    eq(k,"rotation") ? format("decimal(%s,%s)",buffer(),as(atom(),NUMBER)) : as(atom(),STRING);
                continue;
            }
        }
        if (page_tag(n->tag) && eq(k,"src")) {
            need("=");
            if(n->style_count>=64)fail("too many page props");
            int j=n->style_count++;
            n->styles[j].key=k;
            n->styles[j].value=string();
            continue;
        }
        if (page_tag(n->tag) && (eq(k,"onreply") || eq(k,"onnotice") || eq(k,"onstatus"))) {
            need("=");
            int j=eq(k,"onnotice") ? 11 : 10;
            Action *a=find_action(name());
            if (!a || a->count!=1 || a->types[0]!=STRING || n->custom[j]) fail("expected a page handler");
            n->custom[j]=format("act%td(data);",a-actions);
            n->mask|=EX_CHANGE<<j;
            continue;
        }
        if(n->tag && eq(n->tag,"camera-preview")) {
            if(eq(k,"feed") || eq(k,"grid")) {
                need("=");
                if(n->style_count>=64)fail("too many camera props");
                int j=n->style_count++;
                n->styles[j].key=k;
                n->styles[j].value=eq(k,"grid") ?
                    format("(%s?\"true\":\"false\")",as(atom(),BOOL)) : as(atom(),STRING);
                continue;
            }
            if(eq(k,"phase") || eq(k,"picked")) {
                need("=");
                int j=eq(k,"phase")?10:11;
                Action *a=find_action(name());
                if (!a || a->count!=1 || a->types[0]!=STRING || n->custom[j]) fail("expected a preview handler");
                n->custom[j]=format("act%td(data);",a-actions);
                n->mask|=EX_CHANGE<<j;
                continue;
            }
        }
        if (n->tag && eq(n->tag,"camera-box") &&
            (eq(k,"scanned") || eq(k,"unavailable") || eq(k,"presentationFailed"))) {
            int j=eq(k,"scanned")?10:eq(k,"unavailable")?11:12;
            need("=");
            Action *a=find_action(name());
            if (!a || a->count!=1 || a->types[0]!=STRING || n->custom[j]) fail("expected a camera event handler");
            n->custom[j]=format("act%td(data);",a-actions);
            n->mask|=EX_CHANGE<<j;
            continue;
        }
        if (fence_import && (eq(k,"geofenceenter") || eq(k,"geofenceleave"))) {
            if(n->parent!=-1) fail("fence events require a root handler");
            need("=");
            Action *a=find_action(name());
            if(!a || a->count!=1 || a->types[0]!=fence_event_type) fail("expected GeofenceEvent handler");
            char **slot=eq(k,"geofenceenter")?&fence_enter:&fence_leave;
            if(*slot) fail("duplicate crossing handler");
            *slot=format("act%td(event);",a-actions);
            continue;
        }
        if(n->tag && eq(n->tag,"canvas") && eq(k,"surface")) {
            if(n->style_count>62)fail("too many attributes");
            need("=");
            int j=n->style_count++;
            n->styles[j].key=k;
            char *surface = name();
            n->styles[j].value=format("\"%s\"",surface);
            if (test_oracle && !meter_used && !terminal_surface) {
                observe_surface(n);
                continue;
            }
            need("(");
            if (terminal_surface && eq(surface,"terminal")) {
                if (n->style_count>62) fail("too many terminal properties");
                for (int arg=0;arg<2;++arg) {
                    if (arg) need(",");
                    const char *key=arg ? "work" : "name";
                    need(key); need("=");
                    int m=n->style_count++;
                    n->styles[m].key=(char *)key;
                    n->styles[m].value=as(expression(0),STRING);
                }
                need(")");
            } else if (meter_used) {
                if (!eq(surface,"meter")) fail("unknown surface");
                need("level");
                need("=");
                int m=n->style_count++;
                n->styles[m].key="level";
                n->styles[m].value=format("meter_level(%s,%s)",buffer(),as(expression(0),NUMBER));
                need(")");
            } else if(!take(")")){
                int m=n->style_count++;
                n->styles[m].key="step";
                n->styles[m].value=format("decimal(%s,%s)",buffer(),as(expression(0),NUMBER));
                need(")");
            }
            continue;
        }
        if((live_list || reflow_used || web_target || (native_model_target && uses_generic_host())) && eq(k,"scroll")){
            if (native_model_target && !live_list && !reflow_used) n->mask|=EX_SCROLL_EVENT;
            need("=");
            Action *a=find_action(name());
            if(!a || a->count!=2 || a->types[0]!=NUMBER || a->types[1]!=NUMBER || scroll_action)
                fail("expected one scroll handler");
            scroll_action=format("if(i==%d) act%td(x,y);",(int)(n-nodes),a-actions);
            continue;
        }
        if(eq(k,"reachstart") || eq(k,"reachend") || eq(k,"swipe")){
            need("=");
            int slot=eq(k,"reachstart")?3:eq(k,"reachend")?4:5;
            if(n->custom[slot]) fail("duplicate list listener");
            n->custom[slot]=handler(PRESS);
            n->mask|=EX_CHANGE<<slot;
            continue;
        }
        if(n->tag && eq(n->tag,"dialog") && (eq(k,"close") || eq(k,"cancel"))) {
            char **slot=eq(k,"close")?&n->on_close:&n->on_cancel;
            if(*slot)fail("duplicate dialog listener");
            need("=");
            *slot=handler(PRESS);
            continue;
        }
        if (n->tag && ((eq(n->tag,"image") && (eq(k,"load") || eq(k,"error"))) ||
                       ((meter_used || terminal_surface) && eq(n->tag,"canvas") && eq(k,"error")))) {
            int error=eq(k,"error");
            need("=");
            Action *a=find_action(name());
            if(!a || a->count!=error || (error && a->types[0]!=STRING) || n->custom[8+error])
                fail("incorrect image listener");
            n->custom[8+error]=format("act%td(%s);",a-actions,error?"data":"");
            n->mask |= error?EX_IMAGE_ERROR:EX_IMAGE_LOAD;
            continue;
        }
        if(eq(k,"hover")){
            need("=");
            if(n->custom[6]) fail("duplicate hover listener");
            n->custom[6]=handler(HOVER_INPUT);
            n->mask|=EX_HOVER;
            continue;
        }
        if(eq(k,"contextmenu")){
            need("=");
            if(n->custom[2]) fail("duplicate contextmenu listener");
            if (web_target && pointer_event_type) {
                n->custom[2]=handler(POINTER_INPUT);
                pointer_events=presentation=true;
            } else n->custom[2]=handler(PRESS);
            n->mask|=EX_CONTEXTMENU;
            continue;
        }
        if (web_target && eq(k,"navigationSplit")) {
            need("=");
            if (!router || split_width || n->parent!=0 || !nodes[0].nav_key)
                fail("expected a single split pane in a keyed root");
            space();
            if (screen_route && screen_route->width) {
                screen_route->pane_node=(int)(n-nodes);
                if (digit(*p)) split_width=integer();
                else {
                    split_width=screen_route->width;
                    put_style(n,"navigationSplit",as(atom(),STRING));
                }
            } else split_width=integer();
            if (split_width<=0) fail("expected a positive split width");
            split_index=(int)(n-nodes);
            continue;
        }
        if (eq(k,"delete")) {
            if (n->delete_call) fail("duplicate delete");
            need("=");
            n->delete_call=handler(PRESS);
            continue;
        }
        if (field_hint(n,k) || release_attr(n,k) || map_property(n,k) || media_attr(n,k) || pointer_attr(n,k) || style_attr(n,k)) continue;
        int key = 0;
        while (keys[key] && !eq(keys[key], k))
            ++key;
        if (!keys[key]) fail("unsupported attribute '%s'", k);
        if (n->seen & (1ull << key)) fail("duplicate attribute '%s'", k);
        n->seen |= 1ull << key;
        if (eq(k, "switch")) {
            toggle = true;
            continue;
        }
        if (eq(k,"multiple") || eq(k,"document")) {
            if (eq(k,"document") && (!n->tag || !eq(n->tag,"scroll")))
                fail("document requires a scroll");
            char *value=take("=") ? as(atom(),BOOL) : "1";
            put_style(n,k,format("(%s?\"true\":\"false\")",value));
            continue;
        }
        need("=");
        if (eq(k,"class")) {
            if(duo && take("(")) {
                char *first=as(expression(-1),BOOL);need("?");
                bool top=take("AddTopInset");
                if(!top)need("AddBottom");
                need(":");
                char *second=as(expression(-1),BOOL);need("?");
                need(top?"TakeTopInset":"TakeBottom");
                need(":");need("none");need(")");
                put_style(n,"-exact-additional-safe-area",format("(%s?\"%s\":%s?\"%s\":\"0\")",
                    first,top?"20px 0 0":"0 0 20px 0",second,top?"-20px 0 0":"0 0 -20px 0"));
            } else if (take("(")) {
                n->class_choice=class_branch();
                need(")");
            } else n->class_name=name();
        } else if (eq(k, "message")) {
            if (!n->tag || !(eq(n->tag,"exact-swatch") || ((meter_used || terminal_surface) && eq(n->tag,"canvas"))) || n->call) fail("expected a native message target");
            n->message = true;
            n->call = handler(INPUT);
        } else if (eq(k, "testId"))
            n->id = as(atom(), STRING);
        else if (eq(k, "font"))
            n->font = as(atom(), STRING);
        else if (eq(k, "color"))
            n->color = as(n->kind == EX_BUTTON ? look_expression(&n->paint_reads, false) : atom(), STRING);
        else if (eq(k, "font-variant-numeric")) {
            need("\"tabular-nums\"");
            n->tabular = true;
        } else if (eq(k, "id"))
            n->dom_id = as(atom(), STRING);
        else if (eq(k, "aria-controls"))
            n->controls = as(atom(), STRING);
        else if (eq(k, "aria-selected"))
            n->selected = as(atom(), BOOL);
        else if (eq(k, "navigationKey"))
            n->nav_key = as(atom(), STRING);
        else if (eq(k, "navigationBack")) {
            need("\"");
            char *id = name();
            need("\"");
            n->nav_back = format("\"%s\"", id);
            Action *a = find_action(id);
            if (a && !a->count) back_call = format("act%td();", a - actions);
        } else if (eq(k, "navigate")) {
            if (!router || navigate_call) fail("expected a single root navigation action");
            navigate_call = handler(INPUT);
        } else if (eq(k, "position")) {
            if (take("\"relative\"")) n->relative = true;
            else if (take("\"absolute\"")) n->absolute = true;
            else {
                if (n->style_count==64)fail("too many styles");
                int j=n->style_count++;
                n->styles[j].key=k;
                n->styles[j].value=as(layout_atom(n,k),STRING);
            }
        } else if (eq(k, "inset")) {
            if (length()) fail("only inset=0 is supported");
            n->inset = true;
        } else if (eq(k, "display")) {
            if (take("\"block\"")) put_style(n, k, "\"block\"");
            else if (take("\"grid\"")) put_style(n, k, "\"grid\"");
            else if (take("\"flex\"")) put_style(n, k, "\"flex\"");
            else {
                char *display = as(layout_atom(n,k), STRING);
                if (web_target) direct_style_slot(k,display);
                // Hidden shortcut targets remain mounted while CSS hides
                // the toolbar. Conditional branches still gate dispatch.
                if (!web_target || !json_count(json_member(json_member(manifest,"web_shortcuts"),"when_hidden")))
                    n->visible = format("(%s&&!equal(%s,\"none\"))", n->visible, display);
                put_style(n, k, display);
            }
        }
        else if (eq(k, "font-size"))
            dimension(n,2,&n->font_size);
        else if (eq(k, "margin-top")) {
            if (take("\"auto\"")) {
                if(n->style_count==64)fail("too many styles");
                n->styles[n->style_count].key=k;
                n->styles[n->style_count++].value="\"auto\"";
            } else if (*p=='-' || *p=='(' || (web_target && *p=='"')) {
                Expr value=length_atom(n,k);
                put_style(n,k,value.type==NUMBER?style_number(value.code,true):as(value,STRING));
            } else n->margin_top = length();
        }
        else if (eq(k, "min-width") || eq(k, "min-height")) {
            space();
            if (*p=='"') {
                if (n->style_count==64) fail("too many styles");
                n->styles[n->style_count].key=k;
                char *value=string();
                check_length_name(value);
                n->styles[n->style_count++].value=value;
                continue;
            }
            if (*p=='(') {
                if (n->style_count==64)fail("too many styles");
                n->styles[n->style_count].key=k;
                n->styles[n->style_count++].value=concat(format("decimal(%s,%s)",buffer(),as(atom(),NUMBER)),"\"px\"");
                continue;
            }
            int px=length();
            if(px) {
                if(n->style_count==64) fail("too many attributes");
                int j=n->style_count++;
                n->styles[j].key=k;
                n->styles[j].value=format("\"%dpx\"",px);
                continue;
            }
            n->min_zero |= eq(k, "min-width") ? 1 : 2;
        } else if (eq(k, "height")) {
            if (take("\"100%\""))
                n->full_height = 1;
            else
                dimension(n,1,&n->height);
        } else if (eq(k, "appearance")) {
            if(n->kind==EX_BUTTON && take("\"auto\"")) {
                if (web_target) put_style(n,k,"\"auto\"");
                continue;
            }
            if(shop_app || n->kind==EX_BUTTON) {
                need("\"none\"");
                if(n->style_count==64) fail("too many styles");
                int j=n->style_count++;
                n->styles[j].key=k;
                n->styles[j].value="\"none\"";
                continue;
            }
            if (n->kind==EX_INPUT) {
                if (n->style_count==64) fail("too many style keys");
                int j=n->style_count++;
                n->styles[j].key=k;
                n->styles[j].value="\"none\"";
            } else {
                if (!n->tag || !eq(n->tag,"list")) fail("unsupported appearance");
                n->list_rows = false;
            }
            need("\"none\"");
        } else if (eq(k, "width")) {
            if (take("\"100%\""))
                n->full_width = 1;
            else
                dimension(n,0,&n->width);
        } else if (eq(k, "padding-top")) {
            dimension(n,5,&n->top);
            ++n->top;
        }
        else if (eq(k, "buttonStyle")) {
            if (take("\"filled\""))
                n->button_style = "\"filled\"";
            else if (take("\"tinted\""))
                n->button_style = "\"tinted\"";
            else if (take("\"plain\""))
                n->button_style = "\"plain\"";
            else {
                need("\"bordered\"");
                n->button_style = "\"bordered\"";
            }
        } else if (eq(k, "gap"))
            dimension(n,4,&n->gap);
        else if (eq(k, "padding")) {
            space();
            if (*p=='"' && digit(p[1])) insets(n);
            else dimension(n,3,&n->padding);
        }
        else if (eq(k, "flex")) {
            if (*p=='"') {
                if (n->style_count>=64) fail("too many styles");
                int j=n->style_count++;
                n->styles[j].key="flex";
                n->styles[j].value=string();
                n->flex=1;
            } else if(*p=='(' || (digit(*p) && p[strspn(p,"0123456789")]=='.')){
                if (n->style_count>=64)fail("too many styles");
                int j=n->style_count++;
                n->styles[j].key="flex";
                n->styles[j].value=format("decimal(%s,%s)",buffer(),as(atom(),NUMBER));
                n->flex=1;
            } else n->flex = length();
        }
        else if (eq(k, "aria-label"))
            n->label = as(atom(), STRING);
        else if (eq(k, "placeholder"))
            n->placeholder = as(atom(), STRING);
        else if (eq(k, "disabled"))
            n->disabled = as(look_expression(&n->disabled_reads, true), BOOL);
        else if (eq(k, "checked"))
            n->checked = as(expression(0), BOOL);
        else if (eq(k, "aria-checked"))
            n->aria_checked = as(atom(), BOOL);
        else if (eq(k, "aria-pressed")) {
            Expr x=atom();
            n->pressed = x.type==STRING ? format("(equal(%s,\"mixed\")?2:equal(%s,\"true\"))",x.code,x.code)
                                        : format("!!(%s)",as(x,BOOL));
        }
        else if (eq(k, "name"))
            n->name = string();
        else if (eq(k, "value")) {
            if(n->tag && (eq(n->tag,"progress") || eq(n->tag,"range"))) {
                if(n->style_count==64) fail("too many attributes");
                int j=n->style_count++;
                n->styles[j].key=k;
                Expr v=atom();
                n->styles[j].value=v.type==STRING ? v.code : format("decimal(%s,%s)",buffer(),as(v,NUMBER));
                continue;
            }
            if (n->radio) {
                n->option = as(atom(), STRING);
                continue;
            }
            if (n->tag && eq(n->tag, "option")) {
                space();
                collect_video_literal();
                if (!strncmp(p,"\"https://",9)) has_remote=true;
                n->option = choice_value(n,atom());
                continue;
            }
            if (n->kind != EX_INPUT && !(n->tag && eq(n->tag,"select"))) fail("expected input or select");
            Expr value=look_expression(&n->value_reads,false);
            n->text=n->kind==EX_INPUT ? as(value,STRING) : choice_value(n,value);
        } else if (eq(k, "type")) {
            if (n->kind != EX_INPUT) fail("type requires input");
            space();
            if (alpha(*p)) {
                put_style(n, k, as(atom(), STRING));
                continue;
            }
            if (take("(")) {
                if (n->style_count==64) fail("too many styles");
                int j=n->style_count++;
                n->styles[j].key=k;
                n->styles[j].value=input_type_expression();
                need(")");
                continue;
            }
            static const char *types[]={"text","search","checkbox","radio","range","email","number","password","date","time","datetime-local","file",NULL};
            int t=0;
            while(types[t] && !take(format("\"%s\"",types[t]))) ++t;
            if(!types[t]) fail("unsupported input type");
            if(n->style_count==64) fail("too many attributes");
            int j=n->style_count++;
            n->styles[j].key=k;
            n->styles[j].value=format("\"%s\"",types[t]);
            if(t==1) n->tag="search";
            else if(t==2 || t==3) {n->kind=EX_TOGGLE;n->radio=t==3;}
            else if(t==4) n->tag="range";
        } else if (eq(k, "role")) {
            if(duo && take("\"button\""))n->role="\"button\"";
            else if(duo && take("\"toolbar\""))n->role="\"toolbar\"";
            else if((n->kind==EX_TEXT || (n->tag && eq(n->tag,"image"))) && take("\"status\"")) n->role="\"status\"";
            else if(n->kind==EX_TOGGLE && take("\"switch\"")) { toggle=true;n->role="\"switch\""; }
            else if(n->kind==EX_COLUMN && (*p=='(' || !strncmp(p,"\"menu\"",6) || !strncmp(p,"\"alertdialog\"",13))) n->role=as(atom(),STRING);
            else if (take("\"alert\"")) n->role="\"alert\"";
            else if (n->tag && eq(n->tag,"link") && take("\"link\"")) n->role="\"link\"";
            else if (take("\"group\"")) n->role="\"group\"";
            else if (take("\"img\"")) n->role="\"img\"";
            else if (take("\"slider\"")) n->role="\"slider\"";
            else if (n->kind == EX_ROW && take("\"tablist\"")) {
                n->role = "\"tablist\"";
                // ProductRoute declares chrome tab-bar = false, including error and loading states.
                if(shop_app)n->visible=format("(%s&&!equal(nav_top(%s)->name,\"product\"))",n->visible,active_stack);
            }
            else if (n->kind == EX_COLUMN && take("\"tabpanel\"")) {
                n->role = "\"tabpanel\"";
                if (tab_context >= 0)
                    n->visible = format("(%s&&model.nav.selected==%d)", n->visible, tab_context);
            } else if (n->kind == EX_BUTTON && take("\"tab\""))
                n->role = "\"tab\"";
            else if (n->kind == EX_ROW && take("\"radiogroup\""))
                n->role = "\"radiogroup\"";
            else if (n->kind == EX_BUTTON && take("\"switch\"")) n->role="\"switch\"";
            else if (n->kind == EX_BUTTON && take("\"radio\""))
                n->role = "\"radio\"";
            else if (take("\"heading\"")) heading = true;
            else n->role=as(atom(),STRING);
        } else if (eq(k, "aria-level")) {
            n->heading = integer();
            if (n->heading < 1 || n->heading > 6) fail("heading level must be 1 to 6");
        } else input_listener(n,k);
    }
    n->is_heading = heading;
    n->toggle = toggle;
}
typedef struct { const char *owner; char *key; bool flag; Node defaults; } StyleClass;
static StyleClass classes[128];
static int class_count;
static StyleClass *style_class(LocalName ref) {
    for (int i = 0; i < class_count; ++i)
        if (classes[i].owner == ref.owner && eq(classes[i].key, ref.name)) return &classes[i];
    return NULL;
}
// Use the same viewport sample as exactViewport(). A style can be the
// document's only observer, even inside a keyed row. Resolve the override
// against the previously declared (or inherited) value, preserving units.
static void reduced_motion_styles(Node *base,int level) {
    need("env"); need("."); need("reducedMotion");
    int child=block(level);
    Node reduced={0};
    while (indent==child) {
        char *key=take("-") ? format("-%s",name()) : name();
        if (!eq(key,"transition") && !eq(key,"animation") && !eq(key,"-exact-layout-transition") &&
            !eq(key,"-exact-exit-animation") && !eq(key,"scale") && !eq(key,"translate") &&
            !eq(key,"rotate") && !eq(key,"opacity")) fail("unsupported reduced-motion property '%s'",key);
        if (!style_attr(&reduced,key)) fail("unsupported reduced-motion property '%s'",key);
        if (end()) next();
    }
    viewport_used=true;
    base->paint_transition |= reduced.paint_transition;
    for (int j=0;j<reduced.style_count;++j) {
        char *key=reduced.styles[j].key;
        int k=0;
        while (k<base->style_count && !eq(base->styles[k].key,key)) ++k;
        if (k==base->style_count) put_style(base,key,"\"\"");
        base->styles[k].value=format("(model.viewport.reduced?%s:%s)",
                                    reduced.styles[j].value,base->styles[k].value);
    }
}
static bool hover_styles;
static void style_decl(void) {
    if (class_count==128) fail("too many style classes");
    char *id=name();
    check_local(id);
    if (style_class((LocalName){path, id})) fail("duplicate style class");
    StyleClass *entry=&classes[class_count++];
    entry->owner = path;
    entry->key=id;
    Node *d=&entry->defaults;
    int saved=bound;
    if (take("=")) {
        StyleClass *parent = style_class(resolve_local(name()));
        if (!parent || parent == entry || parent->flag) fail("expected a base style");
        *d = parent->defaults;
        need("with");
    } else if (take("(")) {
        char *param=name();
        need(":");need("bool");need(")");
        bind(param,(Expr){BOOL,"class_flag"},false);
        entry->flag=true;
    }
    int level=block(0);
    while (indent==level) {
        if (web_target && take(":hover")) {
            hover_styles=true;
            int child=block(level);
            while (indent==child) {
                char *key=name();
                if (!eq(key,"background-color") && !eq(key,"border-color") && !eq(key,"color"))
                    fail("unsupported hover paint '%s'",key);
                key=format("hover-%s",key);
                if (style_value(d,key)) fail("duplicate hover paint");
                need("=");
                put_style(d,key,string());
                next();
            }
            continue;
        }
        if (web_target && take(":disabled")) {
            disabled_style(d);
            continue;
        }
        if (web_target && take("when")) {
            reduced_motion_styles(d,level);
            continue;
        }
        if(shop_app && take("when env.reducedMotion")) {
            block(level);need("transition");need("=");need("\"none\"");next();continue;
        }
        if(take("::")){
            char *target=name();
            if(!eq(target,"view-transition-new") && !eq(target,"view-transition-old"))fail("unknown style pseudo element");
            block(level);need("animation");need("=");
            if(d->style_count==64)fail("too many styles");
            int j=d->style_count++;
            d->styles[j].key=target;d->styles[j].value=string();
            next();continue;
        }
        char *key=take("-")?format("-%s",name()):name();
        remember_edge(d,key);
        if (web_target) remember_alert_layout(d,key);
        if(duo && eq(key,"inset")){need("=");need("0");d->inset=true;}
        else if (duo && (eq(key,"position") || eq(key,"font") || eq(key,"padding-top"))) {
            need("=");space();
            if(eq(key,"position")) {need("\"absolute\"");d->absolute=true;}
            else if(eq(key,"font"))d->font=string();
            else if (*p=='"')put_style(d,key,string());
            else d->top=length()+1;
        } else if (eq(key,"appearance") || eq(key,"display")) {
            if (d->style_count==64)fail("too many class properties");
            need("=");
            int j=d->style_count++;
            d->styles[j].key=key;d->styles[j].value=string();
        } else if (eq(key,"color")) {
            need("=");
            d->color=as(atom(),STRING);
        } else if (eq(key,"gap")) {
            need("=");d->gap=length();
        } else if (eq(key,"padding")) {
            need("=");
            d->padding=length();
        } else if(eq(key,"padding-top") || eq(key,"font-size")){
            need("=");int px=length();
            if(eq(key,"padding-top"))d->top=px+1;else d->font_size=px;
        } else if (eq(key,"width") || eq(key,"height")) {
            need("=");
            if(take("\"100%\"")) {
                if (d->style_count==64)fail("too many styles");
                d->styles[d->style_count].key=key;
                d->styles[d->style_count++].value="\"100%\"";
                if (end()) next();
                continue;
            }
            int pixels=length();
            if (eq(key,"width")) d->width=pixels;
            else d->height=pixels;
        } else if (web_target && eq(key,"margin-top")) {
            need("=");
            Expr value=atom();
            put_style(d,key,value.type==NUMBER?style_number(value.code,true):as(value,STRING));
        } else if (!style_attr(d,key)) fail("unsupported class property '%s'",key);
        if (end()) next();
    }
    bound=saved;
}
static char *specialize_style(char *value,char *flag) {
    if(!flag || !value) return value;
    char *out="", *from=value, *at;
    while((at=strstr(from,"class_flag"))!=NULL) {
        out=format("%s%.*s(%s)",out,(int)(at-from),from,flag);
        from=at+10;
    }
    return format("%s%s",out,from);
}
static char *style_value(const Node *n,const char *key) {
    for (int i=n->style_count-1;i>=0;--i)
        if (eq(n->styles[i].key,key)) return n->styles[i].value;
    return NULL;
}
// Preserve a literal shared by both classes. List admission is decided
// before the first render, not from the currently active branch.
static void choose_class(Node *out,int index) {
    ClassBranch branch=class_branches[index];
    if (branch.key) {
        if (eq(branch.key,"none")) { *out=(Node){0}; return; }
        StyleClass *style=style_class(resolve_local(branch.key));
        if (!style || style->flag) fail("expected a plain class '%s'",branch.key);
        *out=style->defaults;
        return;
    }
    choose_class(out,branch.yes);
    Node other;
    choose_class(&other,branch.no);
    const Node *b=&other;
    out->box_edges |= b->box_edges;
    out->lays_out_children |= b->lays_out_children;
    out->places_itself |= b->places_itself;
    out->paint_transition |= b->paint_transition;
    out->paired_shadow |= b->paired_shadow;
    // A property present on only one side of a conditional class
    // reverts to the default when that side is inactive.
    int *yes[]={&out->width,&out->height,&out->font_size,&out->padding,&out->gap,&out->top};
    int no[]={b->width,b->height,b->font_size,b->padding,b->gap,b->top};
    for (int i=0;i<6;++i) {
        if (!out->dimensions[i] && !b->dimensions[i] && *yes[i]==no[i]) continue;
        int y=*yes[i], n=no[i];
        char *a=out->dimensions[i], *z=b->dimensions[i];
        if (i==5) {
            a=a?a:y?format("%d",y-1):out->dimensions[3]?out->dimensions[3]:format("%d",out->padding);
            z=z?z:n?format("%d",n-1):b->dimensions[3]?b->dimensions[3]:format("%d",b->padding);
        }
        out->dimensions[i]=format("(%s?%s:%s)",branch.condition,a?a:format("%d",y),z?z:format("%d",n));
        *yes[i]=0;
    }
    if (out->color || b->color)
        out->color=format("(%s?%s:%s)",branch.condition,out->color?out->color:"\"\"",b->color?b->color:"\"\"");
    for (int i=0;i<b->style_count;++i)
        if (!style_value(out,b->styles[i].key)) put_style(out,b->styles[i].key,"\"\"");
    for (int i=0;i<out->style_count;++i) {
        char *yes=out->styles[i].value, *no=style_value(b,out->styles[i].key);
        if (!no || !eq(yes,no))
            out->styles[i].value=format("(%s?%s:%s)",branch.condition,yes,no?no:"\"\"");
    }
}
static void apply_class(Node *n) {
    if (!n->class_name && !n->class_choice) return;
    const Node *base;
    Node choice;
    if (n->class_choice) {
        choose_class(&choice,n->class_choice);
        base=&choice;
    } else {
        StyleClass *style = style_class(resolve_local(n->class_name));
        if (!style) fail("unknown style class '%s'", n->class_name);
        if (style->flag != (n->class_arg != NULL)) fail("wrong style argument count");
        base=&style->defaults;
    }
    if(duo) {
        if(!n->font)n->font=base->font;
        n->absolute|=base->absolute;
        n->inset|=base->inset;
        n->offsets|=base->offsets;
    }
    n->box_edges |= base->box_edges;
    n->lays_out_children |= base->lays_out_children;
    n->places_itself |= base->places_itself;
    int fixed[]={n->width || n->full_width,n->height || n->full_height,n->font_size,n->padding,n->gap,n->top};
    static const char *keys[]={"width","height","font-size","padding","gap","padding-top"};
    for(int d=0;d<6;d++)
        if (!fixed[d] && !n->dimensions[d] && !style_value(n,keys[d])) n->dimensions[d]=base->dimensions[d];
    if(!n->top)n->top=base->top;
    bool paints_flag = !n->color && base->color && strstr(base->color,"class_flag");
    if(!n->color)n->color=specialize_style(base->color,n->class_arg);
    if(!n->gap && !n->dimensions[4]) n->gap=base->gap;
    if(!n->padding && !n->dimensions[3])n->padding=base->padding;
    if(!n->font_size)n->font_size=base->font_size;
    if (!n->width && !n->full_width && !n->dimensions[0]) n->width=base->width;
    if (!n->height && !n->full_height && !n->dimensions[1]) n->height=base->height;
    // A class shorthand is a default for both authored longhands.
    int logical_defaults=0;
    for (int j=0;j<base->style_count;++j) {
        bool overridden=false;
        for (int k=0;k<n->style_count;++k)
            if (eq(base->styles[j].key,n->styles[k].key)) overridden=true;
        if (!overridden) {
            if (n->style_count==64) fail("too many class properties");
            int k=n->style_count++;
            if (box_axis(base->styles[j].key)) {
                int start=logical_defaults++;
                memmove(n->styles+start+1,n->styles+start,(k-start)*sizeof n->styles[0]);
                k=start;
            }
            n->styles[k].key=base->styles[j].key;
            if (eq(n->styles[k].key,"transition")) n->paint_transition=base->paint_transition;
            if (eq(n->styles[k].key,"box-shadow")) n->paired_shadow=base->paired_shadow;
            if (paint_key(base->styles[j].key) && strstr(base->styles[j].value,"class_flag")) paints_flag = true;
            n->styles[k].value=specialize_style(base->styles[j].value,n->class_arg);
        }
    }
    if (!paints_flag) n->class_reads = 0;
}
static void disabled_look(Node *n) {
    if (!tracks_disabled_look() || n->kind != EX_BUTTON || !n->disabled_reads) return;
    if (style_value(n, "opacity") || (!web_target && style_value(n, "disabled-opacity"))) return;
    // Override default dimming in the browser's CSS or GTK's disabled state.
    if (paints_disabled(n->paint_reads, n->disabled_reads) || paints_disabled(n->class_reads, n->disabled_reads))
        put_style(n, web_target ? "opacity" : "disabled-opacity", "\"1\"");
}
static void check_attrs(Node *n) {
    apply_class(n);
    check_writing_suggestions(n);
    if (n->pan_event) check_pan_release(n,style_value(n,"gesture"));
    check_box_edges(n);
    if (web_target) check_link_atoms(n);
    // LLP 1104 D2. The native button draws its own face. A shadow
    // or filter, even on just one branch, requires a custom button.
    if (web_target && n->kind==EX_BUTTON) {
        const char *appearance=style_value(n,"appearance");
        bool custom=n->paint_transition;
        for (int i=0;i<n->style_count;++i) {
            const char *key=n->styles[i].key;
            if (eq(key,"box-shadow") || eq(key,"filter")) {
                char value[CAP];
                if (appearance && (eq(appearance,"\"auto\"") || (decoded_bytes(appearance,value) && eq(value,"auto"))))
                    fail("lower-button-style-attr: a native button draws its own '%s'",key);
                if (n->button_style) fail("lower-button-style: a custom button cannot use buttonStyle");
                custom=true;
            }
            if (eq(key,"background") || eq(key,"background-color") || eq(key,"background-image") ||
                eq(key,"border") || (!strncmp(key,"border-",7) && !eq(key,"border-radius")))
                custom=true;
        }
        if (custom && !appearance) put_style(n,"appearance","\"none\"");
    }
    disabled_look(n);
    bool heading = n->is_heading, toggle = n->toggle;
    if (!duo && n->inset && !n->absolute) fail("inset requires absolute position");
    if (n->heading && !heading) {
        if (web_target) put_style(n,"aria-level",format("\"%d\"",n->heading));
        n->heading=0;
    }
    if (heading && n->kind != EX_TEXT) fail("expected text heading");
    if (heading && !n->heading) n->heading = 2;
    if ((n->checked || toggle) && n->kind != EX_TOGGLE) fail("expected checkbox");
    if (n->radio && !n->option) n->option = "\"on\"";
    if (toggle && n->radio) fail("radio cannot be a switch");
    if (toggle && !n->role) n->role="\"switch\"";
    if (web_target && n->selected && n->role && !eq(n->role,"\"tab\""))
        put_style(n,"aria-selected",format("(%s?\"true\":\"false\")",n->selected));
    if (style_value(n,"multiple")) {
        const char *type=style_value(n,"type");
        if (n->kind!=EX_INPUT || !type || (!eq(type,"\"file\"") && !eq(type,"\"email\"")))
            fail("multiple requires a file or email input");
    }
    if (n->name && !n->radio) fail("name requires a radio input");
    if (n->pressed && n->kind != EX_BUTTON) fail("aria-pressed requires a button");
    char role[CAP];
    bool checkbox=web_target && n->aria_checked && decoded_bytes(n->role,role) && eq(role,"checkbox");
    if (n->aria_checked) {
        if (!checkbox && (n->kind != EX_BUTTON || !n->role)) fail("aria-checked requires a radio button");
        n->checked = n->aria_checked;
    }
    if (n->tag && eq(n->tag, "iframe")) {
        if (!n->frame_source || !n->frame_sandbox || !n->loaded || !n->call) fail("incomplete bundled frame");
        n->call = format("if(equal(value,\"deck-ready\")){%s}%s", n->loaded, n->call);
    }
    if (shop_app && n->tag && eq(n->tag,"item-entry"))return;
    if (duo && n->tag && !strncmp(n->tag,"guide-",6))return;
    if ((n->placeholder || (n->kind == EX_TOGGLE && n->text)) && n->kind != EX_INPUT)
        fail("expected text input");
    bool text_input=web_target && n->kind==EX_TEXT && n->event==INPUT;
    if (n->call && !text_input && !n->message && !(n->tag && eq(n->tag,"select") && n->event==INPUT) && !((n->svg || (checkbox && n->kind==EX_TEXT) || n->kind==EX_COLUMN || n->kind==EX_ROW || (n->tag && eq(n->tag,"link"))) && n->event==PRESS) && n->kind != (n->event == PRESS ? EX_BUTTON : n->event == INPUT ? EX_INPUT : EX_TOGGLE))
        fail("event does not match control");
    n->toggle = toggle;
    if (n->tag && eq(n->tag,"details")) {
        if (!!style_value(n,"open") != !!n->control_event[4]) fail("details needs open and toggle together");
        if (style_value(n,"aria-expanded")) fail("details determines aria-expanded");
    } else if (n->control_event[4] && !style_value(n,"popover")) fail("toggle expects a popover or details");
    if (n->tag && eq(n->tag,"summary") && (n->parent<0 || nodes+n->parent+1!=n ||
        !nodes[n->parent].tag || !eq(nodes[n->parent].tag,"details")))
        fail("summary must come first in details");
    if (n->button_style && n->kind != EX_BUTTON) fail("buttonStyle requires button");
    if (n->start && n->kind != EX_ROW && n->kind != EX_COLUMN && n->kind!=EX_BUTTON) fail("align-items requires a stack");
    if (n->kind == EX_TOGGLE && !n->checked) n->checked = "0";
    if (n->gap && n->kind != EX_ROW && n->kind != EX_COLUMN && n->kind!=EX_BUTTON)
        fail("padding and gap require a container");
}
// Keyboard shortcuts and menu placement leave the native frame intact.
static bool styled_caption(const Node *n) {
    if (!web_target || n->icon || n->class_name || n->class_choice || n->button_style) return true;
    for (int i=0;i<n->style_count;++i) {
        const char *key=n->styles[i].key;
        if (!eq(key,"aria-keyshortcuts") && !eq(key,"-exact-menu")) return true;
    }
    return false;
}
static void check_disclosure(int i) {
    if (i+1>=count || !nodes[i+1].tag || !eq(nodes[i+1].tag,"summary"))
        fail("details must start with a summary");
}
typedef struct {
    char *p, *cursor;
    int line, indent;
    const char *path;
    char *limit;
} Position;
