// View tree expansion and control attributes for contract.c.
// A component may render another component as its root. Keep both sets of
// local slots, with the outer initializer first, at that same node.
typedef struct Mount {
    int first, end, parent;
    char *visible;
    struct Mount *next;
    const char *visit, *route, *stack;
} Mount;
static Mount mounts[MAX_LINES];
// A keyed group owns consecutive, equally shaped blocks of row state.
typedef struct RowSet {
    int parent, first, stride, count, id;
    char *keys[EX_KEYED_ROWS];
    struct RowSet *next;
} RowSet;
static RowSet row_sets[MAX_LINES], *row_start[MAX_NODES];
static int row_sets_used;
static void retain_rows(int parent, int root, int first, int count, char **keys) {
    if (first==states) return;
    if (count<=0 || count>EX_KEYED_ROWS || (states-first)%count || row_sets_used==MAX_LINES)
        fail("unsupported keyed row layout");
    RowSet *set=&row_sets[row_sets_used];
    *set=(RowSet){parent,first,(states-first)/count,count,row_sets_used,{0},row_start[root]};
    for (int i=0;i<count;++i) {
        if (!keys[i]) fail("inconsistent stateful row template");
        set->keys[i]=keys[i];
    }
    row_start[root]=set;
    ++row_sets_used;
}
typedef struct {
    int alternate, instance, press_action;
    const char *source_tag;
    int source_line;
    bool merge, native_button, declared_height, outlet_route, collapsed_caption;
    int parent, kind, padding, gap, flex, heading, event, start, width, toggle, commit, full_width, top;
    char *button_style, *label_id, *role, *name, *icon, *pressed, *aria_checked;
    bool radio, repeated;
    int height, full_height, font_size, margin_top, min_zero;
    char *tag, *dom_id, *option;
    char *layer, *nav_key, *nav_back, *controls, *selected;
    bool absolute, relative, inset;
    bool rich, tabular, list_rows, virtualized, paint_transition, paired_shadow;
    char *font, *color;
    int padding_x, asset;
    Mount *mount;
    char *class_name,*class_arg,*delete_call;
    int class_choice;
    int disabled_reads, paint_reads, class_reads;
    int value_reads, key_reads;
    const char *bound_value, *change_arg, *scroll_arg;
    struct { char *key, *value; } styles[64];
    int style_count;
    bool is_heading, message, svg, svg_child, offsets;
    bool lays_out_children, places_itself;
    int mask;
    char *control_event[9], *custom[22], *snapped, *pointer[4], *limit_check;
    int row_limit;
    char *on_close,*on_cancel,*dialog_binding,*focused,*blurred,*change;
    char *loaded, *resized;
    bool frame_source, frame_sandbox, pan_event, tap_event;
    char *row_key, *release, *drop;
    Type row_key_type, choice, choice_handler;
    int release_mask;
    char *gesture, *dimensions[6], *submit, *media[9];
    unsigned box_edges;
    unsigned long long seen;
    char *text, *label, *placeholder, *id, *disabled, *checked, *visible, *call;
} Node;
static Node nodes[MAX_NODES];
static void check_target_node(const Node *n, int node_line);
static void check_android_image(const char *text);
static char *web_image_source(void);
static char *component_values[MAX_NODES];
static bool presentation, wheel_events, pointer_events, key_events, window_unload;
// Noninteractive record rows share generated instructions. Give each row
// independent node storage, scratch buffers and styles.
typedef struct { int first, size, rows, buffers; } Repeat;
static Repeat repeats[MAX_NODES];
static bool in_repeat, text_fragment, in_row;
typedef struct { char *sequence; int end, period, slot; } Template;
static Template templates[MAX_NODES];
static int template_count;
static bool projected_rows[MAX_NODES];
static int record_depth;
static int count;
static char *scalar_text(Expr value) {
    return value.type == NUMBER ? format("decimal(%s,%s)", buffer(), value.code) : as(value, STRING);
}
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
    if (n->padding && !web_target) need("px"); else take("px");
    if (!take("\"")) {
        n->padding_x = integer();
        if (n->padding_x > 4096) fail("oversized padding");
        if (n->padding_x && !web_target) need("px"); else take("px");
        ++n->padding_x;
        if(!take("\"")) {
            if(n->style_count==64) fail("too many properties");
            int j=n->style_count++;
            n->styles[j].key="padding-bottom";
            n->styles[j].value=format("\"%dpx\"",length());
            take("px");
            if (!take("\"")) {
                if (n->style_count==64)fail("too many properties");
                j=n->style_count++;
                n->styles[j].key="padding-left";
                n->styles[j].value=format("\"%dpx\"",length());
                take("px");need("\"");
            }
        }
    }
    if (n->padding > 4096 || n->padding_x > 4097) fail("oversized padding");
}
#include "compile-component-events.h"
#include "compile-device.h"
#include "compile-releases.h"
#include "compile-video.h"
#include "compile-svg.h"
static bool product_resource(void);
static void product_projection(Expr *value, int reads);
static bool product_scope(void);
static void product_pages(int parent, Expr sequence);
static bool product_match(int parent, int level, char *visible);
#include "compile-attributes.h"
#include "compile-delete.h"
typedef struct {
    char *id;
    Position at, frame;
} Component;
static void view_attributes(Node *n,int level);
static Component components[256];
static bool expanded_component[256];
static int component_count, instance, instances;
static void skip_line(void) {
    p += strlen(p);
    next();
}
#include "compile-context.h"
static void index_components(void) {
    int first=component_count;
    Position start = position();
    while (indent >= 0) {
        if(!indent && take("fn")){function();continue;}
        if(!indent && take("style")){style_decl();continue;}
        if(!indent && take("type")) {shape_decl(true);continue;}
        if (!indent && take("shape")) { shape_decl(false); continue; }
        if (!indent && take("component")) {
            if (component_count == 256) fail("too many components");
            char *id = name();
            check_local(id);
            for (int i = 0; i < component_count; ++i)
                if (components[i].at.path == path && eq(id, components[i].id)) fail("duplicate component '%s'", id);
            components[component_count++] = (Component){.id=id, .at=position()};
        }
        skip_line();
    }
    for (int j=first;j<component_count;++j) index_defaults(components[j].at);
    restore(start);
}

typedef struct Slot {
    struct Slot *outer;
    Position fill;
    int bound, scope;
    int alternate,action_start,context;
} Slot;
static Slot *slot;
// The fill sees the caller's providers extended by explicit slot bindings.
// Ordinary provide blocks belong only to the component's own subtree.
static void slot_bindings(Slot *call,int level,const Component *owner) {
    if (slot==call) fail("duplicate slot");
    slot=call;
    if (!take(":")) { next(); return; }
    int outer=active_provider;
    active_provider=call->context;
    provide(level);
    for (int j=active_provider;j!=call->context;j=provided[j].outer) {
        int i=nearest_provider(call->context,provided[j].key);
        if (i>=0 && provided[i].slot_owner!=owner)
            fail("syntax-slot-name-taken: caller already provides '%s'",provided[i].key);
        provided[j].slot_owner=owner;
    }
    call->context=active_provider;
    active_provider=outer;
}
static void view(int parent, int level, char *visible);
static void row_view(int parent, int level, char *visible, const char *source, const char *index) {
    const char *outer = catalog_row_index;
    if (index && catalog_page_list && catalog_page_list == source) {
        Binding *row = lookup(index);
        if (row) catalog_row_index = row->value.code;
    }
    view(parent, level, visible);
    catalog_row_index = outer;
}
static void children(int parent, int level, char *visible) {
    if (!slot) fail("children outside a slot component");
    Slot *owner = slot;
    next();
    if (owner->fill.indent < 0) return;
    // The same slot fills two mutually exclusive layout containers. Allocate
    // the contents once, after both possible parents have been rendered.
    if(owner->alternate<0){owner->alternate=parent+1;return;}
    Position after = position();
    int saved_scope = scope;
    // A forwarded fill sees only the caller's bindings. Preserve the
    // callee's local names while compiling a slot inside another slot.
    int outer = bound;
    int first = owner->scope < 0 ? 0 : owner->scope;
    scope = bound;
    for (int i = first; i < owner->bound; ++i) {
        if (bound==MAX_LINES) fail("too many names");
        bindings[bound++]=(Binding){bindings[i].name,bindings[i].value,false,bindings[i].number_extent};
    }
    int outer_action=first_action, outer_context=active_provider;
    first_action=owner->action_start;
    active_provider=owner->context;
    slot = owner->outer;
    restore(owner->fill);
    int start=count;
    view(parent, indent, visible);
    if(owner->alternate)
        for(int j=start;j<count;++j)
            if(nodes[j].parent==parent)nodes[j].alternate=owner->alternate;
    first_action=outer_action;
    active_provider=outer_context;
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
#include "compile-duo.h"
static void component(int parent, int level, char *visible, char *id, RouteDecl *outlet) {
    LocalName ref = resolve_local(id);
    Component *def = NULL;
    for (int i = 0; i < component_count; ++i)
        if (components[i].at.path == ref.owner && eq(ref.name, components[i].id)) def = &components[i];
    if (!def) fail("unknown component '%s'", id);
    expanded_component[def-components]=true;
    id = ref.name;
    char *keys[64];
    Expr args[64];
    int argc = 0;
    if (!take(")")) {
        do {
            if (argc == 64) fail("too many component arguments");
            keys[argc] = name();
            for (int j=0;j<argc;++j)
                if (eq(keys[j],keys[argc])) fail("duplicate argument '%s'",keys[j]);
            need("=");
            space();
            if (eq(keys[argc],"bind")) {
                binding_arguments(def,keys,args,argc);
                argc+=2;
                continue;
            }
            Position at=position();
            bool callback=false;
            if (alpha(*p)) {
                char *id=name();
                Binding *b=lookup(id);
                if (find_action(id) || (b && b->value.type==CALLBACK))
                    callback=parameter_kind(def,keys[argc])==ACTION_PARAMETER;
            }
            restore(at);
            args[argc++] = callback ? (Expr){CALLBACK,action_invocation(PRESS,false)} : expression(0);
        } while (take(","));
        need(")");
    }
    next();
    Slot call = {slot, position(), bound, scope, 0, first_action, active_provider};
    if (indent <= level) call.fill.indent = -1;
    while (indent > level)
        skip_line();
    Position after = position();
    restore(def->at);
    scope = bound;
    if (take("(") && !take(")")) {
        do {
            char *key=name();need(":");
            Type t;
            int at=0;
            while(at<argc && !eq(key,keys[at])) ++at;
            Expr fallback=prop_type(&t,at<argc ? &args[at] : NULL);
            if (at==argc) {
                if (outlet) fallback=outlet_argument(outlet,key,t,fallback);
                if (!fallback.code) fail("expected argument '%s'",key);
                bind(key,component_argument(fallback,t),false);
                continue;
            }
            args[at] = component_argument(args[at], t);
            bind(key,args[at],false);
            keys[at]=keys[--argc];
            args[at]=args[argc];
        } while (take(","));
        need(")");
    }
    int member = block(0);
    int outer_provided=provided_start, outer_context=active_provider;
    provided_start=provided_count;
    slot=NULL;
    if (take("slot")) slot_bindings(&call,member,def);
    bool large_props=false;
    if (!in_repeat && !record_depth && max_literal_rows) {
        for (int j=0;j<argc;++j) {
            Type t=args[j].type;
            if ((t&ARRAY) && !(t&OPTIONAL) && literal_rows[t&~ARRAY]) large_props=true;
        }
    }
    bool lane=false;
    for(int i=0;i<argc;++i)
        if(args[i].type>=RECORD && !strncmp(args[i].code,"provider",8)) lane=true;
    bool share=storm_used && lane && !in_repeat && call.fill.indent<0;
    bool append=share && last_group && last_group->def==def &&
              last_group->parent==parent && last_group->end==count && last_group->buffers==buffers;
    RowGroup *group=NULL;
    int arg_index=0, row_strings=0;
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
            Type t;
            int i = 0;
            while (i < argc && !eq(keys[i], key))
                ++i;
            Expr fallback=prop_type(&t,i<argc ? &args[i] : NULL);
            if (i==argc) {
                if (outlet) fallback=outlet_argument(outlet,key,t,fallback);
                if (!fallback.code) fail("missing prop '%s'",key);
                bind(key,component_argument(fallback,t),false);
                next();
                continue;
            }
            args[i] = share ? typed_argument(args[i], t) : component_argument(args[i], t);
            if(share) {
                values=format("%s,%s",values,args[i].code);
                if(!append) group->fields=format("%s%s a%d;",group->fields,ctype_name(t),arg_index);
                args[i].code=format("props[row].a%d",arg_index++);
            }
            bind(key, duo_value(args[i]), false);
            --argc;
            keys[i] = keys[argc];
            args[i] = args[argc];
            next();
        }
    }
    if (take("inject")) inject(member);
    if (take("chrome")) route_chrome(outlet,member);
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
            slot=call.outer;
            provided_count=provided_start;
            provided_start=outer_provided;
            bound=call.bound;
            scope=call.scope;
            restore(after);
            return;
        }
        in_repeat=row_buffers=true;
        row_strings=buffers;
        visible="props[row].visible";
    }
    if (take("slot")) slot_bindings(&call,member,def);
    int outer_action=first_action;
    first_action=action_count;
    int first_call = forward_count;
    int initial_state=states, initial_requests=resource_count, initial_writes=mutation_count;
    while (indent==member) {
        if (take("bind")) {
            Binding *value=lookup(name());
            need("=");
            Binding *edit=lookup(name());
            if (!value || !edit || edit->value.type!=CALLBACK) fail("expected a value and an edit action");
            ActionCall call=callback_call(edit->value);
            if (call.count+1!=call.action->count || call.action->types[call.count]!=value->value.type)
                fail("binding edit type mismatch");
            next();
        } else if (take("resource")) {
            if (duo && duo_resource()) continue;
            if (!shop_app || !product_resource()) component_resource(outlet,parent,visible);
        } else if (web_target && take("mutation")) {
            if (in_repeat) fail("repeated rows cannot own sends");
            int slot=mutation_count;
            mutation_decl();
            if (mutations[slot].queue || refresh_after[slot])
                fail("component writes cannot queue or refresh");
            if (indent>member) failure_handler(slot);
        } else if (take("state")) {
            if (in_repeat && !editing_rows) fail("large record lists require stateless rows");
            state_decl();
        } else if (take("derive")) {
            char *key = name();
            need("=");
            int reads = 0;
            component_derive = true;
            number_extent=0;
            Expr value = look_expression(&reads, true);
            component_derive = false;
            if (shop_app) product_projection(&value, reads);
            // Compute expensive list projections after mounting the owner.
            // Otherwise every label and every repeated row scans the full list.
            if (large_props && (!strncmp(value.code,"filter",6) || !strncmp(value.code,"join_strings(",13))) {
                if (count==MAX_NODES) fail("too many nodes");
                char *local=format("projected%d",numeric_count);
                add_numeric_helper(format("static %s %s;",ctype_name(value.type),local));
                char *gate=parent<0 ? "1" : format("nodes[%d].visible",parent);
                component_values[count]=format("%sif (%s && (%s)) %s=%s;\n",
                    component_values[count] ? component_values[count] : "",gate,visible,local,value.code);
                value.code=local;
            }
            bind_derive(key, duo_value(value), reads);
            if (value.type==NUMBERS || value.type==RANGE) bindings[bound-1].number_extent=number_extent;
            next();
        } else if (take("action")) action(member);
        else if (take("provide")) provide(member);
        else if (take("slot")) slot_bindings(&call,member,def);
        else break;
    }
    if (!slot && call.fill.indent>=0) fail("component '%s' has no slot",id);
    int after_states=states;
    if (indent != member) fail("expected view in '%s'", id);
    need("view");
    resolve_provided();
    int before=count;
    for (int i=initial_writes;i<mutation_count;++i) {
        Mutation *m=&mutations[i];
        m->anchor=before;
        m->parent=parent;
        m->visible=visible;
        observed_writes=true;
        if (then_action[i]) {
            Action *a=find_action(then_action[i]);
            if (!a || a->count) fail("expected mutation completion handler");
            m->success=(int)(a-actions)+1;
            a->web_reachable=true;
        }
    }
    int outer_instance=instance;
    instance=++instances;
    int body=block(member);
    if (caltrain && slot && alternate_slot(body)) call.alternate=-1;
    view(parent, body, visible);
    if (def->frame.p && count>before) {
        Position after_view=position();
        restore(def->frame);
        Node frame={.tag="iframe"};
        view_attributes(&frame,indent);
        check_attrs(&frame);
        nodes[before].loaded=frame.call;
        restore(after_view);
    }
    if (outlet && count>before) nodes[before].outlet_route=true;
    instance=outer_instance;
    provided_count=provided_start;
    provided_start=outer_provided;
    active_provider=outer_context;
    if(share) {
        for(int i=before;i<count;++i)
            if(nodes[i].call || nodes[i].mask || nodes[i].submit || repeats[i].rows || templates[i].sequence)
                fail("expected a read-only record row");
        repeats[before]=(Repeat){before,count-before,1,buffers-row_strings};
        group->end=count;
        group->buffers=buffers;
        last_group=group;
        in_repeat=row_buffers=false;
    }
    if (before==count) fail("empty component");
    if (after_states>initial_state) {
        bool per_visit=(outlet_depth && initial_requests!=resource_count) || (shop_app && product_scope());
        const char *stack=duo_stack ? duo_stack : per_visit ? active_stack : NULL;
        char *visit=stack ? format("(nav_top(%s)->id+1)",stack) : NULL;
        mounts[initial_state]=(Mount){initial_state,after_states,parent,visible,nodes[before].mount,
                                     visit,per_visit && outlet ? outlet->name : NULL,duo_stack};
        nodes[before].mount=&mounts[initial_state];
    }
    resolve_calls(first_call);
    for (int j=first_action;j<action_count;++j) actions[j].name="";
    first_action=outer_action;
    if (indent > 0) fail("unexpected content after component view");
    slot = call.outer;
    bound = call.bound;
    scope = call.scope;
    restore(after);
}
#include "compile-indices.h"
#include "compile-splits.h"

// Static page copy is a pointer into the generated image. It never passes
// through a mutable string buffer, so it need not enlarge every model slot.
static char *long_page_text(void) {
    if (!web_target || *p!='"' || strlen(p)<CAP) return NULL;
    char *saved=p++;
    enum { LIMIT=65536 };
    static char encoded[4*LIMIT+2];
    char *text=literal_bytes('"',false,LIMIT,encoded);
    ++p;
    space();
    if (end() || alpha(*p)) return text;
    p=saved;
    return NULL;
}
// Direct fields and positions can still use the large-list template
// machinery. Other bounded rows need the actual expression per key.
static bool direct_record_key(const char *item, const char *index) {
    char *saved = p;
    bool direct = index && take(index) && end();
    p = saved;
    if (!direct && take(item) && take(".")) {
        space();
        if (alpha(*p)) {
            while (part(p)) ++p;
            direct = end();
        }
    }
    p = saved;
    return direct;
}
// Use a model field so a panel's first visit follows its keyed row, just
// like child component state. A nested route starts its own search zone.
typedef struct { int node, root, state; } PanelSite;
static PanelSite panel_sites[MAX_NODES];
static int panel_count;
static char *panel_children(int i) {
    Node *n=&nodes[i];
    if (tab_context>=0 || in_repeat || !n->role) return "1";
    // Props and derives preserve literal strings in the compiler's escaped form.
    static const char *literal;
    if (!literal) literal=data_string("tabpanel",8);
    if (!eq(n->role,"\"tabpanel\"") && !eq(n->role,literal)) return "1";
    int root=-1;
    for (int j=n->parent;j>=0;j=nodes[j].parent) {
        if (nodes[j].list_rows) return "1";
        if (root<0 && nodes[j].nav_key) root=j;
    }
    if (root<0 || !nodes[root].nav_back) return "1";
    if (states==MAX_LINES) fail("too many state fields");
    int s=states++;
    field[s]=format("bool s%d;",s);
    init[s]=format("model.s%d=false;",s);
    panel_sites[panel_count++]=(PanelSite){i,root,s};
    return format("model.s%d",s);
}
// As in Web's native_caption.rs, a row of controls and text keeps its
// flex captions. With a taller neighbour, the browser itself centers a
// stretched button's single label. Inspect the row once, after its children.
static bool stretches(const char *align,bool inherited) {
    if (!align) return inherited;
    if (*align!='"' || style_literal(align,"stretch")) return true;
    return inherited && (style_literal(align,"normal") || style_literal(align,"auto"));
}
static void row_captions(int index) {
    const Node *row=&nodes[index];
    if (!web_target || row->kind!=EX_ROW || row->tag) return;
    bool taller=false;
    for (int i=index+1;i<count;++i) {
        const Node *child=&nodes[i];
        if (child->parent!=index || !child->visible) continue;
        if (child->kind==EX_COLUMN || child->kind==EX_ROW || child->instance!=row->instance ||
            (child->tag && (eq(child->tag,"link") || eq(child->tag,"image"))) ||
            child->repeated!=row->repeated) {
            taller=true;
            break;
        }
    }
    if (!taller) return;
    bool stretch=stretches(style_value(row,"align-items"),true);
    for (int i=index+1;i<count;++i) {
        Node *child=&nodes[i];
        if (child->parent==index && child->kind==EX_BUTTON && !child->tag && !child->rich &&
            child->text && !child->flex && !child->width && !child->height &&
            !child->full_height && !child->full_width && stretches(style_value(child,"align-self"),stretch))
            child->tag="stretched-caption";
    }
}

// Keep the native button face while laying out a symbol and title, or
// several caption lines. A changing direction has no fixed alignment axis.
static bool native_caption(Node *n,int child) {
    if (!web_target || n->class_name || n->class_choice || n->button_style || style_value(n,"appearance"))
        return false;
    char *direction=style_value(n,"flex-direction");
    bool symbol=!strncmp(p,"image \"symbol:",14);
    if (!symbol && !(direction && !strncmp(p,"text ",5))) return false;
    Position first=position();
    skip_line();
    bool caption=indent==child && take("text");
    restore(first);
    if (!caption) return false;
    n->tag=direction && *direction!='"' ? "turning-caption" : "button-caption";
    return true;
}

#include "compile-fragments.h"
#include "compile-structure.h"
#include "compile-gesture-check.h"
static void view(int parent, int level, char *visible) {
    enter();
    int locals=-1;
    for (int swipe=-1, outer_row=in_row; indent == level; finish_swipe(swipe),swipe=-1,in_row=outer_row) {
        if (shop_app && take("with style")) {
            need("(");need("color");need("=");char *color=as(expression(0),STRING);need(")");
            int first=count;view(parent,block(level),visible);
            for(int j=first;j<count;++j)if(nodes[j].parent==parent && !nodes[j].color)nodes[j].color=color;
            continue;
        }
        if (take("let")) {
            char *id=name();
            need("=");
            if (locals<0) locals=bound;
            bind(id,expression(0),false);
            next();
            continue;
        }
        if (take("match")) {
            if (shop_app && product_match(parent,level,visible)) continue;
            Match m = match_subject();
            int arm = block(level), saved = bound;
            char *remaining = visible;
            while (indent == arm) {
                char *condition = match_pattern(&m, false);
                char *shown = m.wildcard ? remaining : format("(%s&&%s)", visible, condition);
                view(parent, block(arm), shown);
                bound = saved;
                remaining = format("(%s&&!%s)", remaining, condition);
            }
            match_complete(&m, true);
            continue;
        }
        if (take("for")) {
            in_row=true;
            char *item = name();
            char *index = take(",") ? name() : NULL;
            need("in");
            space();
            // Literal arrays already fit the eager node table. Keep their
            // individual keys available to hosts without a list adapter.
            bool literal_array=*p=='[';
            number_extent=0;
            bool collection=origin.name && take(origin.name);
            bool playlist_list=player && parent>=0 && nodes[parent].list_rows;
            Expr sequence = collection ? origin_sequence() : playlist_list ? look_expression(&playlist_reads,false) : atom();
            int extent=number_extent;
            char *list = sequence.code;
            ListBounds limits = bounds_for(list);
            const char *row_source = limits.projection ? limits.projection : list;
            if (shop_app && catalog_scroll) product_pages(parent, sequence);
            char *predicates[EX_ROWS];
            bool filtered=sequence.type==STACK && take(".");
            if (filtered) {
                if (index) fail("filtered stack views require a key without an index");
                visit_predicates(predicates,list);
            }
            if (collection && !end()) fail("a collection supplies its row key");
            bool implicit_key=collection;
            if (!implicit_key) { need("key"); need("="); }
            if ((duo || (sequence.type==NUMBERS && extent>EX_ROWS && !in_repeat)) &&
                bounded_numeric_rows(sequence, extent, item, index, parent, level, visible)) continue;
            if (sequence.type==RANGE) {
                char *start=p;
                bool direct=take(item) && end();
                p=start;
                if (web_target && parent>=0 && !in_repeat && !index &&
                    project_range(parent,level,item,list,visible,direct,false)) continue;
                if (!direct) {
                    list=format("number_range(%s)",list);
                    sequence=(Expr){NUMBERS,list};
                }
            }
            if (web_target && sequence.type==NUMBERS && !index && !in_repeat && list==editor_list &&
                numeric_editors(parent,level,item,list,visible)) continue;
            if (web_target && sequence.type==NUMBERS && !index && !in_repeat &&
                parent>=0 && parent+1==count && nodes[parent].list_rows &&
                ((nodes[parent].virtualized && !literal_array) || extent>EX_ROWS) &&
                project_range(parent,level,item,list,visible,false,true)) {
                if (extent>projected_extent) projected_extent=extent;
                continue;
            }
            bool records = (sequence.type & ARRAY) && !collection && !direct_record_key(item, index);
            bool ids=id_list(sequence.type);
            if (sequence.type == NUMBERS || sequence.type == BOOLS || records || ids) {
                Type element = records ? (Type)(sequence.type & ~ARRAY) :
                               ids ? list_item(sequence.type) : sequence.type==BOOLS ? BOOL : NUMBER;
                int size = EX_ROWS;
                char *length=ids ? format("(%s)->count",list) : NULL;
                if (records) {
                    if (element < RECORD || (element & OPTIONAL)) fail("expected a list of records");
                    Shape *s = &shapes[element - RECORD];
                    if (s->period) fail("computed keys require bounded rows");
                    if (s->rows) size = s->rows;
                    length = format("json_count(%s)", list);
                } else if (!ids) {
                    if (number_limit) size = number_limit;
                    if (numeric_response && extent==EX_KEYED_ROWS) size=extent;
                    if (!strncmp(list, "((Numbers){.count=", 18)) size = atoi(list + 18);
                    length = format("(%s).count", list);
                }
                if (size < 1 || size > (numeric_response && !records ? EX_KEYED_ROWS : EX_ROWS)) fail("computed keys must fit the view capacity");
                int before=bound, row_root=count, row_state=states;
                Position key_at = position();
                char *keys[EX_KEYED_ROWS];
                for (int j = 0; j < size; ++j) {
                    restore(key_at);
                    char *value = format(records ? "json_item(%s,%d)" : ids ? "list_text(%s,%d)" : "(%s).items[%d]", list, j);
                    bind_iteration(item,(Expr){element,value},index,index?format("%d",j):NULL);
                    Expr key = expression(0);
                    if (!end()) fail("unexpected row key syntax");
                    char *text = key.type == NUMBER ? format("decimal(%s,slot_number(%s))", buffer(), key.code) :
                                 key.type == BOOL ? format("((%s)?\"true\":\"false\")", key.code) : key_text(key);
                    int root = count;
                    char *shown = format("(%s&&%d<%s)", visible, j, length);
                    row_view(parent, block(level), shown, row_source, index);
                    // Re-evaluate retained keys on each commit, including
                    // clock-dependent keys. An absent row has no key to read.
                    keys[j]=format("(%s?%s:NULL)",shown,text);
                    if (count > root) {
                        nodes[root].row_key=keys[j];
                        nodes[root].row_key_type=key.type;
                    }
                    bound = before;
                }
                retain_rows(parent,row_root,row_state,size,keys);
                continue;
            }
            if(sequence.type==INDICES) {
                if(index) fail("expected index sequence");
                index_rows(parent,level,item,sequence,visible);
                continue;
            }
            if (sequence.type==WORDS && index) {
                need(index);
                if (parent<0 || parent+1!=count || templates[parent].sequence)
                    fail("expected list container");
                int slot=template_count++;
                int child=block(level),before=bound;
                bool was=in_repeat;
                in_repeat=true;
                bind(index,(Expr){NUMBER,format("windows[%d].row",slot)},false);
                bind(item,(Expr){STRING,format("row_word(windows[%d].list,windows[%d].row)",slot,slot)},false);
                view(parent,child,format("(%s&&windows[%d].item!=NULL)",visible,slot));
                bound=before;
                in_repeat=was;
                templates[parent]=(Template){format("&(%s)->indices",list),count,-5,slot};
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
                    long rows=strtol(list,NULL,10);
                    if (web_target && rows>EX_ROWS && rows<=MAX_NODES) {
                        repeated_indices(parent,child,item,visible,(int)rows);
                        continue;
                    }
                    if (rows>EX_ROWS || (!web_target && !rows)) fail("range must fit the view capacity");
                    // Parse an empty range once under its false visibility guard.
                    limit=rows ? (int)rows : 1;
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
                bool positional = !implicit_key && index && take(index);
                if (!implicit_key && !positional) {
                    need(item);
                    need(".");
                }
                char *key = implicit_key ? origin.key : positional ? NULL : name();
                Type element = (Type)(sequence.type & ~ARRAY);
                if (element < RECORD || (element & OPTIONAL)) fail("expected a list of records");
                Shape *s = &shapes[element-RECORD];
                int k = 0;
                while (key && k < s->count && !eq(key, s->fields[k])) ++k;
                if (key && (k == s->count || (!stored_text(s->types[k]) && s->types[k] != NUMBER)))
                    fail("key must name a scalar field");
                int child = block(level);
                Position first = position();
                int before = bound;
                int provider_rows = duo ? duo_row_count(element, list) : -1;
                if (provider_rows == 0) {
                    while (indent>=child) skip_line();
                    continue;
                }
                int period=s->period;
                if (collection) {
                    if (parent<0 || !nodes[parent].list_rows || origin.list>=0 || !key || !eq(key,origin.key))
                        fail("expected one list with the collection key");
                    origin.list=parent;
                    period=-4;
                }
                bool projected=mapped_type[element] && !in_repeat && parent>=0 && parent+1==count &&
                               (nodes[parent].list_rows || (web_target && nodes[parent].kind==EX_COLUMN));
                bool fragments=false;
                if (project_column(parent,child,element,s,&fragments)) projected=true;
                // A page can exceed the eager row bound. Keep the last accepted
                // page visible through refreshes of the same request.
                if (modern && !in_repeat && parent>=0 && parent+1==count &&
                    nodes[parent].list_rows && nodes[parent].custom[4]) {
                    for (int j=0;j<resource_count;++j) {
                        ResourceDecl *r=&resources[j];
                        if (r->completion || r->family || r->source->result!=sequence.type) continue;
                        projected=http_members=true;
                        r->prepare=format("resources[%d].member=true;%s",j,r->prepare);
                    }
                }
                if (projected) period=-4;
                if (fieldbook && element==notes.note && parent>=0) {
                    period=-4;
                    nodes[parent].tag="list";
                    nodes[parent].list_rows=true;
                }
                if (modern && (array_sites || chat_history || player || shop_app) && parent>=0 && nodes[parent].list_rows)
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
                    bool previous_fragment=text_fragment;
                    text_fragment=fragments;
                    bind(item,(Expr){element,format("windows[%d].item",slot)},false);
                    if (index) bind(index,(Expr){NUMBER,format("windows[%d].row",slot)},false);
                    int *saved_reads=record_look, outer_scope=look_scope;
                    if (playlist_list) {
                        record_look=&playlist_reads;
                        look_scope=before;
                    }
                    view(parent,child,format("(%s&&windows[%d].item!=NULL)",visible,slot));
                    if (playlist_list) {
                        for (int j=start;j<count;++j) {
                            Node *n=&nodes[j];
                            int reads[]={n->paint_reads,n->class_reads,n->disabled_reads,n->value_reads,n->key_reads};
                            for (int k=0;k<5;++k) if (reads[k]) add_read(NULL,reads[k],BINDING_READ);
                        }
                        record_look=saved_reads;
                        look_scope=outer_scope;
                    }
                    bound=before;
                    in_repeat=was;
                    text_fragment=previous_fragment;
                    if(start==count) fail("empty template");
                    if (fragments && native_model_target) mark_fragments(parent,start);
                    for(int j=start;j<count;++j)
                        if ((period>0 && nodes[j].call) || (j>start && nodes[j].parent==parent && !fragments))
                            fail("expected a single read-only row");
                    if (projected) {
                        projected_rows[parent]=true;
                        char *field=positional ? NULL : format("json_member(windows[%d].item,\"%s\")",slot,key);
                        nodes[start].row_key_type=positional ? NUMBER : s->types[k];
                        nodes[start].row_key=positional ? format("decimal(%s,windows[%d].row)",buffer(),slot) :
                            s->types[k]==NUMBER ? format("decimal(%s,json_num(%s))",buffer(),field) :
                                                  format("json_text(%s)",field);
                    }
                    templates[parent]=(Template){list,count,period,slot};
                    continue;
                }
                int rows = s->rows ? s->rows : EX_ROWS;
                // Materialize bounded, editable rows only for plain containers.
                // Lists use a single rebindable row template above.
                bool large=literal_rows[element]>EX_ROWS;
                if (large && rows<literal_rows[element]) rows=literal_rows[element];
                bool mapped=mapped_type[element] && !s->rows && !large;
                if (mapped) {
                    rows=64;
                    for (int j=0;j<s->count;++j) if (s->types[j]&ARRAY) rows=EX_ROWS;
                    if (in_repeat || record_depth) rows=EX_ROWS;
                }
                if (provider_rows > 0) rows=provider_rows;
                bool fan=caltrain && parent>=0 && nodes[parent].tag && eq(nodes[parent].tag,"canvas");
                if (element==station_type) rows=TRAIN_STOPS;
                if (element==departure_type) rows=fan ? TRAIN_FAN_DEPTH : TRAIN_COUNT;
                if (limits.rows>0) rows=limits.rows;
                if (element==sheet_cell_type) rows=26;
                // Grid rows can include a read-only inner projection. Expand that
                // projection once and repeat the card instructions in a loop.
                bool grid=element==departure_type || (duo && rows>20) ||
                          (shop_app && limits.rows>EX_ECHO_ROWS);
                if (!shop_app && !duo && modern && !in_repeat && parent>=0)
                    for(int j=0;j<nodes[parent].style_count;++j)
                        if (eq(nodes[parent].styles[j].key,"grid-template-columns")) grid=true;
                // The outer resource row binds through windows[], so the
                // generated row loop is still available for its inner labels.
                bool labels=text_fragment && in_repeat;
                if ((rows>EX_ECHO_ROWS && !sheet_app && !caltrain && !mapped) || grid || labels) {
                    if (in_repeat && !labels) fail("nested large record lists are unsupported");
                    text_fragment=false;
                    int start=count, initial_buffers=buffers, initial_lists=lists;
                    in_repeat=row_buffers=true;
                    bind(item,(Expr){element,format("json_item(%s,row)",list)},false);
                    if (index) bind(index,(Expr){NUMBER,"row"},false);
                    row_view(parent, child, format("(%s&&row<json_count(%s))",visible,list), row_source, index);
                    bound=before;
                    row_buffers=false;
                    in_repeat=labels;
                    text_fragment=labels;
                    if (!duo && !grid && lists!=initial_lists) fail("unsupported list allocation in row");
                    for (int m=start;m<count;++m) {
                        Node *child=&nodes[m];
                        if (!grid && child->call) fail("large record list requires read-only rows");
                        if (grid && (child->mask || child->submit || child->mount ||
                            (child->call && (child->event!=PRESS || strstr(child->call,"buf[")))))
                            fail("grid rows expect plain press actions");
                    }
                    if ((grid || large) && !fan) nodes[start].limit_check=list;
                    int size=count-start;
                    if (!size || size>(MAX_NODES-start)/rows) fail("too many row nodes");
                    repeats[start]=(Repeat){start,size,rows,buffers-initial_buffers};
                    count=start+size*rows;
                    buffers+=(rows-1)*(buffers-initial_buffers);
                    if (buffers>(duo?16384:4096)) fail("too many string operations");
                    continue;
                }
                int row_root=count, row_state=states;
                char *keys[EX_ROWS]={0};
                for (int j = 0; j < rows; ++j) {
                    restore(first);
                    Expr row={element,format("json_item(%s,%d)", list, j)};
                    if (limits.nested && j<limits.rows) record_bound(row.code,limits.nested[j]);
                    bind_iteration(item,row,index,index?format("%d",j):NULL);
                    char *shown=format("(%s&&%d<json_count(%s))",visible,j,list);
                    ++record_depth;
                    row_view(parent, child, shown, row_source, index);
                    --record_depth;
                    if (key && states>row_state) {
                        if (rows>EX_ROWS) fail("too many stateful record rows");
                        char *field=format("json_member(%s,\"%s\")",row.code,key);
                        char *text=stored_text(s->types[k]) ? format("json_text(%s)",field) :
                            format("decimal(%s,slot_number(json_num(%s)))",buffer(),field);
                        keys[j]=format("(%s?%s:NULL)",shown,text);
                    }
                    bound = before;
                }
                if ((mapped || large) && count>row_root) {
                    nodes[row_root].limit_check=list;
                    nodes[row_root].row_limit=rows;
                }
                if (key) retain_rows(parent,row_root,row_state,rows,keys);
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
                if (!filtered && !caltrain && !tabs && !index && screen_templates(parent, first.indent, item, list, visible))
                    continue;
                // A keyed navigation page projects only the current visit. A
                // history list without a navigation key displays all visits.
                bool page = !filtered && !tabs && (duo || caltrain || keyed_visit());
                // A keyed page inside an unkeyed outlet paints the stack in
                // order. Share one template across visits, including its rows.
                if (web_target && page && parent>=0 && nodes[parent].nav_back &&
                    !nodes[parent].nav_key && !in_repeat && !index && eq(list,active_stack)) {
                    int start=count, first_buffer=buffers;
                    in_repeat=row_buffers=true;
                    bind(item,(Expr){ENTRY,format("nav_frame(%s,row)",list)},false);
                    view(parent,first.indent,format("(%s&&row<(%s)->count)",visible,list));
                    bound=saved;
                    in_repeat=row_buffers=false;
                    for (int k=start; k<count; ++k) {
                        Node *n=&nodes[k];
                        if (n->mask || n->submit || n->mount || repeats[k].rows || templates[k].sequence ||
                            (n->call && (n->event!=PRESS || strstr(n->call,"buf["))))
                            fail("stack frames expect stateless views and plain press actions");
                    }
                    int size=count-start, scratch=buffers-first_buffer;
                    if (!size || size>(MAX_NODES-start)/EX_ROWS) fail("too many route nodes");
                    if (scratch>(4096-first_buffer)/EX_ROWS) fail("too many route bindings");
                    repeats[start]=(Repeat){start,size,EX_ROWS,scratch};
                    count=start+size*EX_ROWS;
                    buffers=first_buffer+scratch*EX_ROWS;
                    continue;
                }
                bool panel=web_target && page && tab_context>=0 && !eq(list,active_stack);
                bool keep=panel && !index && retained_root();
                int limit = keep?2:duo?1:tabs ? tab_count : page ? 1 : EX_ROWS;
                for (int j = 0; j < limit; ++j) {
                    restore(first);
                    char *show = visible;
                    char *at = format("%d", j);
                    if (tabs) {
                        tab_context = duo?-1:j;
                        bind(item, (Expr){TAB, duo?active_stack:format("(&model.tabs[%d])", j)}, false);
                    } else {
                        if (page) {
                            if (!keep || j) at = format("((%s)->count-1)", list);
                            if(!eq(list,active_stack)) show = format("(%s&&%s==%s)", visible, list, active_stack);
                        } else show = format("(%s&&%d<(%s)->count)", visible, j, list);
                        if (filtered) show=format("(%s&&(%s))",show,predicates[j]);
                        bind(item, (Expr){ENTRY, filtered ? format("nav_frame(%s,%s)",list,at) :
                            format("(&(%s)->entries[%s])", list, at)}, false);
                    }
                    if (index) bind(index, (Expr){NUMBER, at}, false);
                    const char *previous_stack=duo_stack;
                    if (duo && page) duo_stack=list;
                    if (panel) tab_page(parent,first.indent,
                        keep && j ? format("(%s&&%s->count>1)",visible,list) : visible,list,keep && !j);
                    else view(parent, first.indent, show);
                    duo_stack=previous_stack;
                    bound = saved;
                    tab_context = previous_tab;
                }
                continue;
            }
            as(sequence, LIST);
            bool keyed = !index || (modern && take(item));
            char *dynamic_key=NULL;
            Type key_type=STRING;
            if (!index) {
                space();
                if (digit(*p)) {
                    int key=integer();
                    key_type=NUMBER;
                    dynamic_key=format("\"%d\"",key);
                } else if (*p==96) {
                    int outer=bound;
                    bind_iteration(item,(Expr){STRING,format("list_text(%s,0)",list)},NULL,NULL);
                    dynamic_key=as(atom(),STRING);
                    bound=outer;
                } else need(item);
            }
            if (!keyed) need(index);
            int first = block(level);
            char *start = p, *after = cursor;
            int saved_line = line, saved = bound;
            // The index is the key. Each host can retain controls and focus
            // across appends without a platform-specific reconciliation loop.
            int repetitions=limits.rows>0 ? limits.rows : duo ? 3 : sheet_app ? 26 : EX_ROWS;
            if (dynamic_key && repetitions!=1)fail("expected singleton for dynamic key");
            int row_root=count, row_state=states;
            char *keys[EX_ROWS]={0};
            for (int i = 0; i < repetitions; ++i) {
                p = start;
                cursor = after;
                indent = first;
                line = saved_line;
                bind_iteration(item,(Expr){STRING,format("list_text(%s,%d)",list,i)},
                               index,index?format("%d",i):NULL);
                int root=count;
                row_view(parent, first, format("(%s&&%d<(%s)->count)", visible, i, list), row_source, index);
                if (keyed && count>root) {
                    nodes[root].row_key_type=key_type;
                    nodes[root].row_key=dynamic_key?dynamic_key:format("list_text(%s,%d)", list,i);
                    if (i<EX_ROWS) keys[i]=format("(%s&&%d<(%s)->count?%s:NULL)",visible,i,list,nodes[root].row_key);
                }
                bound = saved;
            }
            if (keyed && states > row_state && repetitions > EX_ROWS) fail("too many stateful string rows");
            if (keyed) retain_rows(parent,row_root,row_state,repetitions,keys);
            continue;
        }
        if (take("if")) {
            if (check_only && parent<0) fail("lower-root-region: wrap the root condition in a container");
            char *remaining = visible;
            for (;;) {
                char *cond = as(expression(0), BOOL);
                int arm=block(level);
                if ((!check_only || parent<0) && (eq(cond,"0") || eq(remaining,"0"))) {
                    while(indent>=arm) skip_line();
                } else view(parent,arm,eq(cond,"1")?remaining:format("(%s&&%s)", remaining, cond));
                if (indent != level) break;
                bool elif=take("elif");
                if (!elif && !take("else")) break;
                if (eq(cond,"1"))remaining="0";
                else if(!eq(remaining,"0") && !eq(cond,"0")) remaining = format("(%s&&!%s)", remaining, cond);
                bool legacy=!elif && take("if");
                if (legacy && check_only) fail("syntax-legacy-else-if: use elif");
                if (!elif && !legacy) {
                    int fallback=block(level);
                    if(eq(remaining,"0") && (!check_only || parent<0)){while(indent>=fallback)skip_line();}
                    else view(parent,fallback,remaining);
                    break;
                }
            }
            continue;
        }
        char *tag = name();
        if (web_target && eq(tag,"a")) tag="link";
        if (browser_module && eq(tag, browser_module)) tag = "reference-page";
        if (eq(tag,"outlet") && router) {
            render_outlet(parent,level,visible);
            continue;
        }
        if (eq(tag,"head")) {
            document_head(parent,level,visible);
            continue;
        }
        if (eq(tag, "children")) {
            children(parent, level, visible);
            continue;
        }
        if (isupper((unsigned char)*tag) && take("(")) {
            component(parent, level, visible, tag,NULL);
            continue;
        }
        if (count == MAX_NODES) fail("too many nodes");
        if (parent == -1 && count) fail("expected a single view root");
        int index = count++;
        Node *n = &nodes[index];
        n->source_tag=tag;
        n->source_line=line;
        n->parent = parent;
        n->visible = visible;
        n->instance=instance; n->repeated=in_row;
        const char *container=parent>=0 && nodes[parent].tag ? nodes[parent].tag : "";
        bool suggestion=eq(container,"datalist");
        if (suggestion && !eq(tag,"option")) fail("a datalist holds options");
        if ((eq(container,"select") || eq(container,"optgroup")) &&
            !eq(tag,"option") && !eq(tag,"optgroup")) fail("expected an option");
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
        } else if (web_target && caltrain && eq(tag, "iframe")) {
            n->kind = EX_COLUMN;
            n->tag = tag;
        } else if (eq(tag,"canvas") && (caltrain || meter_used || test_oracle || android_canvas() || declares_terminal())) {
            n->kind=EX_COLUMN;
            n->tag=tag;
        } else if (canvas_used && eq(tag,"canvas")) {
            n->kind=EX_COLUMN;
            n->tag=tag;
            char *saved=p;
            p="\"assets/tile.png\"";
            n->asset=asset_decl(0);
            p=saved;
        } else if (eq(tag,"video") || eq(tag,"audio")) {
            if (check_only && eq(target,"windows")) fail("Windows does not show `Video` yet.");
            if (check_only && eq(tag,"audio") && (eq(target,"macos") || eq(target,"linux")))
                fail("%s host does not admit node.Audio",target);
            n->kind=EX_COLUMN;
            n->tag=tag;
            has_video=true;
            if (player || in_row) {
                int j=n->style_count++;
                n->styles[j].key="playback";
                // Hosts reload the same source when the keyed media subtree changes.
                n->styles[j].value=format("(nodes[%d].row_key?nodes[%d].row_key:ex_row_key(nodes[%d].parent))",
                                          index,index,index);
            }
            collect_video_literal();
            n->text=as(atom(),STRING);
            if (web_target && !player && eq(tag,"video")) collect_video_writes(n->text);
        } else if (eq(tag,"image")) {
            n->kind=EX_COLUMN;
            n->tag=tag;
            space();
            if (web_target && (*p != '"' || !strncmp(p,"\"/",2) || !strncmp(p,"\"app:/",6))) {
                n->text=web_image_source();
            } else if (modern && target && (apple_target || eq(target,"android")) &&
                       (*p!='"' || !strncmp(p,"\"/",2))) {
                // Keep URLs opaque. Only literal assets/ names below can open files.
                bool check_image=check_only && eq(target,"android");
                if (check_image) { mode_count=0; checking_choices=reading_mode=true; }
                n->text=as(atom(),STRING);
                if (check_image) { checking_choices=reading_mode=false; check_android_image(n->text); }
            } else if(modern && (*p=='(' || !strncmp(p,"\"https://",9) || !strncmp(p,"\"http://127.0.0.1:",18))) {
                n->text=as(atom(),STRING);
            }else if(!strncmp(p,"\"symbol:",8)){n->text=string();n->icon=n->text;if(web_target)image_symbol(n->icon);}
            else if((album_used || canvas_used || chat_history || files_app || shop_app) && *p!='"')n->text=as(atom(),STRING);
            else{n->asset=asset_decl(false);n->text=string();}
        } else if ((input_shape && eq(tag,"live-video")) || page_tag(tag) || (frame_module && eq(tag,"camera-preview")) || (crop_type && eq(tag,"badge-preview")) || (label_module && eq(tag,"item-label")) || (camera_module && eq(tag,"camera-box"))) {
            n->tag=tag;
            n->kind=EX_COLUMN;
        } else if ((duo && !strncmp(tag,"guide-",6)) || (item_entry && eq(tag,"item-entry")) || eq(tag,"article") || eq(tag,"aside") || eq(tag,"nav") || eq(tag,"table") || eq(tag,"caption") ||
                   eq(tag,"thead") || eq(tag,"tbody") || eq(tag,"tr") || eq(tag,"th") || eq(tag,"td") ||
                   eq(tag,"fieldset") || (web_target && (eq(tag,"legend") || eq(tag,"datalist") ||
                   eq(tag,"details") || eq(tag,"summary"))) || eq(tag,"label") || eq(tag,"dl") || eq(tag,"dt") || eq(tag,"dd") ||
                   (remote_section && (eq(tag,"remote-surface") || eq(tag,"widget-surface"))) ||
                   eq(tag,"section") || eq(tag,"link") || eq(tag,"hr") || eq(tag,"box") || eq(tag, "list") || eq(tag, "select") || eq(tag, "header") || eq(tag,"footer") || eq(tag,"progress") ||
            eq(tag, "dialog") || eq(tag, "scroll") || eq(tag, "exact-swatch") || (map_import && eq(tag,"exact-map")) ||
            eq(tag, "view") || eq(tag, "main")) {
            n->kind = EX_COLUMN;
            n->tag = tag;
            n->list_rows = eq(tag,"list");
            if (eq(tag,"link") || (web_target && eq(tag,"summary"))) {
                space();
                if (*p=='"' || *p=='`') {
                    n->kind=EX_TEXT;
                    n->text=as(atom(),STRING);
                }
            }
            if (eq(tag, "dialog")) {
                presentation = true;
                n->visible = format("(%s&&model.dialog==%d)",visible,index+1);
            }
        } else if (eq(tag,"optgroup")) {
            if (!eq(container,"select")) fail("optgroup outside select");
            n->kind=EX_COLUMN;
            n->tag=tag;
        } else if (eq(tag,"option")) {
            if (!suggestion && !eq(container,"select") && !eq(container,"optgroup")) fail("option outside select or datalist");
            n->kind=EX_TEXT;
            n->tag=tag;
            space();
            char *save=p;
            if (alpha(*p)) name();
            bool attribute=save!=p && take("=");
            p=save;
            if (!attribute && !end()) n->text=as(atom(),STRING);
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
            n->is_heading = tag[0] == 'h';
            if (n->is_heading) n->heading = tag[1] - '0';
            space();
            const char *name_end=p;
            while(part(name_end))++name_end;
            while(*name_end==' ')++name_end;
            if(eq(tag,"text") && (end() || (*name_end=='=' && name_end[1]!='='))){
                n->kind=EX_COLUMN;
                n->tag="paragraph";
            }else{
                n->kind = EX_TEXT;
                char *copy=long_page_text();
                n->text=copy ? copy : scalar_text(expression(0));
            }
        } else if (eq(tag, "button")) {
            n->kind = EX_BUTTON;
            space();
            bool title = *p == '"' || *p == '`' || *p == '(' || digit(*p) || (*p == '-' && digit(p[1]));
            if (alpha(*p)) {
                char *at = p, *word = name();
                title = *p == '.' || (!take("=") && !eq(word,"autofocus") && !eq(word,"inert"));
                p = at;
            }
            if (title) n->text = scalar_text(atom());
        } else
            fail("unsupported tag '%s'", tag);
        int node_line=line;
        view_attributes(n,level);
        if (eq(tag,"datalist")) {
            char id[CAP];
            if (!decoded_bytes(n->dom_id,id) || !*id) fail("a datalist needs a literal id");
        }
        check_choices(n,tag,container);
        if (eq(tag,"option")) {
            // Both the accessible name and implicit value join lines with a space.
            int child=indent;
            for (int k=n->text!=NULL; k<2 && child>level && indent==child; ++k) {
                need("text");
                char *line=as(expression(0),STRING);
                if (!end()) fail("expected plain option text");
                if (k && suggestion) fail("a datalist option has one line");
                if (k && !n->option) fail("lower-option-value: a two-line option needs a value");
                if (k && web_target) {
                    Node *menu=&nodes[eq(container,"optgroup") ? nodes[parent].parent : parent];
                    if (!style_value(menu,"option-lines")) put_style(menu,"option-lines","\"true\"");
                }
                n->text=k ? concat(concat(n->text,web_target ? "\"\\t\\n\"" : "\" \""),line) : line;
                next();
            }
            if (suggestion && !n->text && n->option) n->text="\"\"";
            if (!n->text) fail("missing option text");
            if (!n->option) n->option=format("option_value(%s,%s)",buffer(),n->text);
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
        if (web_target && !n->svg && !eq(tag,"link") && !eq(container,"paragraph") &&
            !eq(container,"strong") && !eq(container,"em") && style_value(n,"href"))
            fail("web.static-required: A link handler needs anchor projection");
        if (modern && router && n->tag && eq(n->tag,"link") && !n->call) {
            for (int k=0;k<n->style_count;++k) {
                if (!eq(n->styles[k].key,"href")) continue;
                char *url=n->styles[k].value;
                if (strncmp(url,"nav_path(",9) && strncmp(url,"nav_relative(",13) && strncmp(url,"join(",5) &&
                    (strncmp(url,"\"\\057",5) || !strncmp(url+5,"\\057",4))) continue;
                n->event=PRESS;
                // A link keeps the visit it leaves. A cold open rebuilds the parent chain.
                n->call=navigate_call ? format("return dispatch(-2,%s);",url) :
                    format("return nav_apply(route_table,&pending.nav,pending.tabs,NAV_GO,%s);",url);
            }
        }
        for (int child=index, k=parent; k>=0; child=k,k=nodes[k].parent) {
            Node *outer=&nodes[k];
            if (outer->tag && eq(outer->tag,"fieldset") && outer->disabled) {
                if (first_legend(k,child)) continue;
                // Inherited button state belongs to the fieldset in the DOM.
                if (web_target && !n->disabled && n->kind==EX_BUTTON)
                    put_style(n,"fieldDisabled","\"true\"");
                n->disabled=n->disabled ? format("(%s||%s)",outer->disabled,n->disabled) : outer->disabled;
                break;
            }
        }
        // A bound dialog remains mounted while the browser delivers close.
        if (n->dialog_binding) n->visible=visible;
        check_attrs(n);
        check_gesture_spec(n);
        if (check_only) check_target_node(n,node_line);
        if (n->delete_call && delete_row(n)) {
            swipe=index;
            index=begin_swipe(swipe);
            n=&nodes[index];
        }
        if (n->kind == EX_BUTTON && n->text && indent>level) {
            n->rich=true;
            view(index,indent,"1");
            continue;
        }
        if (n->kind == EX_BUTTON && !n->text) {
            if (indent <= level && n->label) {
                n->rich=true;
                continue;
            }
            if (indent <= level) fail("missing button title");
            int child = indent;
            if ((web_target && isupper((unsigned char)*p)) || !strncmp(p,"if ",3) || caltrain || shop_app ||
                    sheet_app || fieldbook || !strncmp(p, "svg ", 4) || !strncmp(p, "column", 6) ||
                    !strncmp(p, "row", 3) || !strncmp(p,"box ",4) || !strncmp(p,"view ",5) || button_image_child()) {
                n->rich = true;
                view(index, child, "1");
                continue;
            }
            if (!duo && native_caption(n,child)) {
                view(index,child,"1");
                continue;
            }
            if (duo && !strncmp(p,"image \"symbol:",14)) {
                need("image");n->icon=string();next();if(indent<=level)continue;
            } else if (take("image")) {
                space();
                if (strncmp(p,"\"symbol:",8)) fail("expected a symbolic button image");
                n->icon=string();
                if (web_target) image_symbol(n->icon);
                if(take("aria-hidden")) {need("=");need("true");}
                next();
                if (indent <= level) continue;
                if (indent != child) fail("expected a title beside the image");
            }
            Position title=position();
            need("text");
            n->text = scalar_text(expression(0));
            n->collapsed_caption=true;
            if (!end() && strncmp(p,"testId",6)) {
                n->text=NULL;
                n->collapsed_caption=false;
                n->rich=true;
                restore(title);
                view(index,child,"1");
                continue;
            }
            if (take("testId")) {
                need("=");
                n->label_id = as(atom(), STRING);
            }
            next();
            if (indent == child || ((!target || web_target) && n->label_id)) {
                n->text=NULL;
                n->collapsed_caption=false;
                n->label_id=NULL;
                // Keep separately identified and multi-node labels as child nodes. A plain button keeps
                // browser chrome and centers all visible parts of its title.
                n->rich=styled_caption(n);
                if (!n->rich) {
                    put_style(n,"display","\"flex\"");
                    put_style(n,"align-items","\"center\"");
                    put_style(n,"justify-content","\"center\"");
                }
                restore(title);
                view(index, child, "1");
                continue;
            }
        }
        if (indent > level) {
            if (n->kind != EX_ROW && n->kind != EX_COLUMN) fail("unexpected children under '%s'", tag);
            view(index, indent, panel_children(index));
            row_captions(index);
        }
        if (eq(tag,"details")) check_disclosure(index);
    }
    if (locals>=0) bound=locals;
    if (depth==1 && parent<0) wire_route_tabs();
    --depth;
}

// The host sends the concrete index. Recover the same row used while
// rendering, including after a refresh changes a card's button or name.
static void emit_repeat_calls(bool focus) {
    for (int i=0; i<count; ++i) {
        Repeat group=repeats[i];
        if (!group.rows) continue;
        bool any=false;
        for (int j=0; j<group.size; ++j) {
            Node *n=nodes+i+j;
            if (focus ? n->focused || n->blurred : n->call!=NULL) any=true;
        }
        if (!any) continue;
        printf("if(i>=%d && i<%d){int row=(i-%d)/%d;(void)row;\n",
               i,i+group.rows*group.size,i,group.size);
        if (group.buffers) printf("[[maybe_unused]] char (*row_buf)[CAP]=buf+row*%d;\n",group.buffers);
        if (editors[i].list)
            printf("editor_row=(i-%d)/%d;editor_slot=model.editors[%d].slot[editor_row];\n",i,group.size,editors[i].index);
        printf("switch((i-%d)%%%d){\n",i,group.size);
        for (int j=0; j<group.size; ++j) {
            if (focus) emit_focus_case(j,nodes+i+j);
            else if (nodes[i+j].call) printf("case %d: %s return 1;\n",j,nodes[i+j].call);
        }
        puts("}return 0;}");
    }
}
