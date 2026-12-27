// View tree expansion and control attributes for contract.c.
typedef struct {
    int parent, kind, padding, gap, flex, heading, event, start, width, toggle, commit, full_width, top;
    char *button_style, *label_id, *role, *name, *icon, *pressed, *aria_checked;
    bool radio;
    int height, full_height, font_size, margin_top, min_zero;
    char *tag, *dom_id, *option;
    char *layer, *nav_key, *nav_back, *controls, *selected;
    bool absolute, relative, inset;
    bool rich, tabular, list_rows;
    char *font, *color;
    int padding_x, asset, state_first, state_end;
    char *class_name,*class_arg;
    struct { char *key, *value; } styles[64];
    int style_count;
    bool is_heading, message, svg, svg_child, offsets;
    int mask;
    char *custom[13],*limit_check;
    char *on_close,*on_cancel;
    char *row_key, *release, *drop;
    int release_mask;
    char *gesture, *dimensions[6], *submit, *media[7];
    unsigned long long seen;
    char *text, *label, *placeholder, *id, *disabled, *checked, *visible, *call;
} Node;
static Node nodes[MAX_NODES];
static bool presentation;
// Noninteractive record rows share generated instructions. Give each row
// independent node storage, scratch buffers and styles.
typedef struct { int first, size, rows, buffers; } Repeat;
static Repeat repeats[MAX_NODES];
static bool in_repeat;
typedef struct { char *sequence; int end, period, slot; } Template;
static Template templates[MAX_NODES];
static int template_count;
static int count;
static int length(void) {
    bool quoted = take("\"");
    int n = integer();
    if (quoted) need("px\"");
    if (n > 4096) fail("layout value exceeds 4096");
    return n;
}
static void insets(Node *n) {
    if (!take("\"")) { n->padding = length(); return; }
    n->padding = integer();
    if (n->padding) need("px"); else take("px");
    if (!take("\"")) {
        n->padding_x = integer();
        if (n->padding_x > 4096) fail("oversized padding");
        if (n->padding_x) need("px"); else take("px");
        ++n->padding_x;
        if(!take("\"")) {
            if(n->style_count==64) fail("too many properties");
            int j=n->style_count++;
            n->styles[j].key="padding-bottom";
            n->styles[j].value=format("\"%dpx\"",length());
            take("px");need("\"");
        }
    }
    if (n->padding > 4096 || n->padding_x > 4097) fail("oversized padding");
}
#include "compile-component-events.h"
#include "compile-device.h"
#include "compile-releases.h"
#include "compile-video.h"
#include "compile-svg.h"
static bool style_attr(Node *n, char *key) {
    static const char *names[] = {
        "-exact-tint-color","direction","text-decoration","listStyle","z-index","aria-busy","aria-keyshortcuts","text-wrap","inputmode","autocapitalize","pointer-events","scroll-snap-align","scroll-snap-type",
        "text-overflow","text-decoration-line","bitmap-width","bitmap-height",
        "navigationSource","sharedElement","-exact-layout-transition","portal","flex-basis","flex-grow",
        "-exact-safe-area-ignore","navigationScroll","viewport-fit","navigationBar","line-clamp","border-top-style","step",
        "overscroll-behavior","keyboardDismissMode","scrollFollowEnd","swipe-follow","retainFocus","align-self",
        "max-width","max-height","scroll-start","reach-margin",
        "row-gap","column-gap","grid-template-columns","contextPopover","popover","popovertarget",
        "popovertargetaction","destructive","-exact-press-haptic","href","autocomplete","maxlength",
        "enterkeyhint","rows","min","max",
        "readonly", "aria-invalid", "aria-live", "color-scheme", "box-sizing", "-exact-mode", "background-color", "background-image", "border-style",
        "border-color", "box-shadow", "filter", "transition", "viewBox", "fill", "stroke", "hatch", "flex-wrap",
        "command", "commandfor", "navigationPresentation", "orientationlock", "wakelock",
        "font-family", "font-weight", "flex-shrink", "justify-content", "align-items", "white-space",
        "font-style", "wrap-flow", "shape-outside", "text-align", "estimated-item-width", "scrollbar-width", "scrollTop", "scrollLeft",
        "border-bottom-style", "overflow", "overflow-x", "overflow-y", "virtualized", "estimated-item-height",
        "points", "stroke-width", "stroke-linejoin", "stroke-linecap", "pathLength", "stroke-dasharray",
        "animation", "opacity", "object-fit", "transform-origin", "align-content", "clip-path",
        "gesture", "reorderFor", "reorderGroup", "corner-shape", "touch-action", "aria-hidden", "aria-valuetext", "font-stretch", "line-height",
        "font-variation-settings", "tabindex", "border", "translate", "scale",
        "accent-color", "interactive-widget","controls","autoplay","muted","loop","playsinline","preload",
        "paused","currentTime","flex-direction",NULL
    };
    bool edge=eq(key,"left") || eq(key,"top") || eq(key,"right") || eq(key,"bottom");
    if (edge) n->offsets=true;
    bool length_value = eq(key,"scroll-margin-left") || eq(key,"scroll-padding-left") ||
                        eq(key,"scroll-padding-right") || eq(key,"margin") || eq(key,"margin-bottom") || eq(key,"border-top-width") || edge || eq(key,"row-gap") || eq(key,"column-gap") || eq(key,"shape-margin") || eq(key,"letter-spacing") || eq(key, "border-radius") || eq(key, "border-width") ||
                        eq(key,"padding-left") || eq(key,"padding-right") || eq(key,"padding-bottom") ||
                        eq(key,"border-bottom-width") || (eq(key,"margin-left") || eq(key,"margin-right"));
    bool geometry = n->svg && svg_attribute(key) && (n->svg_child || (!eq(key,"width") && !eq(key,"height")));
    int k = 0;
    while (names[k] && !eq(names[k], key)) ++k;
    if (!length_value && !geometry && !names[k]) return false;
    if (eq(key,"command") || eq(key,"commandfor") || eq(key,"orientationlock") ||
        eq(key,"wakelock") || eq(key,"navigationPresentation")) presentation = true;
    for (int j = 0; j < n->style_count; ++j)
        if (eq(n->styles[j].key, key)) fail("duplicate property '%s'", key);
    if (n->style_count == 64) fail("too many view properties");
    need("=");
    int j = n->style_count++;
    n->styles[j].key = key;
    if (length_value) {
        Expr x=atom();
        if (x.type==STRING) n->styles[j].value=x.code;
        else if (x.type==NUMBER) {
            if (digit(*x.code)) n->styles[j].value=format("\"%spx\"",x.code);
            else n->styles[j].value=concat(format("decimal(%s,%s)",buffer(),x.code),"\"px\"");
        } else fail("expected a length");
    }
    else if (eq(key,"align-items") && take("\"flex-start\"")) {
        n->start=1;
        n->styles[j].value="\"flex-start\"";
    } else {
        Expr x=atom();
        if (x.type==STRING) n->styles[j].value=x.code;
        else if (x.type==NUMBER) {
            if (digit(*x.code)) n->styles[j].value=format("\"%s\"",x.code);
            else n->styles[j].value=format("decimal(%s,%s)",buffer(),x.code);
        } else if (x.type==BOOL) n->styles[j].value=format("(%s?\"true\":\"false\")",x.code);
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
    if ((*p=='"' && digit(p[1]) && *unit!='%') || digit(*p)) { *target=length(); return; }
    static char *keys[]={"width","height","font-size","padding","gap","padding-top"};
    if(n->style_count==64) fail("too many dimensions");
    int j=n->style_count++;
    n->styles[j].key=keys[k];
    Expr value=atom();
    if (value.type==STRING) { n->styles[j].value=value.code; return; }
    n->dimensions[k]=as(value,NUMBER);
    n->styles[j].value=concat(format("decimal(%s,%s)",buffer(),n->dimensions[k]),"\"px\"");
}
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
                                 "color", "message", "class", NULL};
    static_assert(sizeof keys / sizeof keys[0] <= 65);
    while (!end()) {
        char *k = take("-") ? format("-%s", name()) : name();
        if (eq(k,"bind")) {
            need("=");
            Binding *state=lookup(name());
            if (!state || !state->writable || n->call) fail("expected a writable binding");
            Expr value=state->value;
            if (n->kind==EX_TOGGLE) {
                n->checked=as(value,BOOL);
                n->event=CHANGE;
                n->call=format("pending.%s=!%s;", value.code+6, value.code);
            } else if (n->kind==EX_INPUT || (n->tag && eq(n->tag,"select"))) {
                n->text=as(value,STRING);
                n->event=INPUT;
                n->call=format("copy_text(pending.%s,value);", value.code+6);
            } else fail("unsupported binding target");
            continue;
        }
        if (eq(k,"style")) {
            need("=");need("[");n->class_name=name();
            if (take("(")) {n->class_arg=as(expression(0),BOOL);need(")");}
            need("]");continue;
        }
        if (n->tag && ((eq(n->tag,"item-label") && eq(k,"code")) ||
                       (eq(n->tag,"badge-preview") && eq(k,"token")))) {
            if(n->style_count>=64)fail("too many props");
            need("=");
            int j=n->style_count++;
            n->styles[j].key=k;n->styles[j].value=as(atom(),STRING);
            continue;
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
            need("(");
            if (meter_used) {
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
        if((live_list || reflow_used) && eq(k,"scroll")){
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
                       (meter_used && eq(n->tag,"canvas") && eq(k,"error")))) {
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
            Action *a=find_action(name());
            if(!a || a->count!=1 || a->types[0]!=BOOL || n->custom[6]) fail("expected hover(bool)");
            n->custom[6]=format("act%td(equal(data,\"true\"));",a-actions);
            n->mask|=EX_HOVER;
            continue;
        }
        if(eq(k,"contextmenu")){
            need("=");
            if(n->custom[2]) fail("duplicate contextmenu listener");
            n->custom[2]=handler(PRESS);
            n->mask|=EX_CONTEXTMENU;
            continue;
        }
        if (release_attr(n,k) || map_property(n,k) || media_attr(n,k) || pointer_attr(n,k) || style_attr(n,k)) continue;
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
        need("=");
        if (eq(k,"class")) {
            n->class_name=name();
        } else if (eq(k, "message")) {
            if (!n->tag || !(eq(n->tag,"exact-swatch") || (meter_used && eq(n->tag,"canvas"))) || n->call) fail("expected a native message target");
            n->message = true;
            n->call = handler(INPUT);
        } else if (eq(k, "testId"))
            n->id = as(atom(), STRING);
        else if (eq(k, "font"))
            n->font = as(atom(), STRING);
        else if (eq(k, "color"))
            n->color = as(atom(), STRING);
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
                n->styles[j].value=as(atom(),STRING);
            }
        } else if (eq(k, "inset")) {
            if (length()) fail("only inset=0 is supported");
            n->inset = true;
        } else if (eq(k, "display")) {
            if(take("\"grid\"")) {
                if(n->style_count==64) fail("too many styles");
                int j=n->style_count++;
                n->styles[j].key=k;n->styles[j].value="\"grid\"";
            } else need("\"flex\"");
        }
        else if (eq(k, "font-size"))
            dimension(n,2,&n->font_size);
        else if (eq(k, "margin-top"))
            n->margin_top = length();
        else if (eq(k, "min-width") || eq(k, "min-height")) {
            space();
            if (*p=='"') {
                if (n->style_count==64) fail("too many styles");
                n->styles[n->style_count].key=k;
                n->styles[n->style_count++].value=string();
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
            if(n->kind==EX_BUTTON && take("\"auto\"")) continue;
            if(n->kind==EX_BUTTON) {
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
            if (*p=='"') insets(n);
            else dimension(n,3,&n->padding);
        }
        else if (eq(k, "flex")) {
            if(digit(*p) && p[strspn(p,"0123456789")]=='.'){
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
            n->disabled = as(expression(0), BOOL);
        else if (eq(k, "checked"))
            n->checked = as(atom(), BOOL);
        else if (eq(k, "aria-checked"))
            n->aria_checked = as(atom(), BOOL);
        else if (eq(k, "aria-pressed")) {
            Expr x=atom();
            n->pressed = x.type==STRING ? format("equal(%s,\"true\")",x.code) : as(x,BOOL);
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
            if (n->tag && eq(n->tag, "option")) {
                space();
                collect_video_literal();
                if (!strncmp(p,"\"https://",9)) has_remote=true;
                n->option = as(atom(), STRING);
                continue;
            }
            if (n->kind != EX_INPUT && !(n->tag && eq(n->tag,"select"))) fail("expected input or select");
            n->text = as(atom(), STRING);
        } else if (eq(k, "type")) {
            if (n->kind != EX_INPUT) fail("type requires input");
            if (take("(")) {
                if (n->style_count==64) fail("too many styles");
                int j=n->style_count++;
                n->styles[j].key=k;
                n->styles[j].value=as(expression(0),STRING);
                need(")");
                continue;
            }
            static const char *types[]={"text","search","checkbox","radio","range","email","number","password","date","time","datetime-local",NULL};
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
            if((n->kind==EX_TEXT || (n->tag && eq(n->tag,"image"))) && take("\"status\"")) n->role="\"status\"";
            else if(n->kind==EX_TOGGLE && take("\"switch\"")) { toggle=true;n->role="\"switch\""; }
            else if(n->kind==EX_COLUMN && (*p=='(' || !strncmp(p,"\"menu\"",6) || !strncmp(p,"\"alertdialog\"",13))) n->role=as(atom(),STRING);
            else if (take("\"alert\"")) n->role="\"alert\"";
            else if (take("\"group\"")) n->role="\"group\"";
            else if (take("\"img\"")) n->role="\"img\"";
            else if (take("\"slider\"")) n->role="\"slider\"";
            else if (n->kind == EX_ROW && take("\"tablist\""))
                n->role = "\"tablist\"";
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
            else {
                need("\"heading\"");
                heading = true;
            }
        } else if (eq(k, "aria-level")) {
            n->heading = integer();
            if (n->heading < 1 || n->heading > 6) fail("heading level must be 1 to 6");
        } else {
            if (n->call) fail("only one event per node");
            n->event = eq(k, "press") ? PRESS : eq(k, "input") ? INPUT : CHANGE;
            if (n->event==CHANGE && n->tag && eq(n->tag,"select")) n->event=INPUT;
            if (n->event == CHANGE && n->kind == EX_INPUT) {
                // A text change supplies a string. A checkbox supplies a bool.
                char *save = p;
                Action *a = find_action(name());
                p = save;
                if (a && a->count && a->types[a->count - 1] == STRING) {
                    n->commit = 1;
                    n->event = INPUT;
                }
            }
            bool range=n->tag && eq(n->tag,"range") && n->event==INPUT;
            n->call = handler(range?RANGE_INPUT:n->event);
        }
    }
    n->is_heading = heading;
    n->toggle = toggle;
}
typedef struct { char *key; bool flag; Node defaults; } StyleClass;
static StyleClass classes[128];
static int class_count;
static void style_decl(void) {
    if (class_count==128) fail("too many style classes");
    char *id=name();
    for (int j=0;j<class_count;++j)
        if (eq(classes[j].key,id)) fail("duplicate style class");
    StyleClass *entry=&classes[class_count++];
    entry->key=id;
    Node *d=&entry->defaults;
    int saved=bound;
    if (take("=")) {
        char *parent=name();
        int j=0;
        while(j<class_count-1 && !eq(parent,classes[j].key))++j;
        if(j==class_count-1 || classes[j].flag) fail("expected a base style");
        *d=classes[j].defaults;
        need("with");
    } else if (take("(")) {
        char *param=name();
        need(":");need("bool");need(")");
        bind(param,(Expr){BOOL,"class_flag"},false);
        entry->flag=true;
    }
    int level=block(0);
    while (indent==level) {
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
        if (eq(key,"appearance") || eq(key,"display")) {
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
            int pixels=length();
            if (eq(key,"width")) d->width=pixels;
            else d->height=pixels;
        } else if (!style_attr(d,key)) fail("unsupported class property '%s'",key);
        next();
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
static void apply_class(Node *n) {
    if (!n->class_name) return;
    const Node *base=NULL;
    for (int j=0;j<class_count;++j)
        if (eq(classes[j].key,n->class_name)) {
            if(classes[j].flag!=(n->class_arg!=NULL))fail("wrong style argument count");
            base=&classes[j].defaults;
        }
    if (!base) fail("unknown style class '%s'",n->class_name);
    if(!n->top)n->top=base->top;
    if(!n->color)n->color=specialize_style(base->color,n->class_arg);
    if(!n->gap && !n->dimensions[4]) n->gap=base->gap;
    if(!n->padding && !n->dimensions[3])n->padding=base->padding;
    if(!n->font_size)n->font_size=base->font_size;
    if (!n->width && !n->full_width && !n->dimensions[0]) n->width=base->width;
    if (!n->height && !n->full_height && !n->dimensions[1]) n->height=base->height;
    for (int j=0;j<base->style_count;++j) {
        bool overridden=false;
        for (int k=0;k<n->style_count;++k)
            if (eq(base->styles[j].key,n->styles[k].key)) overridden=true;
        if (!overridden) {
            if (n->style_count==64) fail("too many class properties");
            int k=n->style_count++;
            n->styles[k].key=base->styles[j].key;
            n->styles[k].value=specialize_style(base->styles[j].value,n->class_arg);
        }
    }
}
static void check_attrs(Node *n) {
    apply_class(n);
    bool heading = n->is_heading, toggle = n->toggle;
    if ((n->inset && !n->absolute) || (n->absolute && !n->inset && !n->offsets))
        fail("absolute position requires inset or offsets");
    if (n->heading && !heading) fail("aria-level requires a heading");
    if (heading && n->kind != EX_TEXT) fail("expected text heading");
    if (heading && !n->heading) n->heading = 1;
    if ((n->checked || toggle) && n->kind != EX_TOGGLE) fail("expected checkbox");
    if (toggle && n->radio) fail("radio cannot be a switch");
    if (n->name && !n->radio) fail("name requires a radio input");
    if (n->pressed && n->kind != EX_BUTTON) fail("aria-pressed requires a button");
    if (n->aria_checked) {
        if (n->kind != EX_BUTTON || !n->role) fail("aria-checked requires a radio button");
        n->checked = n->aria_checked;
    }
    if ((n->placeholder || (n->kind == EX_TOGGLE && n->text)) && n->kind != EX_INPUT)
        fail("expected text input");
    if (n->call && !n->message && !(n->tag && eq(n->tag,"select") && n->event==INPUT) && !((n->svg || n->kind==EX_COLUMN || n->kind==EX_ROW) && n->event==PRESS) && n->kind != (n->event == PRESS ? EX_BUTTON : n->event == INPUT ? EX_INPUT : EX_TOGGLE))
        fail("event does not match control");
    n->toggle = toggle;
    if (n->button_style && n->kind != EX_BUTTON) fail("buttonStyle requires button");
    if (n->start && n->kind != EX_ROW && n->kind != EX_COLUMN && n->kind!=EX_BUTTON) fail("align-items requires a stack");
    if (n->kind == EX_TOGGLE && !n->checked && !n->radio) fail("expected checked");
    if (n->gap && n->kind != EX_ROW && n->kind != EX_COLUMN && n->kind!=EX_BUTTON)
        fail("padding and gap require a container");
}
typedef struct {
    char *p, *cursor;
    int line, indent;
    const char *path;
    char *limit;
} Position;
static Position position(void) { return (Position){p, cursor, line, indent, path, limit}; }
static void restore(Position at) {
    p = at.p;
    cursor = at.cursor;
    line = at.line;
    indent = at.indent;
    path=at.path;
    limit=at.limit;
}
typedef struct {
    char *id;
    Position at;
} Component;
static Component components[256];
static int component_count;
static void skip_line(void) {
    p += strlen(p);
    next();
}
static void index_components(void) {
    Position start = position();
    while (indent >= 0) {
        if (!indent && take("component")) {
            if (component_count == 256) fail("too many components");
            char *id = name();
            for (int i = 0; i < component_count; ++i)
                if (eq(id, components[i].id)) fail("duplicate component '%s'", id);
            components[component_count++] = (Component){id, position()};
        }
        skip_line();
    }
    restore(start);
}

typedef struct Slot {
    struct Slot *outer;
    Position fill;
    int bound, scope;
} Slot;
static Slot *slot;
static void view(int parent, int level, char *visible);
static void children(int parent, int level, char *visible) {
    if (!slot) fail("children outside a slot component");
    Slot *owner = slot;
    next();
    if (owner->fill.indent < 0) return;
    Position after = position();
    int saved_scope = scope;
    // A forwarded fill sees only the caller's bindings. Preserve the
    // callee's local names while compiling a slot inside another slot.
    int outer = bound;
    int first = owner->scope < 0 ? 0 : owner->scope;
    scope = bound;
    for (int i = first; i < owner->bound; ++i)
        bind(bindings[i].name, bindings[i].value, false);
    slot = owner->outer;
    restore(owner->fill);
    view(parent, indent, visible);
    bound = outer;
    scope = saved_scope;
    restore(after);
    slot = owner;
    if (indent > level) fail("children cannot have a body");
}

// Adjacent read-only components can share one body even when each row
// binds a different data source. Retain all prop expressions and guards.
typedef struct {
    Component *def;
    int parent, end, argc, buffers;
    char *fields,**values;
    int start;
} RowGroup;
static RowGroup group_pool[MAX_NODES];
static char *arguments[MAX_NODES];
static RowGroup *groups[MAX_NODES],*last_group;
static void component(int parent, int level, char *visible, char *id) {
    Component *def = NULL;
    for (int i = 0; i < component_count; ++i)
        if (eq(id, components[i].id)) def = &components[i];
    if (!def) fail("unknown component '%s'", id);
    char *keys[MAX_ARGS];
    Expr args[MAX_ARGS];
    int argc = 0;
    if (!take(")")) {
        do {
            if (argc == MAX_ARGS) fail("too many component arguments");
            keys[argc] = name();
            need("=");
            space();
            char *at=p;
            Action *callback=alpha(*p)?find_action(name()):NULL;
            if(callback && *p=='(') {p=at;args[argc++]=(Expr){CALLBACK,handler(PRESS)};}
            else if(callback && (*p==',' || *p==')')) args[argc++]=(Expr){CALLBACK,format("%td",callback-actions)};
            else {p=at;args[argc++] = expression(0);}
        } while (take(","));
        need(")");
    }
    next();
    Slot call = {slot, position(), bound, scope};
    if (indent <= level) call.fill.indent = -1;
    while (indent > level)
        skip_line();
    Position after = position();
    restore(def->at);
    int member = block(0);
    scope = bound;
    bool lane=false;
    for(int i=0;i<argc;++i)
        if(args[i].type>=RECORD && !strncmp(args[i].code,"provider",8)) lane=true;
    bool share=storm_used && lane && !in_repeat && call.fill.indent<0;
    bool append=share && last_group && last_group->def==def &&
              last_group->parent==parent && last_group->end==count && last_group->buffers==buffers;
    RowGroup *group=NULL;
    int arg_index=0;
    char *values=visible;
    if(share) {
        if(append) group=last_group;
        else {
            if(count>=MAX_NODES) fail("too many row templates");
            group=groups[count]=&group_pool[count];
            *group=(RowGroup){.def=def,.parent=parent,.fields="int visible;",.start=count,.values=arguments+count};
        }
    }
    if (take("props")) {
        int prop = block(member);
        while (indent == prop) {
            char *key = name();
            need(":");
            Type t = type();
            int i = 0;
            while (i < argc && !eq(keys[i], key))
                ++i;
            if (i == argc) fail("missing prop '%s'", key);
            as(args[i], t);
            if(share) {
                values=format("%s,%s",values,args[i].code);
                if(!append) group->fields=format("%s%s a%d;",group->fields,ctype_name(t),arg_index);
                args[i].code=format("props[row].a%d",arg_index++);
            }
            bind(key, args[i], false);
            --argc;
            keys[i] = keys[argc];
            args[i] = args[argc];
            next();
        }
    }
    if (argc) fail("unknown prop '%s'", keys[0]);
    if(share) {
        if(group->start+group->argc>=MAX_NODES) fail("too many row components");
        group->values[group->argc++]=values;
        if(append) {
            Repeat *r=&repeats[group->start];
            if(count+r->size>MAX_NODES || buffers+r->buffers>4096) fail("too many row nodes");
            ++r->rows;
            group->end=count+=r->size;
            group->buffers=buffers+=r->buffers;
            bound=call.bound;
            scope=call.scope;
            restore(after);
            return;
        }
        in_repeat=true;
        visible="props[row].visible";
    }
    if (take("slot")) {
        slot = &call;
        next();
    } else {
        slot = NULL;
        if (call.fill.indent >= 0) fail("component '%s' has no slot", id);
    }
    int outer_action=first_action;
    first_action=action_count;
    int initial_state=states;
    while (indent==member && take("state")) {
        if (in_repeat) fail("large record lists require stateless rows");
        state_decl();
    }
    int after_states=states;
    while (indent == member && take("derive")) {
        char *key = name();
        need("=");
        Expr value = expression(0);
        bind(key, value, false);
        next();
    }
    while (indent==member && take("action")) action(member);
    if (indent != member) fail("expected view in '%s'", id);
    need("view");
    int before=count,before_buffers=buffers;
    view(parent, block(member), visible);
    if(share) {
        for(int i=before;i<count;++i)
            if(nodes[i].call || nodes[i].mask || nodes[i].submit || repeats[i].rows || templates[i].sequence)
                fail("expected a read-only record row");
        repeats[before]=(Repeat){before,count-before,1,buffers-before_buffers};
        group->end=count;
        group->buffers=buffers;
        last_group=group;
        in_repeat=false;
    }
    if (before==count) fail("empty component");
    if (after_states>initial_state) {
        nodes[before].state_first=initial_state;
        nodes[before].state_end=after_states;
    }
    for (int j=first_action;j<action_count;++j) actions[j].name="";
    first_action=outer_action;
    if (indent > 0) fail("unexpected content after component view");
    slot = call.outer;
    bound = call.bound;
    scope = call.scope;
    restore(after);
}
#include "compile-indices.h"
// A stack with one conditional template per route only needs one view
// subtree for each route kind. Resolve it against its latest visit. Modal
// presentation keeps the previous page visible behind the active sheets.
static bool screen_templates(int parent, int level, char *item, char *list, char *visible) {
    if (parent < 0 || !nodes[parent].nav_key) return false;
    Position first = position();
    if (!take("if") || !take(item) || !take(".") || !take("name") || !take("==") || !take("\"")) {
        restore(first);
        return false;
    }
    restore(first);
    int saved = bound;
    char *others="1";
    while (indent == level) {
        if(take("else") && end()) {
            char *last=format("nav_top(%s)",list);
            bind(item,(Expr){ENTRY,last},false);
            int index=count;
            view(parent,block(level),format("(%s&&%s)",visible,others));
            if(count==index || !nodes[index].nav_key)fail("missing fallback screen");
            nodes[index].layer=format("(%s)->count",list);
            bound=saved;
            break;
        }
        need("if");
        need(item);
        need(".");
        need("name");
        need("==");
        char *route = string();
        others=format("(%s&&!equal(nav_top(%s)->name,%s))",others,list,route);
        char *entry = format("nav_recent(%s,%s)", list, route);
        bind(item, (Expr){ENTRY,entry},false);
        int index = count;
        view(parent, block(level), format("(%s&&equal(%s->name,%s))",visible,entry,route));
        if (count == index || !nodes[index].nav_key) fail("expected a keyed route screen");
        for (int k = index+1; k<count; ++k)
            if (nodes[k].parent == parent) fail("expected a single route screen");
        nodes[index].layer = format("(int)(%s-(%s)->entries)+1",entry,list);
        for (int j=0; j<route_count; ++j) {
            RouteDecl *decl=&routes[j];
            if (!decl->detents) continue;
            // Route literals and view comparisons use the same escaping.
            char *saved=p;
            p=format("\"%s\"",decl->name);
            char *encoded=string();
            p=saved;
            if (!eq(encoded,route)) continue;
            Node *page=&nodes[index];
            if (page->style_count>62) fail("too many route styles");
            int k=page->style_count;
            page->style_count+=2;
            page->styles[k].key="navigationPresentation";
            page->styles[k].value="\"modal\"";
            page->styles[k+1].key="detents";
            page->styles[k+1].value=decl->detents;
        }
        bound = saved;
    }
    presentation = true;
    return true;
}
static void view(int parent, int level, char *visible) {
    enter();
    while (indent == level) {
        if (take("match")) {
            Expr x=expression(0);
            if (!(x.type & OPTIONAL)) fail("expected an optional match value");
            int arm=block(level);
            if (modern) take("case"); else need("case");
            need("some");
            need("(");
            char *key=name();
            need(")");
            int saved=bound;
            bind(key,project((Type)(x.type&~OPTIONAL),x.code),false);
            view(parent,block(arm),format("(%s&&%s)",visible,x.code));
            bound=saved;
            if (indent!=arm) fail("expected a none case");
            if (modern) take("case"); else need("case");
            need("none");
            view(parent,block(arm),format("(%s&&!%s)",visible,x.code));
            continue;
        }
        if (take("for")) {
            char *item = name();
            char *index = take(",") ? name() : NULL;
            need("in");
            Expr sequence = atom();
            char *list = sequence.code;
            need("key");
            need("=");
            if(sequence.type==INDICES) {
                if(index) fail("expected index sequence");
                index_rows(parent,level,item,sequence,visible);
                continue;
            }
            if(sequence.type==WORDS) {
                need(item);
                if(index) fail("expected a string key");
                int child=block(level),before=bound;
                Position first=position();
                for(int j=0;j<EX_ROWS;++j) {
                    restore(first);
                    bind(item,(Expr){STRING,format("(%d<(%s)->count?(%s)->word[%d]:\"\")",j,list,list,j)},false);
                    view(parent,child,format("(%s&&%d<(%s)->count)",visible,j,list));
                    bound=before;
                }
                continue;
            }
            if (sequence.type==RANGE) {
                need(item);
                if(index) fail("expected one range iterator");
                int child=block(level), before=bound;
                Position first=position();
                int limit=EX_ROWS;
                if (digit(*list) && strspn(list,"0123456789")==strlen(list)) {
                    limit=atoi(list);
                    if(limit<1 || limit>EX_ROWS) fail("range must fit the view capacity");
                }
                for(int r=0;r<limit;++r) {
                    restore(first);
                    bind(item,(Expr){NUMBER,format("%d",r)},false);
                    view(parent,child,format("(%s&&%d<range_size(%s))",visible,r,list));
                    bound=before;
                }
                continue;
            }
            if (sequence.type & ARRAY) {
                bool positional = index && take(index);
                if (!positional) {
                    need(item);
                    need(".");
                }
                char *key = positional ? NULL : name();
                Type element = (Type)(sequence.type & ~ARRAY);
                if (element < RECORD || (element & OPTIONAL)) fail("expected a list of records");
                Shape *s = &shapes[element-RECORD];
                int k = 0;
                while (key && k < s->count && !eq(key, s->fields[k])) ++k;
                if (key && (k == s->count || (s->types[k] != STRING && s->types[k] != NUMBER)))
                    fail("key must name a scalar field");
                int child = block(level);
                Position first = position();
                int before = bound;
                int period=s->period;
                if (modern && array_sites && parent>=0 && nodes[parent].list_rows)
                    period=-4;
                if(album_used && eq(s->name,"Photo") && parent>=0 && nodes[parent].list_rows)
                    period=-3;
                if (period) {
                    if (parent < 0 || (period>0 && (!nodes[parent].tag || !eq(nodes[parent].tag,"list"))) ||
                        parent+1!=count || templates[parent].sequence)
                        fail("expected a single list template");
                    int slot=template_count++;
                    bool was=in_repeat;
                    in_repeat=true;
                    int start=count;
                    bind(item,(Expr){element,format("windows[%d].item",slot)},false);
                    if (index) bind(index,(Expr){NUMBER,format("windows[%d].row",slot)},false);
                    view(parent,child,format("(%s&&windows[%d].item!=NULL)",visible,slot));
                    bound=before;
                    in_repeat=was;
                    if(start==count) fail("empty template");
                    for(int j=start;j<count;++j)
                        if ((period>0 && nodes[j].call) || (j>start && nodes[j].parent==parent))
                            fail("expected a single read-only row");
                    templates[parent]=(Template){list,count,period,slot};
                    continue;
                }
                int rows = s->rows ? s->rows : EX_ROWS;
                // Grid rows can include a read-only inner projection. Expand that
                // projection once and repeat the card instructions in a loop.
                bool grid=false;
                if (modern && !in_repeat && parent>=0)
                    for(int j=0;j<nodes[parent].style_count;++j)
                        if (eq(nodes[parent].styles[j].key,"grid-template-columns")) grid=true;
                if (rows>EX_ECHO_ROWS || grid) {
                    if (in_repeat) fail("nested large record lists are unsupported");
                    int start=count, initial_buffers=buffers, initial_lists=lists;
                    in_repeat=true;
                    bind(item,(Expr){element,format("json_item(%s,row)",list)},false);
                    if (index) bind(index,(Expr){NUMBER,"row"},false);
                    view(parent,child,format("(%s&&row<json_count(%s))",visible,list));
                    bound=before;
                    in_repeat=false;
                    if (!grid && lists!=initial_lists) fail("unsupported list allocation in row");
                    for (int m=start;m<count;++m) {
                        Node *child=&nodes[m];
                        if (!grid && child->call) fail("large record list requires read-only rows");
                        if (grid && (child->mask || child->submit || child->state_end ||
                            (child->call && (child->event!=PRESS || strstr(child->call,"buf[")))))
                            fail("grid rows expect plain press actions");
                    }
                    if (grid) nodes[start].limit_check=list;
                    int size=count-start;
                    if (!size || size>(MAX_NODES-start)/rows) fail("too many row nodes");
                    repeats[start]=(Repeat){start,size,rows,buffers-initial_buffers};
                    count=start+size*rows;
                    buffers+=(rows-1)*(buffers-initial_buffers);
                    if (buffers>4096) fail("too many string operations");
                    continue;
                }
                for (int j = 0; j < rows; ++j) {
                    restore(first);
                    bind(item, (Expr){element, format("json_item(%s,%d)", list, j)}, false);
                    if (index) bind(index, (Expr){NUMBER, format("%d", j)}, false);
                    view(parent, child, format("(%s&&%d<json_count(%s))", visible, j, list));
                    bound = before;
                }
                continue;
            }
            if (sequence.type == TABS || sequence.type == STACK) {
                bool tabs = sequence.type == TABS;
                need(item);
                need(".");
                need(tabs ? "name" : "id");
                next();
                if (indent <= level) fail("expected a view after for");
                Position first = position();
                int saved = bound, previous_tab = tab_context;
                if (!tabs && !index && screen_templates(parent, first.indent, item, list, visible))
                    continue;
                // A keyed navigation page projects only the current visit. A
                // history list without a navigation key displays all visits.
                bool page = !tabs && strstr(p, "navigationKey=") != NULL;
                int limit = tabs ? tab_count : page ? 1 : EX_ROWS;
                for (int j = 0; j < limit; ++j) {
                    restore(first);
                    char *show = visible;
                    char *at = format("%d", j);
                    if (tabs) {
                        tab_context = j;
                        bind(item, (Expr){TAB, format("(&model.tabs[%d])", j)}, false);
                    } else {
                        if (page) {
                            at = format("((%s)->count-1)", list);
                            if(!eq(list,active_stack)) show = format("(%s&&%s==%s)", visible, list, active_stack);
                        } else show = format("(%s&&%d<(%s)->count)", visible, j, list);
                        bind(item, (Expr){ENTRY, format("(&(%s)->entries[%s])", list, at)}, false);
                    }
                    if (index) bind(index, (Expr){NUMBER, at}, false);
                    view(parent, first.indent, show);
                    bound = saved;
                    tab_context = previous_tab;
                }
                continue;
            }
            as(sequence, LIST);
            bool keyed = !index || (modern && take(item));
            if (!index) need(item);
            if (!keyed) need(index);
            int first = block(level);
            char *start = p, *after = cursor;
            int saved_line = line, saved = bound;
            // The index is the key. Each host can retain controls and focus
            // across appends without a platform-specific reconciliation loop.
            for (int i = 0; i < EX_ROWS; ++i) {
                p = start;
                cursor = after;
                indent = first;
                line = saved_line;
                bind(item, (Expr){STRING, format("(%s)->item[%d]", list, i)}, false);
                if (index) bind(index, (Expr){NUMBER, format("%d", i)}, false);
                int root=count;
                view(parent, first, format("(%s&&%d<(%s)->count)", visible, i, list));
                if (keyed && count>root) nodes[root].row_key=format("(%s)->item[%d]", list,i);
                bound = saved;
            }
            continue;
        }
        if (take("if")) {
            char *remaining = visible;
            for (;;) {
                char *cond = as(expression(0), BOOL);
                view(parent, block(level), format("(%s&&%s)", remaining, cond));
                if (indent != level) break;
                bool elif=take("elif");
                if (!elif && !take("else")) break;
                remaining = format("(%s&&!%s)", remaining, cond);
                if (!elif && !take("if")) {
                    view(parent, block(level), remaining);
                    break;
                }
            }
            continue;
        }
        char *tag = name();
        if (eq(tag,"head")) {
            need("title"); need("=");
            string();
            next();
            continue;
        }
        if (eq(tag, "children")) {
            children(parent, level, visible);
            continue;
        }
        if (isupper((unsigned char)*tag) && take("(")) {
            component(parent, level, visible, tag);
            continue;
        }
        if (count == MAX_NODES) fail("too many nodes");
        if (parent == -1 && count) fail("expected a single view root");
        int index = count++;
        Node *n = &nodes[index];
        n->parent = parent;
        n->visible = visible;
        if (parent >= 0 && nodes[parent].tag && eq(nodes[parent].tag, "select") && !eq(tag, "option"))
            fail("expected an option");
        n->svg_child=parent>=0 && nodes[parent].svg && !eq(nodes[parent].tag,"foreignObject");
        if (n->svg_child || eq(tag,"svg")) {
            if (!svg_element(tag)) fail("unsupported SVG element '%s'",tag);
            n->svg=true;
            n->tag=tag;
            n->kind=EX_COLUMN;
            if (eq(tag,"text") || eq(tag,"tspan")) {
                space();
                if (*p=='"' || *p=='\x60' || *p=='(') n->text=as(atom(),STRING);
            }
        } else if (meter_used && eq(tag,"canvas")) {
            n->kind=EX_COLUMN;
            n->tag=tag;
        } else if (canvas_used && eq(tag,"canvas")) {
            n->kind=EX_COLUMN;
            n->tag=tag;
            char *saved=p;
            p="\"assets/tile.png\"";
            n->asset=asset_decl(0);
            p=saved;
        } else if (eq(tag,"video")) {
            n->kind=EX_COLUMN;
            n->tag=tag;
            has_video=true;
            collect_video_literal();
            n->text=as(atom(),STRING);
        } else if (eq(tag,"image")) {
            n->kind=EX_COLUMN;
            n->tag=tag;
            space();
            if(modern && (*p=='(' || !strncmp(p,"\"https://",9) || !strncmp(p,"\"http://127.0.0.1:",18))) {
                n->text=as(atom(),STRING);
            }else if(!strncmp(p,"\"symbol:",8)){n->text=string();n->icon=n->text;}
            else if((album_used || canvas_used) && *p!='"')n->text=as(atom(),STRING);
            else{n->asset=asset_decl(false);n->text=string();}
        } else if (page_tag(tag) || (frame_module && eq(tag,"camera-preview")) || (crop_type && eq(tag,"badge-preview")) || (label_module && eq(tag,"item-label")) || (camera_module && eq(tag,"camera-box"))) {
            n->tag=tag;
            n->kind=EX_COLUMN;
        } else if (eq(tag,"fieldset") || eq(tag,"label") || eq(tag,"dl") || eq(tag,"dt") || eq(tag,"dd") ||
                   eq(tag,"section") || eq(tag,"link") || eq(tag,"hr") || eq(tag,"box") || eq(tag, "list") || eq(tag, "select") || eq(tag, "header") || eq(tag,"progress") ||
            eq(tag, "dialog") || eq(tag, "scroll") || eq(tag, "exact-swatch") || (map_import && eq(tag,"exact-map")) ||
            eq(tag, "view") || eq(tag, "main")) {
            n->kind = EX_COLUMN;
            n->tag = tag;
            n->list_rows = eq(tag,"list");
            if (eq(tag, "dialog")) {
                presentation = true;
                n->visible = format("(%s&&model.dialog==%d)",visible,index+1);
            }
        } else if (eq(tag, "option")) {
            if (parent < 0 || !nodes[parent].tag || !eq(nodes[parent].tag, "select"))
                fail("option outside select");
            n->kind = EX_TEXT;
            n->tag = tag;
            n->text = as(atom(), STRING);
        } else if (eq(tag, "textarea")) {
            n->kind = EX_INPUT;
            n->tag = tag;
        } else if (eq(tag, "column"))
            n->kind = EX_COLUMN;
        else if (eq(tag, "row"))
            n->kind = EX_ROW;
        else if (eq(tag, "input"))
            n->kind = EX_INPUT;
        else if (eq(tag,"strong") || eq(tag,"em")) {
            n->kind=EX_TEXT;
            n->tag=tag;
            n->text=as(expression(0),STRING);
        }
        else if (eq(tag, "text") || (tag[0] == 'h' && tag[1] >= '1' && tag[1] <= '6' && !tag[2])) {
            if (tag[0] == 'h') {
                n->heading = tag[1] - '0';
                n->is_heading = true;
            }
            space();
            const char *name_end=p;
            while(part(name_end))++name_end;
            while(*name_end==' ')++name_end;
            if(eq(tag,"text") && (end() || (*name_end=='=' && name_end[1]!='='))){
                n->kind=EX_COLUMN;
                n->tag="paragraph";
            }else{
                n->kind = EX_TEXT;
                n->text = as(expression(0), STRING);
            }
        } else if (eq(tag, "button")) {
            n->kind = EX_BUTTON;
            space();
            if (*p == '"' || *p == '`' || *p == '(' ||
                (alpha(*p) && p[strspn(p, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")] == '.'))
                n->text = as(atom(), STRING);
        } else
            fail("unsupported tag '%s'", tag);
        attrs(n);
        if (n->tag && eq(n->tag, "option") && !n->option) n->option = n->text;
        next();
        // An indented attribute line continues the opening tag. Leave actual
        // child lines for recursive view parsing.
        while (indent > level && (alpha(*p) || *p == '-')) {
            char *save = p;
            take("-");
            name();
            bool continuation = take("=");
            p = save;
            if (!continuation) break;
            attrs(n);
            next();
        }
        if(n->kind==EX_INPUT && indent>level && take("::placeholder")){
            int nested=block(indent);
            need("color");
            need("=");
            if(n->style_count==64)fail("too many styles");
            int j=n->style_count++;
            n->styles[j].key="placeholder-color";
            n->styles[j].value=as(atom(),STRING);
            next();
            if(indent>=nested)fail("unsupported placeholder style");
        }
        if (modern && router && n->tag && eq(n->tag,"link") && !n->call) {
            for (int k=0;k<n->style_count;++k) {
                if (!eq(n->styles[k].key,"href")) continue;
                char *url=n->styles[k].value;
                if (strncmp(url,"\"\\057",5) || !strncmp(url+5,"\\057",4)) continue;
                n->event=PRESS;
                n->call=format("return dispatch(-2,%s);",url);
            }
        }
        for (int k=parent; k>=0; k=nodes[k].parent) {
            Node *outer=&nodes[k];
            if (outer->tag && eq(outer->tag,"fieldset") && outer->disabled) {
                n->disabled=n->disabled ? format("(%s||%s)",outer->disabled,n->disabled) : outer->disabled;
                break;
            }
        }
        check_attrs(n);
        if (n->kind == EX_BUTTON && !n->text) {
            if (indent <= level) fail("missing button title");
            int child = indent;
            if (!strncmp(p, "svg ", 4) || !strncmp(p, "column", 6) || !strncmp(p, "row", 3) || !strncmp(p,"box ",4) || !strncmp(p,"view ",5) || (album_used && !strncmp(p,"image ",6))) {
                n->rich = true;
                view(index, child, "1");
                continue;
            }
            if (take("image")) {
                need("\"symbol:");
                char *symbol = name();
                need("\"");
                n->icon = format("\"symbol:%s\"", symbol);
                if(take("aria-hidden")) {need("=");need("true");}
                next();
                if (indent <= level) continue;
                if (indent != child) fail("expected a title beside the image");
            }
            Position title=position();
            need("text");
            n->text = as(expression(0), STRING);
            if (!end() && strncmp(p,"testId",6)) {
                n->text=NULL;
                n->rich=true;
                restore(title);
                view(index,child,"1");
                continue;
            }
            if (take("testId")) {
                need("=");
                n->label_id = string();
            }
            next();
            if (indent==child && !strncmp(p,"if ",3)) {
                n->text=NULL;
                n->rich=true;
                restore(title);
                view(index, child, "1");
                continue;
            }
        }
        if (indent > level) {
            if (n->kind != EX_ROW && n->kind != EX_COLUMN) fail("unexpected children under '%s'", tag);
            view(index, indent, "1");
        }
    }
    --depth;
}

// The host sends the concrete index. Recover the same row used while
// rendering, including after a refresh changes a card's button or name.
static void emit_repeat_calls(void) {
    for (int i=0; i<count; ++i) {
        Repeat group=repeats[i];
        if (!group.rows) continue;
        bool any=false;
        for (int j=0; j<group.size; ++j)
            if (nodes[i+j].call) any=true;
        if (!any) continue;
        printf("if(i>=%d && i<%d){int row=(i-%d)/%d;(void)row;\n",
               i,i+group.rows*group.size,i,group.size);
        printf("switch((i-%d)%%%d){\n",i,group.size);
        for (int j=0; j<group.size; ++j)
            if (nodes[i+j].call)
                printf("case %d: %s return 1;\n",j,nodes[i+j].call);
        puts("}return 0;}");
    }
}
