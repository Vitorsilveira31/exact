// Nested keyed lists are part of their owning row, including their key tables.
static void emit_row_match(RowSet *r) {
    puts("{ static const RowField fields[]={");
    for (int i=r->first;i<r->first+r->count*r->stride;++i) {
        for (int j=0;j<r->id;++j) if (row_sets[j].first==i)
            printf("{&model.keys%d,sizeof model.keys%d},\n",j,j);
        if (mounts[i].end) printf("{&model.mounted%d,sizeof model.mounted%d},\n",i,i);
        printf("{&model.s%d,sizeof model.s%d},\n",i,i);
    }
    printf("}; match_rows(model.keys%d,(const char *const[]){\n",r->id);
    for (int j=0;j<r->count;++j) {
        if (r->parent>=0) printf("%s ?",member_parent(r->parent));
        printf("%s%s,\n",r->keys[j],r->parent>=0 ? ":NULL" : "");
    }
    printf("},%d,fields,sizeof fields/sizeof *fields/%d); }\n",r->count,r->count);
}
#include "compile-cldr.h"
#include "compile-event-streams.h"
#include "compile-hints.h"
#include "compile-local-resource.h"
// Forward references are legal. Only check a literal target after all
// views have expanded. Dynamic IDs are resolved by the host at delivery.
static bool scroll_target(ScrollTarget target) {
    for (int i=0;i<count;++i) {
        Node *n=&nodes[i];
        if (!n->virtualized || !n->dom_id || !n->tag || !eq(n->tag,"list")) continue;
        if (*n->dom_id=='"' && !eq(n->dom_id,target.id)) continue;
        if (!target.nested) return true;
        for (int j=i;j>=0;j=nodes[j].parent) if (nodes[j].row_key) return true;
    }
    return false;
}
// web/src/visit_writes.rs classifies individual autocomplete tokens.
static bool credential_field(const Node *n) {
    const char *type=style_value(n,"type"), *autocomplete=style_value(n,"autocomplete");
    if (type && (style_literal(type,"password") || *type!='"')) return true;
    if (!autocomplete) return false;
    char text[CAP];
    if (!decoded_bytes(autocomplete,text)) return true;
    for (char *p=text;*p;++p) *p=(char)tolower((unsigned char)*p);
    for (char *s=text;*s;) {
        s+=strspn(s," \t\n\r\f");
        char *end=s+strcspn(s," \t\n\r\f");
        if (*end) *end++=0;
        if (!strncmp(s,"cc-",3) || eq(s,"one-time-code") ||
            eq(s,"new-password") || eq(s,"current-password")) return true;
        s=end;
    }
    return false;
}
// Datalist references are local to a component and may point forward.
// The native HTML list attribute needs one unambiguous document id.
static void check_suggestions(void) {
    for (int i=0;i<count;++i) {
        const Node *field=&nodes[i];
        const char *id=style_value(field,"list");
        if (!id) continue;
        if (field->kind!=EX_INPUT) fail("expected a text or range input with list");
        const char *type=style_value(field,"type");
        if (type && !style_literal(type,"text") && !style_literal(type,"search") &&
            !style_literal(type,"email") && !style_literal(type,"number") && !style_literal(type,"range"))
            fail("expected a text or range input with list");
        bool found=false;
        for (int j=0;j<count;++j) {
            const Node *target=&nodes[j];
            if (!target->dom_id || !eq(target->dom_id,id)) continue;
            if (found || target->instance!=field->instance || !target->tag || !eq(target->tag,"datalist"))
                fail("expected a unique datalist id in the same component");
            found=true;
        }
        if (!found) fail("missing datalist for input");
    }
}

static bool credential_url(int index) {
    const Node *field=&nodes[index];
    for (int j=field->parent;j>=0;j=nodes[j].parent) {
        const char *arg=nodes[j].change_arg;
        if (arg && reads_name(address_reads,arg)) return true;
    }
    // A virtual list may deliver a key computed from a password binding.
    // Check whether a scroll listener uses that event in an address.
    static unsigned pass;
    for (int j=-1;j<count;++j) {
        int reads=address_reads;
        if (j>=0) {
            if (!nodes[j].key_reads || !nodes[j].scroll_arg ||
                !reads_name(address_reads,nodes[j].scroll_arg)) continue;
            reads=nodes[j].key_reads;
        }
        if ((field->bound_value && reads_name(reads,field->bound_value)) ||
            field_dependency(field->value_reads,reads,++pass)) return true;
    }
    return false;
}

// A constant component prop can occur inside a template. Accept only
// literal bytes and their concatenations, never a state or a row variable.
static bool dialog_piece(const char **code,char *text,int *used,int depth) {
    if (depth>MAX_DEPTH) return false;
    const char *s=*code;
    if (!strncmp(s,"join(",5)) {
        s+=5;
        if (!strncmp(s,"row_",4)) s+=4;
        if (strncmp(s,"buf[",4)) return false;
        s+=4;
        if (!digit(*s)) return false;
        while (digit(*s)) ++s;
        if (*s++!=']' || *s++!=',' || !dialog_piece(&s,text,used,depth+1) ||
            *s++!=',' || !dialog_piece(&s,text,used,depth+1) || *s++!=')') return false;
    } else {
        if (*s++!='"') return false;
        while (*s=='\\') {
            ++s;
            unsigned byte=0;
            for (int i=0;i<3;++i) {
                if (*s<'0' || *s>'7') return false;
                byte=byte*8+(*s++-'0');
            }
            if (!byte || *used>=CAP-1) return false;
            text[(*used)++]=(char)byte;
        }
        if (*s++!='"') return false;
    }
    *code=s;
    return true;
}
static bool dialog_literal(const char *code,char *text) {
    int used=0;
    if (!code || !dialog_piece(&code,text,&used,0) || *code || !used) return false;
    text[used]=0;
    return true;
}
#include "compile-dialog-names.h"
#include "compile-glyphs.h"

// Only a bound handler makes a showModal target a static requirement.
// Repeated rows have scoped dialog ids. Mounted references are resolved
// after the browser has committed the current layout instead.
static void check_dialog_copies(void) {
    const Json *mounted=json_member(manifest,"web_mounted_references");
    if (mounted && mounted->kind==J_BOOL && mounted->number) return;
    for (int j=0;j<modal_count;++j) {
        ModalCommand cmd=modal_commands[j];
        char target[CAP],id[CAP];
        if (!dialog_literal(cmd.id,target)) continue;
        for (int i=0;i<count;++i) {
            const Node *source=&nodes[i];
            if (source->press_action!=cmd.action+1 || source->repeated) continue;
            bool own=false,other=false;
            for (int k=0;k<count;++k) {
                const Node *dialog=&nodes[k];
                if (!dialog->tag || !eq(dialog->tag,"dialog") || dialog->repeated ||
                    !dialog_literal(dialog->dom_id,id) || !eq(id,target)) continue;
                if (dialog->instance==source->instance) own=true;
                else other=true;
            }
            if (own && other) {
                line=cmd.line;
                fail("error[web.static-required] browser Command showModal target \"%s\" "
                     "is shared by more than one dialog copy. Give each copy a distinct id.",target);
            }
        }
    }
}

// web/src/routes.rs requires visit history for local state across tabs.
// Only bindings in the view make an action reachable. Restrict the check
// to passive layouts and leave live session readers on their own path.
static bool passive_tabs(void) {
    if (tab_count<2 || panel_count || task_count || resource_count || mutation_count ||
        provider_count || viewport_used || clock_used || language_count || canvas_used || split_width ||
        navigate_call || back_call || effects_used || scheme_used || (stack_read && depth_read)) return false;
    for (int i=0;i<states;++i) if (saved_stacks[i]) return false;
    for (int i=0;i<count;++i) {
        const Node *n=&nodes[i];
        if ((n->kind!=EX_COLUMN && n->kind!=EX_ROW && n->kind!=EX_TEXT) ||
            n->call || n->mask || n->release_mask || n->mount ||
            n->change || n->submit || n->focused || n->blurred || n->on_cancel || n->on_close ||
            n->drop || n->gesture || n->loaded || n->delete_call || style_value(n,"href") ||
            style_value(n,"document") || style_value(n,"scrollTop") || style_value(n,"scrollLeft")) return false;
    }
    return true;
}

// Publish only on an accepted turn. Zero cancels a write, while -1
// drops a closing component's observer without aborting its transport.
static void publish_sources(void) {
    publish_contexts();
    puts("if(!overflow) for(int i=0;i<EX_SOURCES;++i) { source_publish(&resources[i],&sequence);"
         "model.refresh[i]=0; }");
    for (int i=0;i<resource_count;++i) {
        int j=resources[i].completion-1;
        if (j<0 || !mutations[j].visible) continue;
        if (mutations[j].parallel_id) {
            printf("if(!overflow && !model.observing[%d]) parallel_detach(&model.parallel[%d]);\n",
                   j,mutations[j].parallel_id-1);
            continue;
        }
        printf("if(!overflow && !model.replies[%d].pending && resources[%d].token>0)"
               " resources[%d].token=model.observing[%d]?0:-1;\n",j,i,i,j);
    }
}
// A state guard runs before projection. A derive needs the first pass,
// then a redirect must recompute any reads of top(nav) for its new visit.
static void emit_guard(bool derived) {
    const char *test=guard_test;
    if (guard_sources) {
        // Keep the last label during sign-out. Discard any older read
        // before publishing the turn so it cannot admit a visit.
        puts("bool authorized=model.checked_id==model.reset_id;"
             "for (int i=0;i<EX_SOURCES;++i) if (EX_SESSION_READS & (1u<<i)) {"
             "Resource *r=&resources[i];"
             "if (model.checked_id!=model.reset_id) {r->token=0;r->changed=false;}"
             "if (!source_current(r)) authorized=false;}");
        test=format("authorized&&(%s)",guard_test);
    }
    printf("if(%s!(%s)&&equal(nav_top(%s)->name,\"%s\")) {",
           derived?"!redirected&&":"",test,active_stack,guard_route->name);
    const char *target=guard_redirect->pattern;
    if (route_query(guard_redirect,"next")) {
        printf("char target[CAP]; nav_path(target,route_table,\"%s\",(const char*[]){NULL},"
               "(const char*[]){\"next\",nav_top(%s)->location,NULL});",guard_target,active_stack);
        target="target";
    }
    const char *op=tabbed || guard_route->parent<0 ? "NAV_OPEN" : "NAV_REPLACE";
    printf("%snav_apply(route_table,&model.nav,model.tabs,%s,%s)%s}\n",
           derived?"if(":"",op,target,derived?") { redirected=true;goto project; }":";");
}

static void emit_mac_window(void) {
    const Json *host = json_member(manifest, "host");
    const Json *window = json_member(json_member(host, "macos"), "window");
    const char *keys[] = {"width", "height", "minWidth", "minHeight"};
    double size[] = {900, 640, 320, 240};
    for (int i = 0; i < 4; ++i) {
        const Json *value = json_member(window, keys[i]);
        if (value && value->kind == J_NUMBER) size[i] = value->number;
        if (!(size[i] > 0 && size[i] <= DBL_MAX))
            fail("host.macos.window.%s must be finite and positive in app.json", keys[i]);
    }
    if (size[2] > size[0] || size[3] > size[1])
        fail("host.macos.window minimum size exceeds its opening size in app.json");
    printf("#define EX_MAC_WINDOW %.17g,%.17g,%.17g,%.17g\n", size[0], size[1], size[2], size[3]);
}

static void emit_apple_features(void) {
    bool images = false, text = false, colors = false, rich = false;
    bool horizontal = false, buttons = false, dynamic = false;
    for (int i = 0; i < count; ++i) {
        const Node *n = &nodes[i];
        images |= n->icon || swipe_tag(n, "image");
        colors |= n->color != NULL;
        buttons |= n->kind == EX_BUTTON;
        for (int d = 0; d < 6; ++d) dynamic |= n->dimensions[d] != NULL;
        rich |= n->rich;
        text |= n->heading || n->tabular || n->font_size || n->dimensions[2] || n->font ||
                style_value(n, "font-weight");
        if (!swipe_tag(n, "scroll") || !horizontal_overflow(n)) continue;
        printf("%s%d", horizontal ? "," : "#define EX_APPLE_HORIZONTAL ", i);
        horizontal = true;
    }
    if (horizontal) putchar('\n');
    if (images) puts("#define EX_APPLE_IMAGES 1");
    if (buttons) puts("#define EX_APPLE_BUTTONS 1");
    if (dynamic) puts("#define EX_APPLE_DYNAMIC 1");
    if (colors) puts("#define EX_APPLE_COLORS 1");
    if (rich) puts("#define EX_APPLE_RICH 1");
    if (text) puts("#define EX_APPLE_TEXT 1");
    if (viewport_used) puts("#define EX_APPLE_VIEWPORT 1");
    static const char *const properties[][2] = {
        {"opacity", "OPACITY"}, {"font-weight", "WEIGHT"}, {"line-clamp", "CLAMP"},
        {"appearance", "APPEARANCE"}, {"align-items", "ALIGN"}, {"padding-left", "LEFT"},
        {"padding-right", "RIGHT"},
    };
    for (size_t j = 0; j < sizeof properties / sizeof *properties; ++j) {
        for (int i = 0; i < count; ++i) {
            if (!style_value(&nodes[i], properties[j][0])) continue;
            printf("#define EX_APPLE_%s \"%s\"\n", properties[j][1], properties[j][0]);
            break;
        }
    }
}

static void emit_post_stream(void) {
    const Json *posts=json_member(manifest,"ndjson_posts");
    if (!posts) return;
    if (!local_chat) fail("ndjson_posts must name a declared source");
    const Json *row=posts->first;
    Binding *gate=lookup(json_text(json_member(row,"gate")));
    if (!gate || !gate->writable || gate->value.type!=BOOL)
        fail("ndjson_posts needs a boolean root state for gate");
    Action *opened=find_action((char *)json_text(json_member(row,"on_open")));
    Action *append=find_action((char *)json_text(json_member(row,"on_record")));
    if (!opened || opened->count || !append || append->count!=1 || append->types[0]!=local_chat->result)
        fail("ndjson_posts needs on_open() and on_record(reply)");
    int slot=-1;
    for (int i=0;i<resource_count;++i) {
        if (resources[i].source!=local_chat) continue;
        int m=resources[i].completion-1;
        if (slot>=0 || m<0 || mutations[m].queue || mutations[m].parallel)
            fail("ndjson_posts requires a single unbuffered mutation");
        slot=i;
    }
    if (slot<0) fail("ndjson_posts needs a send to the declared source");
    printf("#define CHAT_SLOT %d\n#define CHAT_STREAMED model.streaming\n#define CHAT_RECEIVING %s\n"
           "#define chat_open act%td\n#define chat_append act%td\n",
           slot,gate->value.code,opened-actions,append-actions);
}

// The bundled page posts this payload when its module has loaded.
static void emit_frame_acknowledgement(void) {
    Document doc;
    int n = read_bundle_file(doc.bytes, sizeof doc.bytes, "deck/deck.json");
    const Json *ack = json_member(json_read(&doc, doc.bytes, n), "message");
    if (!ack || ack->kind != J_STRING || !*ack->text || strlen(ack->text) >= CAP)
        fail("invalid bundled frame message");
    printf("#define EX_FRAME_ACK %s\n", data_string(ack->text, (int)strlen(ack->text)));
}

static void generate(void) {
    check_terminal_post();
    resolve_document_inputs();
    if (fieldbook) resolve_note_checkpoint();
    if (player || chat_history) effects_used=true;
    if (target && eq(target,"linux")) emit_local_resource();
    check_account(origin.account);
    if (origin.account) {
        if (!account_binding || !mutation_count || !account_commands || resource_count ||
            provider_count!=1+(profile_binding!=NULL)+clock_used || !modern)
            fail("expected a Linux account collection with sign-in actions");
        emit_account();
        if (profile_binding) puts("#define EX_ACCOUNT_PROFILE 1");
    }
    if (web_target && passive_tabs()) {
        if (states) fail("web.static-required: Routed state needs visit-owned history and retirement lowering");
        // Without a session writer each static address needs a document,
        // including the fallback page. A dormant action creates no handler.
        if (!query_count && !client_routes && !guard_route && !declared_splits && !location_count)
            for (int i=0;i<route_count;++i)
                if (!routes[i].build && eq(routes[i].name,"notfound"))
                    fail("web.static-required: Authored notfound route needs build-time rendering");
    }
    if (web_target) check_dialog_names();
    if (web_target && modal_count) check_dialog_copies();
    if (web_target) check_suggestions();
    if (web_target && bind_hints()) puts("#define EX_HINTS 1");
    if (web_target && address_reads) for (int i=0;i<count;++i) {
        const Node *n=&nodes[i];
        if (n->kind!=EX_INPUT || !credential_field(n)) continue;
        if (credential_url(i))
            fail("web.credential-in-address: keep password, code and payment fields out of URLs");
    }
    for (int i=0;i<scroll_count;++i) if (!scroll_target(scroll_targets[i])) {
        line=scroll_targets[i].line;
        fail("keyed scrollIntoView requires a list with that id and virtualized=true%s",
             scroll_targets[i].nested?" inside a row":"");
    }
    if (target && eq(target, "linux")) {
        if (origin.name) {
            if (!modern) fail("device collections require a component view");
            resolve_calls(0);
            for (int j=0;j<action_count;++j) origin_bound(actions[j].write_path);
            if (origin.list<0) fail("expected a virtualized list for the device collection");
            {
                Node *list=&nodes[origin.list];
                const char *estimate=style_value(list,"estimated-item-height");
                char *end=NULL;
                long px=estimate && *estimate=='"' ? strtol(estimate+1,&end,10) : 0;
                if (!list->virtualized || !list->height || px<1 || px>4096 || !eq(end,"\""))
                    fail("a collection needs a virtualized list with height and estimated-item-height");
                int root=origin.list+1;
                if (nodes[root].kind!=EX_ROW && nodes[root].kind!=EX_COLUMN)
                    fail("expected a row or column for collection items");
                for (int j=root;j<templates[origin.list].end;++j) {
                    Node *child=&nodes[j], *parent=&nodes[child->parent];
                    if (child->tag || (child->kind!=EX_ROW && child->kind!=EX_COLUMN &&
                        child->kind!=EX_BUTTON && child->kind!=EX_TEXT) ||
                        (parent->kind!=EX_ROW && parent->kind!=EX_COLUMN &&
                         !(parent->kind==EX_BUTTON && parent->rich)))
                        fail("unsupported collection row control");
                }
            }
            const char *id=json_text(json_member(json_member(manifest,"app"),"id"));
            if (!*id || *id=='.' || strlen(id)>200 || strlen(origin.name)>128)
                fail("device collection requires an app id and a local collection name");
            for (const char *q=id;*q;++q)
                if (!alpha(*q) && !digit(*q) && *q!='.' && *q!='-') fail("invalid collection app id");
            printf("#define EX_ORIGIN 1\n#define EX_ORIGIN_APP \"%s\"\n",id);
            printf("#define EX_ORIGIN_NAME \"%s\"\n#define EX_ORIGIN_KEY \"%s\"\n",origin.name,origin.key);
            Shape *s=&shapes[origin.type-RECORD];
            printf("#define EX_ORIGIN_ORDER \"%s\"\n#define EX_ORIGIN_FIELDS %d\n",origin.order,s->count);
            printf("#define EX_ORIGIN_SCHEMA {");
            for (int j=0;j<s->count;++j)
                printf("{\"%s\",%s},",s->fields[j],origin_kind(s->types[j]));
            puts("}");
            printf("#define EX_ORIGIN_DESC %d\n#define EX_ORIGIN_LIST %d\n",origin.descending,origin.list);
            int slots=origin.writes+origin.anonymous;
            printf("#define EX_ORIGIN_RECEIPTS %d\n",slots ? slots : 1);
        }
        // Collections and native crop and camera modules use a client
        // title bar even without routes.
        bool header = router != NULL || origin.name || crop_type || frame_module || stock_type;
        for (int i = 0; i < count && !header; ++i)
            header = nodes[i].tag && eq(nodes[i].tag, "dialog");
        if (header) puts("#define EX_HEADER_BAR 1");
    }
    if (target && eq(target, "macos")) emit_mac_window();
    if (apple_target) emit_apple_features();
    if (target && (eq(target, "linux") || eq(target, "macos"))) {
        const char *title = json_text(json_member(json_member(manifest, "app"), "name"));
        if (!*title) title = json_text(json_member(manifest, "name"));
        if (*title) printf("#define EX_APP_NAME %s\n", data_string(title, (int)strlen(title)));
    }
    if (language_count && (dates_used || number_formats)) puts("#define EX_LANGUAGE_FORMATS 1");
    if (language_count) printf("#define EX_LANGUAGES %d\n",language_count);
    if (number_formats) puts("#define EX_NUMBER_FORMAT 1");
    if (router && large_literal) puts("#define EX_WIDE_ROUTES 1");
    if (fixed_tab_outlet()) {
        nodes[0].relative=true;
        for (int i=1;i<count;++i) {
            Node *child=&nodes[i];
            if (child->parent!=0 || !child->nav_key || *child->nav_key!='"') continue;
            child->relative=true;
            if (!eq(child->nav_key,nodes[0].nav_key)) put_style(child,"route-cover","\"true\"");
        }
    }
    if (query_count) puts("#define EX_QUERY_ROUTES 1");
    if (typed_routes) puts("#define EX_TYPED_ROUTES 1");
    if (redirect_count) printf("#define EX_ROUTE_REDIRECTS %d\n",redirect_count);
    if (web_target) for (int i=0;i<count;++i)
        if (nodes[i].tag && eq(nodes[i].tag,"select") && nodes[i].call && !nodes[i].text) {
            puts("#define EX_SELECT_ACTION 1");
            break;
        }
    if (web_target) for (int i=0;i<count;++i) if (nodes[i].paired_shadow) {
        puts("#define EX_PAIRED_SHADOW 1");
        break;
    }
    if (web_target && style_value(&nodes[0],"background-color")) {
        if (panel_root) puts("#define EX_PANEL_GROUND 1");
        for (int j=0;j<nodes[0].style_count;++j) {
            if (nodes[0].styles[j].value[0]=='"') continue;
            puts("#define EX_LIVE_GROUND 1");
            break;
        }
    }
    if (declared_splits) emit_split_panes();
    if (split_width) {
        if (!nodes[split_index].nav_key || !nodes[split_index].layer)
            fail("expected a keyed split pane in a navigation stack");
        printf("#define EX_ROUTE_SPLIT %d\n#define EX_SPLIT_WIDTH %d\n",split_index,split_width);
    }
    if (guard_pending) {
        if (!guard_test || !guard_sources || remote_mutations || service_count || post_reads)
            fail("expected a guarded outlet with read-only sources");
        printf("#define EX_GUARD_SOURCES %uu\n",guard_sources);
        puts("#define EX_ROUTE_GUARD 1");
        printf("#define EX_GUARD_PANES [");
        for (int j=0;j<route_count;++j)
            printf("%s[%d,\"%s\"]",j?",":"",routes[j].pane_node,routes[j].name);
        puts("]");
    }
    if (page_focus_slot>=0 && !fieldbook) puts("#define EX_PAGE_FOCUS 1");
    if (resetting && !guard_pending) puts("#define EX_ROUTE_RESET 1");
    if (guard_route && !guard_pending) {
        Binding *b=lookup(guard_id);
        if (!b || b->value.type!=BOOL) fail("expected a boolean guard");
        guard_test=b->value.code;
        collect_guard_sources(b);
        if (guard_sources) {
            if (guard_route->component) fail("expected a pending component for a guarded outlet");
            if (!resetting || http_parallel || http_sends || service_count || post_reads)
                fail("expected static session reads and a reset action");
            printf("#define EX_SESSION_READS %uu\n",guard_sources);
            http_members=true;
        }
        if (resetting) {
            printf("#define EX_SESSION_ROUTE \"%s\"\n#define EX_SESSION_ALLOWED (%s)\n",
                   guard_route->name,guard_test);
            printf("#define EX_SESSION_KEYS [");
            for (int j=0;j<route_count;++j)
                printf("%s[\"%s\",%d]",j?",":"",routes[j].name,routes[j].parent);
            puts("]");
        }
    }
    if (window_commands) {
        if (!router) fail("openWindow needs a router");
        puts("#define EX_WINDOW_COMMANDS 1");
        if (window_links) puts("#define EX_WINDOW_LINKS 1");
        int width=0;
        for (int i=0;i<route_count;++i) {
            int identities=0;
            for (int j=0;j<routes[i].queries;++j) identities+=routes[i].query[j].identity;
            if (width<identities) width=identities;
        }
        if (width) printf("#define EX_WINDOW_KEYS %d\n",width);
    }
    if (saved_navigation || guard_pending || resetting || (web_target && query_count)) puts("#define EX_SAVED_ROUTES 1");
    // Commands can move the native responder even without a focus listener.
    if (native_input_events || (target && native_model_target && uses_generic_host() && (focus_target_used || blur_used)))
        puts("#define EX_NATIVE_INPUT_EVENTS 1");
    if (native_dual_input) puts("#define EX_NATIVE_DUAL_INPUT 1");
    if (scroll_action && !live_list && !reflow_used)
        puts(web_target ? "#define EX_WEB_SCROLL 1" : "#define EX_NATIVE_SCROLL 1");
    if (web_target && json_member(json_member(manifest,"web"),"snapshots")) {
        for (int i=0;i<route_count;++i)
            if (!routes[i].build) fail("Web snapshots require build routes");
        puts("#define EX_WEB_SNAPSHOTS 1");
    }
    if (default_button) puts("#define EX_RETURN_BUTTON 1");
    int number_capacity=number_windows && number_limit<256 ? 256 : number_limit;
    if (projected_extent>number_capacity) number_capacity=projected_extent;
    if (numeric_response && number_capacity<EX_KEYED_ROWS) number_capacity=EX_KEYED_ROWS;
    if (editor_count) {
        printf("#define EX_EDITOR_ROWS %d\n",EDITOR_ROWS);
        if (number_capacity<EDITOR_ROWS) number_capacity=EDITOR_ROWS;
    }
    if (number_capacity>EX_ROWS) printf("#define EX_NUMBER_CAP %d\n",number_capacity);
    if (object_capacity > 24) printf("#define EX_OBJECT_FIELDS %d\n", object_capacity);
    if (selection_index) puts("#define EX_SELECTION_INDEX 1");
    // The reporting handshake already supplies the epoch. A second
    // projection that needs more fields uses the full browser clock.
    bool wall=web_target && clock_used && (!reporter || wall_details) && !caltrain;
    if (wall) {
        puts("#define EX_WALL_TIME 1");
        for (int i=0;i<provider_count;++i)
            if (wall_source[i]) provider_reads[i]="wall_record(&model.wall)";
    }
    if (utc_offsets) puts("#define EX_UTC_OFFSETS 1");
    if (prefixes_used || grapheme_lists) puts("#define EX_GRAPHEMES 1");
    if (grapheme_lists) printf("#define EX_GRAPHEME_LISTS %d\n",grapheme_lists);
    if (accents_used) puts("#define EX_ACCENTS 1");
    if (normalize_used) puts("#define EX_NORMALIZE 1");
    if (locale_used) puts("#define EX_CANONICAL_LOCALE 1");
    if (element_lang_used) {
        puts("#define EX_ELEMENT_LANG 1");
        const char *lang=json_text(json_member(manifest,"lang"));
        if (*lang) printf("#define EX_PAGE_LANG %s\n",data_string(lang,(int)strlen(lang)));
    }
    if (dynamic_zones) puts("#define EX_DYNAMIC_ZONES 1");
    if (viewport_contrast) puts("#define EX_CONTRAST 1");
    if (viewport_scheme) puts("#define EX_COLOR_SCHEME 1");
    if (viewport_segments) puts("#define EX_VIEWPORT_SEGMENTS 1");
    if (viewport_posture) puts("#define EX_VIEWPORT_POSTURE 1");
    if (viewport_density) puts("#define EX_VIEWPORT_DENSITY 1");
    if (viewport_density && reads_density) puts("#define EX_WATCH_DENSITY 1");
    if (derive_budget) puts("#define EX_DERIVE_BUDGET 1");
    if (record_maps) puts("#define EX_RECORD_MAPS 1");
    if (projected_strings>EX_ROWS) printf("#define EX_STRING_ROWS %d\n",projected_strings);
    int row_capacity=mapped_rows>max_literal_rows?mapped_rows:max_literal_rows;
    if (ordered_projection) {
        puts("#define EX_SORTED_ROWS 1024");
        puts("#define EX_PROJECTED_RESPONSE 262144");
    } else if (row_capacity>64) printf("#define EX_SORTED_ROWS %d\n",row_capacity);
    for (int i=0;i<count;++i) if (projected_rows[i]) printf("#define EX_PROJECTED_%d 1\n",i);
    if (dates_used) puts("#define EX_DATES 1");
    if (elapsed_used) puts("#define EX_ELAPSED 1");
    if (timestamp_used) puts("#define EX_TIMESTAMP 1");
    if (trig_used) puts("#define EX_TRIG 1");
    if (real_math) puts("#define EX_REAL_MATH 1");
    if (performance_used) puts("#define EX_PERFORMANCE_NOW 1");
    if (web_clicks) puts("#define EX_WEB_CLICK 1");
    if(modern) puts("#define EX_MODERN 1");
    if (native_model_target) {
        bool logical = false;
        for (int i = 0; i < count && !logical; ++i)
            for (int j = 0; j < nodes[i].style_count; ++j)
                if (box_axis(nodes[i].styles[j].key)) { logical = true; break; }
        if (logical) puts("#define EX_LOGICAL_EDGES 1");
    }
    if(has_fragments) puts("#define EX_TEXT_FRAGMENTS 1");
    if (local_chat) puts("#define EX_LOCAL_CHAT 1");
    if (chat_history) puts("#define EX_CHAT_HISTORY 1");
    if (fieldbook) {
        puts("#define EX_FIELDBOOK 1");
        printf("#define BOOK_EDITS %s\n#define BOOK_COMMITTED %s\n",notes.edits,notes.committed);
        printf("#define BOOK_DRAFT %s\n#define BOOK_SELECTION %s\n",notes.draft,notes.inputs[3]);
    }
    if (duo) {
        puts("#define EX_DUO 1");
        for (int i = 0; web_target && i < count; ++i) {
            Node *n = nodes + i;
            if (!n->tag || !eq(n->tag, "guide-list")) continue;
            for (int j = 0; j < n->style_count; ++j)
                if (eq(n->styles[j].key, "page") && literal_page(n->styles[j].value))
                    printf("#define EX_GUIDE_PAGE_%d %d\n", i, j);
        }
    }
    if (caltrain) {
        puts("#define EX_CALTRAIN 1");
        printf("#define EX_BOARDS %d\n#define EX_STOP_LISTS %d\n",board_queries,stop_queries);
        for (int i=0;i<count;++i) if (nodes[i].loaded) {
            emit_frame_acknowledgement();
            break;
        }
    }
    if (shop_app) emit_shop_config(shop_inputs);
    if (item_code_used) {
        puts("#define EX_ITEM_CODE 1");
        if (target && eq(target, "android")) puts("#define EX_ITEM_CODE_ANDROID 1");
        if (target && eq(target, "linux")) puts("#define EX_ITEM_CODE_LINUX 1");
        if (apple_target) puts("#define EX_ITEM_CODE_APPLE 1");
    }
    if (sheet_app) puts("#define EX_SHEET 1");
    if (files_app) printf("#define EX_FILES 1\n#define EX_FILE_READS %d\n",file_reads);
    if (file_pages) printf("#define EX_FILE_PAGES %d\n",file_pages);
    if (player) puts("#define EX_PLAYER 1");
    if (remote_section) {
        puts("#define EX_SDUI 1");
        if (target && eq(target, "linux")) puts("#define EX_SDUI_FEED 1");
    }
    if (terminal_surface) puts("#define EX_TERMINAL 1");
    if (input_shape) puts("#define EX_VIEWER 1");
    if (browser_module) puts("#define EX_WEBVIEW 1");
    if (check_page) puts("#define EX_CHECK_PAGE 1");
    if (article_pane) puts("#define EX_ARTICLE 1");
    if(frame_module) puts("#define EX_FRAME 1");
    if(crop_type) puts("#define EX_BADGE 1");
    if(stock_type) puts("#define EX_STOCK 1");
    if(history_site>=0) puts("#define EX_HISTORY 1");
    live_config();
    persistence_config();
    if(reflow_used)puts("#define EX_REFLOW 1");
    if(canvas_used)puts("#define EX_CANVAS 1");
    if (meter_used) puts("#define EX_METER 1");
    if(album_used)puts("#define EX_SHARED 1");
    if (http_sends) printf("#define EX_HTTP_QUEUES %d\n", http_queues);
    if (http_parallel) printf("#define EX_HTTP_PARALLEL %d\n", http_parallel);
    if (remote_mutations) puts("#define EX_REMOTE_MUTATIONS 1");
    if (failure_handlers) puts("#define EX_FAILURE_HANDLERS 1");
    emit_local_reads();
    emit_event_streams();
    if (source_problems) puts("#define EX_SOURCE_PROBLEMS 1");
    if (graphql_used) puts("#define EX_GRAPHQL 1");
    if (visit_reads) puts("#define EX_VISIT_READS 1");
    if (http_members) puts("#define EX_HTTP_MEMBERS 1");
    for (int i=0;i<resource_count;++i)
        if (resources[i].source && resources[i].source->live) {
            puts("#define EX_LIVE_READS 1");
            break;
        }
    for (int i=0;i<resource_count;++i) if (resources[i].pages) {
        puts("#define EX_PAGINATION 1");
        break;
    }
    if (http_payload) puts("#define EX_HTTP_PAYLOAD 1");
    if (template_headers) printf("#define EX_HEADER_TEMPLATES %d\n",template_headers);
    if (post_reads) printf("#define EX_HTTP_READS %d\n",post_reads);
    if (oracle_mutations) printf("#define EX_ORACLE_MUTATIONS %d\n", mutation_count);
    if (worker_slots || worker_sends) printf("#define EX_WORKER_READS %d\n",worker_slots);
    if (worker_sends) printf("#define EX_WORKER_SENDS %d\n",mutation_count);
    if (panel_count) printf("#define EX_TAB_PANELS %d\n",panel_count);
    bool generic_host=uses_generic_host();
    if (scroll_rows && generic_host) puts("#define EX_SCROLL_KEYS 1");
    if (read_frame || read_measure) {
        int targets=0;
        for (int i=0;i<count;++i) if (nodes[i].dom_id) ++targets;
        printf("#define EX_BOX_COUNT %d\n#define EX_BOX_READS %d\n", targets+1,
               (int)read_frame+2*(int)read_measure);
    }
    if (transparency_used) puts("#define EX_TRANSPARENCY 1");
    if (canvas_bindings) puts("#define EX_SURFACE_CALLS 1");
    if (surface_slots) printf("#define EX_SURFACE_RECORDS %d\n",surface_slots);
    puts("#ifndef EX_CONFIG");
    emit_languages();
    emit_cldr();
    if (show_modal) presentation=true;
    if (named_close) puts("#define EX_NAMED_CLOSE 1");
    if (presentation) puts("#define EX_PRESENTATION 1");
    bool bound_dialogs=false;
    for (int i=0;i<count;++i) if (nodes[i].dialog_binding) bound_dialogs=true;
    if (bound_dialogs) puts("#define EX_BOUND_DIALOGS 1");
    // Dedicated document and media hosts have their own focus consumers.
    // Preserve the order of controls alongside the other host commands.
    bool linked=blur_used || (presentation_commands && (effects_used || presentation_commands>1) && generic_host);
    if (linked) effects_used=true;
    if (effects_used) puts("#define EX_EFFECTS 1");
    if (focus_events) puts("#define EX_FOCUS_EVENTS 1");
    if (stop_events) puts("#define EX_STOP_EVENTS 1");
    if (selections) printf("static MessageSelection selected[%d];\n",selections);
    if (word_count) printf("static Words words[%d];\n",word_count);
    if (shop_app) {
        emit_shop(shop_inputs);
        free(shop_inputs);
        shop_inputs = NULL;
    }
    emit_pages();
    emit_assets();
    bool changing_glyphs=emit_glyph_choices();
    // On GTK, inline vector widgets share the optional SVG image renderer.
    if (modern && target && eq(target,"linux") && !has_svg_assets)
        for (int i=0;i<count;++i) if (nodes[i].svg && !nodes[i].svg_child && style_value(&nodes[i],"viewBox")) {
            puts("#define EX_SVG_ASSETS 1");
            break;
        }
    emit_faces();
    if (task_count) printf("#define EX_TIMERS %d\n",task_count);
    emit_frames();
    emit_design();
    if (hover_styles && !router) fail("hover styles require static routes");
    emit_routes();
    emit_sources();
    emit_surface_reads();
    if (failure_handlers) puts("[[maybe_unused]] static Result *parallel_failure;");
    if (http_queues) printf("static Document http_answers[%d][2];\n", http_queues);
    emit_providers();
    if (activities_used) {
        const Json *list=json_member(manifest,"live_activities");
        if (list && list->kind!=J_ARRAY) fail("expected a live_activities array");
        puts("static const char *const activity_kinds[]={");
        for (const Json *entry=list ? list->first : NULL; entry; entry=entry->next) {
            const Json *kind=json_member(entry,"kind");
            if (!kind || kind->kind!=J_STRING || !*kind->text || strlen(kind->text)>=128)
                fail("expected a live activity kind of 1 to 127 bytes");
            printf("%s,\n",data_string(kind->text,(int)strlen(kind->text)));
        }
        puts("NULL};");
    }
    emit_services();
    emit_map_config();
    printf("static Node nodes[%d];\n", count);
    if (template_count) {
        printf("#define EX_LISTS %d\nstatic RecordWindow windows[EX_LISTS];\n",template_count);
        emit_fragments();
        if (number_windows) printf("static Numbers number_rows[%d];\n",number_windows);
        printf("static const int template_end[%d]={\n",count);
        for(int i=0;i<count;++i) if(templates[i].sequence) printf("[%d]=%d,\n",i,templates[i].end);
        puts("};");
    }
    if (lists) printf("[[maybe_unused]] static List lists[%d];\n", lists);
    if (buffers) printf("static char buf[%d][CAP];\n", buffers);
    puts("#ifdef EX_TEST\n#include <stdio.h>\n#endif");
    if (array_sites) printf("static ArrayJoin joins[%d];\n",array_sites);
    for(int i=0; i<states; ++i)
        if(!strncmp(field[i],"const Json *",12))
            printf("[[maybe_unused]] static %s s%d_storage[2];\n",small_state[i]?"SheetSmall":"Document",i);
    if (property_callbacks())
        puts("#define EX_PROPERTY_CLOCK 1\ntypedef struct { double *prior; int *checked; int at; } TestProbe;");
    puts("static struct Model { unsigned char reserved;");
    if (surface_slots) puts("const Json *surface[EX_SURFACE_RECORDS];");
    if (origin.name) puts("OriginWrite origin;");
    if (origin.account) puts("AccountRequest account;");
    if (property_callbacks()) puts("TestProbe probe;");
    if (property_path) puts("int property_action;");
    if (editor_count) printf("EditorRows editors[%d];\n",editor_count);
    for (int i=0;i<row_sets_used;++i)
        printf("RowIdentity keys%d[%d];\n",i,row_sets[i].count);
    if (terminal_surface) puts("unsigned newest;");
    if(duo)puts("int duo_blur;");
    if (shop_app) puts("ShopCart shop_cart;");
    if (shop_app) emit_catalog_fields();
    if (mutation_count) printf("#define EX_MUTATIONS %d\nResult replies[EX_MUTATIONS];\n",mutation_count);
    if (observed_writes) puts("bool observing[EX_MUTATIONS];");
    if (oracle_mutations) puts("TestSend sends[EX_ORACLE_MUTATIONS]; unsigned long long requests;");
    if (worker_sends) puts("WorkerSend worker[EX_WORKER_SENDS];");
    if (task_count) puts("Timer timers[EX_TIMERS];");
    if (targets) puts("#define EX_TARGETS 1\nconst char *screen_request,*focus_request;");
    if (focus_used) puts("int focus;");
    if(service_count) puts("ServiceCall calls[EX_SERVICES];");
    if (storm_used) puts("Storm storm;");
    if (activities_used) puts("ActivityStore activities;");
    if (clock_used) puts("double epoch;");
    if (wall) puts("WallTime wall;");
    if (fence_import) puts("FenceStore fences;");
    if (fence_import && mutation_count) puts("#define EX_FENCE_REPLY 1");
    if (scheme_used) puts("char scheme[CAP];");
    if (stream_count) puts("Feed feeds[EX_STREAMS];");
    if (declared_splits) puts("int split_room,split_folded;");
    if (viewport_used) puts("Viewport viewport;");
    if (viewport_gates) printf("ViewportGate gates[%d];\n",viewport_gates);
    if (segment_gates) printf("SegmentGate segment_gates[%d];\n",segment_gates);
    if (viewport_segments || viewport_posture || viewport_density) puts("ViewportSegments segments;");
    if (online_used) puts("bool online;");
    if (page_focus_slot>=0 && !fieldbook) puts("bool page_focus;");
    if (geo_used) puts("GeoData geo;");
    if (listen_used) puts("EchoData listener;");
    if (presentation) puts("int dialog,prevented;");
    if (stop_events) puts("int stopped;");
    if (effects_used) puts("EffectQueue effects;");
    if(canvas_used)puts("Capture capture;");
    if (meter_used) puts("float zoom;");
    if(fieldbook || live_list || service_count || shop_app || item_code_used) puts("int completed;");
    if (axis_count) puts("const char *modes[EX_AXES];");
    if (resource_count) puts("int refresh[EX_SOURCES];");
    if (http_sends) puts("HttpQueue queues[EX_HTTP_QUEUES];");
    if (http_parallel) puts("HttpParallel parallel[EX_HTTP_PARALLEL];");
    if (remote_mutations) puts("char urls[EX_SOURCES][CAP], bodies[EX_SOURCES][4*CAP];");
    if (local_chat) puts("bool streaming;");
    if (remote_mutations && template_headers) puts("HeaderValues headers[EX_SOURCES];");
    if (router) printf("Navigation nav; NavStack tabs[%d];\n", tab_count);
    if (guard_pending) puts("int guard_reset; bool recheck,guard_wait;");
    else if (resetting) puts("int reset_id;");
    if (!guard_pending && guard_sources) puts("int checked_id;");
    for (int i = 0; i < states; ++i) {
        if (mounts[i].end && !editing_state[i]) printf("%s mounted%d;\n",mounts[i].visit ? "int" : "bool",i);
        // Keep only self-contained scalar values. In particular a JSON
        // reference into the current response cannot outlive that response.
        for (int j=i;(mounts[i].route || mounts[i].stack) && j<mounts[i].end;++j)
            if (strncmp(field[j],"char ",5) && strncmp(field[j],"int ",4) &&
                strncmp(field[j],"double ",7)) mounts[i].route=mounts[i].stack=NULL;
        if (mounts[i].route || mounts[i].stack) {
            puts("struct { int visit;");
            for (int j=i;j<mounts[i].end;++j) puts(field[j]);
            printf("} drafts%d[EX_ROWS];\n",i);
        }
        puts(field[i]);
    }
    puts("} model, pending, previous;");
    if (window_commands) {
        const char *epoch=guard_pending ? "guard_reset" : resetting ? "reset_id" : NULL;
        puts("static void request_window(const char *address,int reuse){");
        if (epoch) printf("if(pending.%s!=model.%s)return;\n",epoch,epoch);
        printf("const int modes[]={");
        for (int j=0;j<route_count;++j) printf("%d,",routes[j].window);
        puts("}; route_window(&pending.effects,route_table,modes,address,reuse);}");
    }
    if (linked || timed_commands || window_commands || (scroll_commands && generic_host)) puts("#define EX_CONTROL_COMMANDS 1");
    if (linked) {
        puts("static void control_effect(const char *kind,const char *key,const char *value){"
             "Json arg={.key=key,.kind=J_STRING,.text=value};"
             "emit_effect(&pending.effects,kind,&(Json){.kind=J_OBJECT,.first=key?&arg:NULL,.count=!!key});}");
    } else if (scheme_used) puts("#define control_effect(...) ((void)0)");
    if (focus_used || focus_target_used) {
        puts("static void request_focus(const char *id){");
        if (linked) puts("control_effect(\"focus\",id?\"id\":NULL,id);");
        else {
            if (focus_used) puts("if (!id) pending.focus=1;");
            if (focus_target_used) puts("if (id) pending.focus_request=id;");
        }
        puts("}");
    }
    if (panel_count) {
        puts("static const TabPanel panels[EX_TAB_PANELS]={");
        for (int j=0;j<panel_count;++j) {
            PanelSite site=panel_sites[j];
            printf("{%d,%d,&model.s%d},\n",site.node,site.root,site.state);
        }
        puts("};");
    }
    emit_persistence();
    if (fieldbook) {
        const char *props[]={notes.inputs[0],notes.inputs[1],notes.inputs[2],notes.inputs[3],
                             notes.edits,notes.committed};
        puts("static int book_selection_changed(const struct Model *next) {");
        for(int i=0;i<6;++i) {
            const char *v=props[i];
            if (i<2) printf("if(!equal(%s,next->%s))return 1;\n",v,v+6);
            else printf("if(%s!=next->%s)return 1;\n",v,v+6);
        }
        puts("return 0;}");
    }
    if (player) {
        puts("static int queue_changed(const struct Model *next) { (void)next;");
        for(int j=0;j<bound;++j) {
            Binding *b=&bindings[j];
            if (!b->writable || !reads_name(playlist_reads,b->name)) continue;
            const char *v=b->value.code;
            if (*v=='&') ++v;
            if (strncmp(v,"model.s",7)) fail("unsupported playlist state %s",b->name);
            Type t=b->value.type;
            if (stored_text(t)) printf("if(!equal(%s,next->%s))return 1;\n",v,v+6);
            else if (text_list(t)) printf("if(!strings_equal(&%s,&next->%s))return 1;\n",v,v+6);
            else if (t==NUMBERS || t==BOOLS) printf("if(!numbers_equal(%s,next->%s))return 1;\n",v,v+6);
            else printf("if(%s!=next->%s)return 1;\n",v,v+6);
        }
        puts("return 0;}");
    }
    for (int i = 0; i < derives; ++i) {
        Expr e = derived_values[i];
        printf("static %s %s;\n", location_derive[i] ? "NavText" : ctype_name(e.type), e.code);
    }
    for (int i = 0; i < numeric_count; ++i) puts(numeric_helpers[i]);
    emit_maps();
    emit_filters();
    if (shop_app) emit_catalog_cursor();
    puts("static void initial(void) {");
    if(album_used)puts("album_init();");
    if (meter_used) puts("model.zoom=1;");
    init_services();
    if(duo)puts("duo_init();");
    if(shop_app)puts("shop_init(shop_data);");
    if (storm_used) puts("storm_init();");
    if (online_used) puts("model.online=true;");
    if (page_focus_slot>=0 && !fieldbook) puts("model.page_focus=true;");
    if (declared_splits) puts("model.split_room=390;");
    if (viewport_used) puts("model.viewport=(Viewport){.width=390,.height=844};");
    if (geo_used) puts("geo_init(&model.geo);");
    if (resource_count)
        puts("for(int i=0;i<EX_SOURCES;++i) { resources[i].url[0]=0; resources[i].token=0;"
             "resources[i].value=NULL; resources[i].failed=0; }");
    for (int i=0;i<resource_count;++i)
        if (resources[i].events) printf("resources[%d].stream=true;\n",i);
    if (router) puts("nav_initial(route_table,&model.nav,model.tabs);");
    for (int i = 0; i < states;) {
        if (mounts[i].end) i=mounts[i].end;
        else puts(init[i++]);
    }
    puts("}");
    emit_post_stream();
    emit_test_mutations(states);
    emit_calls();
    for (int i = 0; i < statements; ++i)
        puts(statement[i]);
    if (shop_app) emit_catalog_scroll();
    emit_stream_actions();
    if (presentation) {
        puts("static void dialog_listener(int i,int cancel) { (void)cancel;switch(i){");
        for(int i=0;i<count;++i)
            if(nodes[i].on_cancel || nodes[i].on_close)
                printf("case %d:if(cancel){%s}else{%s}break;\n",i,nodes[i].on_cancel ? nodes[i].on_cancel : "",
                       nodes[i].on_close ? nodes[i].on_close : "");
        puts("}}");
    }
    if (bound_dialogs) {
        puts("static const Json **bound_slot(struct Model *m,int i) { switch(i){");
        for (int i=0;i<count;++i) if (nodes[i].dialog_binding)
            printf("case %d:return &m->%s;\n",i,nodes[i].dialog_binding+6);
        puts("default:return NULL;}}");
    }
    emit_store_bindings();
    emit_media_events();
    if (native_dual_input && has_submit) {
        puts("static int accepts_submit(int i){switch(i){");
        for (int i=0;i<count;++i)
            if (nodes[i].submit) printf("case %d:return 1;\n",i);
        puts("default:return 0;}}");
    }
    emit_gestures();
    emit_releases();
    if (caltrain) {
        puts("static int focus_node(int i,int on){(void)on;");
        emit_repeat_calls(true);
        puts("switch(i){");
        for (int i=0;i<count;++i) {
            if (repeats[i].rows) i+=repeats[i].size*repeats[i].rows-1;
            else emit_focus_case(i,nodes+i);
        }
        puts("default:return 0;}}");
        puts("static int load_frame(void){");
        for (int i=0;!web_target && i<count;++i) if (nodes[i].loaded)
            printf("if(ex_visible(%d)){const char *value=EX_FRAME_ACK;%s return 1;}\n",i,nodes[i].loaded);
        puts("return 0;}");
    }
    if(duo) {
        puts("static int duo_focus(int i,int on,const char *value){(void)on;(void)value;switch(i){");
        for(int j=0;j<count;++j) {
            Node *n=nodes+j;
            if(n->focused || n->blurred || n->change)
                printf("case %d:if(on){%s}else{%s%s}return 1;\n",j,n->focused?n->focused:"",
                       n->change?n->change:"",n->blurred?n->blurred:"");
        }
        puts("default:return 0;}}");
    }
    emit_tools();
    emit_component_events();
    if(fence_import) {
        puts("static void crossing(int inside,const Json *event){(void)event;if(inside){");
        if(fence_enter) puts(fence_enter);
        puts("}else{");
        if(fence_leave) puts(fence_leave);
        puts("}}");
    }
    emit_timer_actions();
    if (template_count) puts("static void render_rows(int first,int last);");
    else if (panel_count) puts("static void render_panels(void);");
    // Keep the optimizer's working set bounded on large screens. Never
    // split in the middle of a repeated body or a list binding.
    int chunks=0,chunk_at[MAX_NODES]={0};
    // Even without a list template, a large unoptimized Wasm render
    // function can exceed the engine's limit of 50,000 locals.
    const char *params=template_count ? "int first,int last" : "void";
    if (duo || ((record_maps || web_target) && count>192)) {
        int step=0;
        for(int j=0;j<count;++j) {
            if(step++%48==0) {
                chunk_at[j]=++chunks;
                printf("static void render_part%d(%s);\n",chunks,params);
            }
            if(repeats[j].rows)j+=repeats[j].size*repeats[j].rows-1;
        }
    }
    puts("static void render(void) {");
    bool local_guard=guard_route && !guard_pending;
    bool derived_guard=local_guard && (guard_sources || strncmp(guard_test,"model.s",7));
    if (local_guard && !derived_guard) emit_guard(false);
    check_persisted_bounds();
    check_list_bounds();
    if (number_capacity>EX_ROWS) {
        for (int i=0;i<states;++i) if (state_number_limit[i])
            printf("if(model.s%d.count>%d)overflow=1;\n",i,state_number_limit[i]);
    }
    for (int j=0; j<service_count; ++j) {
        if (!services[j].when) continue;
        printf("if ((%s) && !model.calls[%d].started) service_start(&model.calls[%d],%s);\n",
            services[j].when,j,j,services[j].args);
    }

    if (derived_guard) puts("bool redirected=false; project:;");
    if (derived_guard && guard_sources)
        puts("for(int j=0;j<EX_SOURCES;++j) if (EX_SESSION_READS & (1u<<j)) resources[j].member=true;");
    int next_provider=0;
    for (int i=0;i<=derives;++i) {
        for (int j=0; j<resource_count; ++j)
            if (resources[j].after==i) puts(resources[j].prepare);
        if (shop_app && i == shop_after) emit_catalog_read();
        while(next_provider<provider_count && after_derive[next_provider]==i) {
            if (oracle_setup[next_provider]) puts(oracle_setup[next_provider]);
            printf("provider%d=%s;\n",next_provider,provider_reads[next_provider]);
            ++next_provider;
        }
        if(i<derives) puts(derive[i]);
    }
    if (derived_guard) emit_guard(true);
    if (guard_pending) {
        // Reset invalidates an earlier authorization. Keep the last answer
        // for plain labels until the guarded route has a fresh response.
        puts("model.guard_wait=false;"
             "for(int i=0;i<EX_SOURCES;++i) if(EX_GUARD_SOURCES & (1u<<i)) {"
             "Resource *r=&resources[i];"
             "if(model.recheck) {const Json *last=r->value;r->changed=true;"
             "source_publish(r,&sequence);r->value=last;}"
             "if(r->token||r->changed) model.guard_wait=true;}"
             "model.recheck=false;");
        printf("if(!equal(nav_top(%s)->name,\"%s\")) model.guard_wait=false;"
               "else if(!model.guard_wait&&!(%s)) nav_apply(route_table,&model.nav,model.tabs,%s,%s);\n",
               active_stack,guard_route->name,guard_test,
               guard_redirect==routes ? "NAV_OPEN" : "NAV_REPLACE",guard_redirect->pattern);
    }
    if (remote_section) {
        if (target && eq(target, "linux")) printf("demo_load((%s) ? (%s) : NULL);\n", remote_active, remote_section);
        else printf("if(%s) demo_section=%s;\n",remote_active,remote_section);
    }
    emit_timer_conditions();
    if (live_online) printf("store_state(%s,%s,%s);\n", live_selection, live_opened, live_online);
    // Reproject only the view. Each pass opens at least one panel or
    // terminates, without issuing new effects or refreshing providers.
    if(panel_count) {
        puts("for(int pass=0;pass<=EX_TAB_PANELS;++pass){");
        if (template_count) printf("render_rows(0,%d);\n",count);
        else puts("render_panels();");
        printf("if(overflow || !open_panels(nodes,%d,panels)) break;\n",count);
        puts("if(pass==EX_TAB_PANELS) overflow=1;\n}");
    }
    if ((template_count || panel_count) && resource_count)
        publish_sources();
    if(template_count) {
        if (resource_count && !modern) fail("unsupported mixed projection with list templates");
        if (!panel_count) printf("render_rows(0,%d);\n",count);
        puts("}\nstatic void render_rows(int first,int last) {");
    } else if (panel_count) puts("}\nstatic void render_panels(void) {");
    for(int j=1;j<=chunks;++j)printf("render_part%d(%s);\n",j,template_count?"first,last":"");
    Repeat loop={0};
    for (int i = 0; i < count; ++i) {
        if(chunk_at[i])printf("}\nstatic void render_part%d(%s){\n",chunk_at[i],params);
        if (template_count && !loop.rows) printf("if (first<=%d && %d<last) {\n",i,i);
        if (repeats[i].rows) {
            loop=repeats[i];
            if(nodes[i].limit_check) printf("if(json_count(%s)>%d) overflow=1;\n",nodes[i].limit_check,loop.rows);
            puts("{ Node *tree=nodes;");
            EditorGroup g=editors[i];
            if (g.list) printf("bool fresh[EX_EDITOR_ROWS]={0};editor_keys(&model.editors[%d],"
                "(%s && (%s))?%s:(Numbers){0},fresh);\n",g.index,member_parent(nodes[i].parent),g.visible,g.list);
            if(groups[i]) {
                RowGroup *g=groups[i];
                printf("struct Props{%s};static struct Props props[%d];\n",g->fields,g->argc);
                for(int j=0;j<g->argc;++j) printf("props[%d]=(struct Props){%s};\n",j,g->values[j]);
            }
            printf("for(int row=0;row<%d;++row) { Node *nodes=tree+row*%d;\n",loop.rows,loop.size);
            if (loop.buffers) printf("char (*row_buf)[CAP]=buf+row*%d;\n",loop.buffers);
            if (g.list) printf("editor_row=row;editor_slot=model.editors[%d].slot[row];\n",g.index);
        }
        Node n = nodes[i];
        if (n.row_limit) printf("if(json_count(%s)>%d) overflow=1;\n",n.limit_check,n.row_limit);
        for (RowSet *r=row_start[i];r;r=r->next) emit_row_match(r);
        // Initialize a child only on mount, after its props have settled.
        for (Mount *m=n.mount; m; m=m->next) {
            char *parent=member_parent(m->parent);
            int key=m->first;
            if (editing_state[key]) {
                puts("if(fresh[row]) {");
                for (int j=key;j<m->end;++j) puts(init[j]);
                puts("}");
                continue;
            }
            if (!m->route && !m->stack) {
                const char *visit=m->visit ? m->visit : "true";
                printf("if (%s && (%s)) {\nif (model.mounted%d!=%s) {\n",parent,m->visible,key,visit);
                for (int j=key;j<m->end;++j) puts(init[j]);
                printf("model.mounted%d=%s;\n}\n} else model.mounted%d=0;\n",key,visit,key);
                continue;
            }
            // Stack positions can be reused after Back. Only the same visit
            // may reuse a draft. Keep it in the transactional model.
            if (m->stack) {
                // A hidden visit keeps its state. Removing a child from the
                // visible visit unmounts it even if its parent stays mounted.
                printf("{ int visit=%s, draft=0;\n",m->visit);
                printf("while (draft<EX_ROWS && model.drafts%d[draft].visit!=visit) ++draft;\n",key);
                printf("if (!(%s && (%s))) {\n",parent,m->visible);
                printf("if (model.mounted%d==visit) model.mounted%d=0;\n",key,key);
                printf("if (draft<EX_ROWS) model.drafts%d[draft].visit=0;\n} else {\n",key);
                // The same component can be at the same depth on several
                // tabs. Reuse its slot only once the old visit has left.
                puts("if (draft==EX_ROWS) for (draft=0;draft<EX_ROWS;++draft) {");
                printf("int old=model.drafts%d[draft].visit-1, tab=0;\n",key);
                puts("if (old<0) break;");
                printf("while (tab<%d && !nav_has_id(&model.tabs[tab],old)) ++tab;\n",tab_count);
                printf("if (tab==%d) break; }\n",tab_count);
                puts("if (draft==EX_ROWS) { overflow=1; draft=0; }");
            } else {
                printf("if (equal(nav_top(%s)->name,\"%s\")) {\n",active_stack,m->route);
                printf("int visit=%s, draft=%s->count-1;\n",m->visit,active_stack);
            }
            printf("if (model.mounted%d!=visit) { if (model.drafts%d[draft].visit==visit) {\n",key,key);
            for (int j=key;j<m->end;++j)
                printf("__builtin_memcpy(&model.s%d,&model.drafts%d[draft].s%d,sizeof model.s%d);\n",j,key,j,j);
            puts("} else {");
            for (int j=key;j<m->end;++j) puts(init[j]);
            if (m->stack) printf("} model.mounted%d=visit; }\n",key);
            else printf("} if (%s && (%s)) model.mounted%d=visit; }\n",parent,m->visible,key);
            printf("if (model.mounted%d==visit) { model.drafts%d[draft].visit=visit;\n",key,key);
            for (int j=key;j<m->end;++j)
                printf("__builtin_memcpy(&model.drafts%d[draft].s%d,&model.s%d,sizeof model.s%d);\n",key,j,j,j);
            puts("}}");
            if (m->stack) puts("}");
        }
        if (observed_writes) for (int j=0;j<mutation_count;++j) {
            Mutation *m=&mutations[j];
            if (!m->visible || m->anchor!=i) continue;
            printf("model.observing[%d]=(%s && (%s));\n",j,member_parent(m->parent),m->visible);
            printf("if(!model.observing[%d]) model.replies[%d]=(Result){0};\n",j,j);
        }
        if (component_values[i]) puts(component_values[i]);
        printf(
            "nodes[%d]=(Node){.parent=%d,.kind=%d,.padding=%d,.gap=%d,.flex=%d,.heading=%d,.id=%s};\n",
            i, n.parent, n.kind, n.padding, n.gap, n.flex, n.heading, text_or_empty(n.id));
        if (n.alternate) printf("if(nodes[%d].visible)nodes[%d].parent=%d;\n",n.alternate-1,i,n.alternate-1);
        if (n.inset) printf("nodes[%d].inset=1;\n",i);
        if (n.row_key) printf("nodes[%d].row_key=%s;\n",i,n.row_key);
        if (n.row_key && scroll_rows && generic_host)
            printf("nodes[%d].row_key_type=%s;\n",i,n.row_key_type==NUMBER ? "EX_KEY_NUMBER" :
                   n.row_key_type==BOOL ? "EX_KEY_BOOL" : "EX_KEY_STRING");
        if (n.release_mask) printf("nodes[%d].release_mask=%d;\n",i,n.release_mask);
        if (n.mask) printf("nodes[%d].mask=%d;\n",i,n.mask);
        if (n.svg) printf("nodes[%d].svg=1;\n",i);
        if (n.call && n.event==PRESS) printf("nodes[%d].pressable=1;\n",i);
        if (n.asset)
            printf("nodes[%d].asset=image%d;nodes[%d].asset_size=sizeof image%d;\n",i,n.asset,i,n.asset);
        if (loop.rows && n.parent>=loop.first)
            printf("nodes[%d].parent+=row*%d;\n",i,loop.size);
        if (n.style_count) {
            if (loop.rows)
                printf("static Style table%d[%d][%d];Style *styles%d=table%d[row];\n",i,loop.rows,n.style_count,i,i);
            else printf("static Style styles%d[%d];\n", i, n.style_count);
            printf("nodes[%d].styles=styles%d;nodes[%d].style_count=%d;\n", i, i, i, n.style_count);
            for (int j = 0; j < n.style_count; ++j)
                printf("styles%d[%d]=(Style){\"%s\",%s};\n", i, j, n.styles[j].key,
                       eq(n.styles[j].key,"href") ? "\"\"" : n.styles[j].value);
        }
        if (n.layer) printf("nodes[%d].layer=%s;\n",i,n.layer);
        if (n.full_width) printf("nodes[%d].full_width=1;\n", i);
        if (n.rich) printf("nodes[%d].rich=1;\n", i);
        if (n.list_rows) printf("nodes[%d].list_rows=1;\n", i);
        if (n.tabular) printf("nodes[%d].tabular=1;\n", i);
        if (n.font) printf("nodes[%d].font=%s;\n", i, n.font);
        if (n.color) printf("nodes[%d].color=%s;\n", i, n.color);
        printf("nodes[%d].padding_x=%d;\n", i, n.padding_x ? n.padding_x - 1 : n.padding);
        if (n.absolute) printf("nodes[%d].absolute=1;\n", i);
        if (n.relative) printf("nodes[%d].relative=1;\n", i);
        if (n.controls) printf("nodes[%d].controls=%s;\n", i, n.controls);
        if (n.nav_key) printf("nodes[%d].nav_key=%s;\n", i, n.nav_key);
        if (n.nav_back) printf("nodes[%d].nav_back=%s;\n", i, n.nav_back);
        if (n.selected) printf("nodes[%d].selected=%s;\n", i, n.selected);
        if (n.height) printf("nodes[%d].height=%d;\n", i, n.height);
        if (n.full_height) printf("nodes[%d].full_height=1;\n", i);
        if (n.min_zero) printf("nodes[%d].min_zero=%d;\n", i, n.min_zero);
        if (n.font_size) printf("nodes[%d].font_size=%d;\n", i, n.font_size);
        if (n.margin_top) printf("nodes[%d].margin_top=%d;\n", i, n.margin_top);
        if (n.tag) printf("nodes[%d].tag=\"%s\";\n", i, n.tag);
        if (n.dom_id) printf("nodes[%d].dom_id=%s;\n", i, n.dom_id);
        if (n.option) printf("nodes[%d].option=%s;\n", i, n.option);
        printf("nodes[%d].top=%d;\n", i, n.top ? n.top - 1 : n.padding);
        const char *dimension_keys[]={"width","height","font_size","padding","gap"};
        for(int d=0;d<5;++d)
            if (n.dimensions[d]) printf("nodes[%d].%s=pixel_size(%s);\n",i,dimension_keys[d],n.dimensions[d]);
        if (n.dimensions[3]) {
            printf("nodes[%d].padding_x=nodes[%d].padding;\n",i,i);
            if(!n.top) printf("nodes[%d].top=nodes[%d].padding;\n",i,i);
        }
        if (n.dimensions[5]) printf("nodes[%d].top=pixel_size(%s);\n",i,n.dimensions[5]);
        if (n.commit) printf("nodes[%d].commit=1;\n", i);
        if (n.start) printf("nodes[%d].start=1;\n", i);
        if (n.toggle) printf("nodes[%d].toggle=1;\n", i);
        if (n.radio) printf("nodes[%d].radio=1;\n", i);
        if (n.role) printf("nodes[%d].role=%s;\n", i, n.role);
        if (n.name) printf("nodes[%d].name=%s;\n", i, n.name);
        if (n.icon) {
            printf("nodes[%d].icon=%s;\n", i, n.icon);
            if (apple_target) attach_glyph(format("nodes[%d]",i),n.icon,false);
        }
        if (n.width) printf("nodes[%d].width=%d;\n", i, n.width);
        if (n.button_style) printf("nodes[%d].button_style=%s;\n", i, n.button_style);
        if (n.label_id) printf("nodes[%d].label_id=%s;\n", i, n.label_id);
        printf("if (%s && %s) {\n", n.parent < 0 ? "1" : n.alternate?format("nodes[nodes[%d].parent].visible",i) :
               format("%s[%d].visible", loop.rows && n.parent<loop.first ? "tree" : "nodes", n.parent),
               n.visible);
        printf("nodes[%d].visible=1;\n", i);
        emit_canvas_arguments(i,loop.rows);
        // Empty slots have no path parameters. Only resolve a link after
        // its parent and row have both become visible.
        for (int j=0;j<n.style_count;++j) if (eq(n.styles[j].key,"href"))
            printf("projecting_link=true;refused_path=false;styles%d[%d].value=%s;"
                   "if(refused_path)styles%d[%d].value=\"\";projecting_link=false;\n",
                   i,j,n.styles[j].value,i,j);
        if (n.tag && eq(n.tag,"video")) {
            printf("nodes[%d].text=%s;\n",i,n.text);
            attach_video_assets(i);
        } else if (n.tag && eq(n.tag,"image") && !n.asset) {
            printf("nodes[%d].text=%s;\n",i,n.text);
            attach_image_assets(i);
            if (modern && target && eq(target,"android") && n.icon)
                attach_glyph(format("nodes[%d]",i),n.icon,false);
            else if (changing_glyphs && !n.icon) printf("select_glyph(&nodes[%d]);\n",i);
        } else if (n.text && n.kind==EX_TEXT && !n.tag && location_span(n.text)) {
            printf("{NavText v=%s;nodes[%d].text=v.bytes;nodes[%d].text_size=v.size;}\n",location_span(n.text),i,i);
        } else if (n.text && n.kind == EX_TEXT && lazy_ranges) {
            if (derive_budget) puts("derive_calls=0;");
            puts("rendering_text=true;refused_text=false;");
            printf("nodes[%d].text=%s;\n", i, n.text);
            printf("rendering_text=false;if(refused_text)nodes[%d].text=NULL;\n", i);
        } else if (n.text) printf("nodes[%d].text=%s;\n", i, n.text);
        if (n.label) printf("nodes[%d].label=%s;\n", i, n.label);
        if (n.placeholder) printf("nodes[%d].placeholder=%s;\n", i, n.placeholder);
        if (n.disabled) printf("nodes[%d].disabled=%s;\n", i, n.disabled);
        if (n.pressed) printf("nodes[%d].pressed=1+(%s);\n", i, n.pressed);
        if (n.checked) printf("nodes[%d].checked=%s;\n", i, n.checked);
        puts("}");
        Template t=templates[i];
        if(t.sequence)
            printf("reset_window(&windows[%d],%d,%d,nodes[%d].visible?%s:NULL);\n",t.slot,i,t.period,i,t.sequence);
        if (loop.rows && i==loop.first+loop.size-1) {
            puts("}}");
            i+=(loop.rows-1)*loop.size;
            loop=(Repeat){0};
        }
        if(template_count && !loop.rows) puts("}");
    }
    // Resolve after projection so a label can refer to a later sibling.
    for (int i=0; i<count; ++i) {
        Node *n = &nodes[i];
        for (int j=0; j<n->style_count; ++j) {
            // For a bound dialog the browser already resolves the ID. A
            // synthesized aria-label would print the prompt twice.
            if (n->dialog_binding || !eq(n->styles[j].key,"aria-labelledby")) continue;
            printf("if(nodes[%d].visible){static char label[CAP];"
                   "resolve_label(nodes,%d,%d,label,nodes[%d].styles[%d].value);}" "\n",i,count,i,i,j);
            break;
        }
    }
    if (presentation) puts("project_layers(nodes,sizeof nodes/sizeof nodes[0],&model.dialog);");
    if (resource_count && !template_count && !panel_count)
        publish_sources();
    puts("}");
    puts("static int dispatch(int i,const char *value) {\n(void)value;");
    if (property_path) puts("pending.property_action=0;");
    emit_repeat_calls(false);
    puts("switch(i) {");
    if (router) {
        printf("case -1: %s return 1;\n", back_call ? back_call :
               "nav_apply(route_table,&pending.nav,pending.tabs,NAV_BACK,\"\");");
        if (navigate_call) printf("case -2: %s return 1;\n", navigate_call);
        else if (split_outlet || mounted_fragments || guard_route || window_commands)
            puts("case -2: return nav_apply(route_table,&pending.nav,pending.tabs,NAV_OPEN,value);");
        else puts("case -2: return nav_apply(route_table,&pending.nav,pending.tabs,NAV_GO,value);");
    }
    for (int i = 0; i < count; ++i) {
        if (repeats[i].rows) {
            i+=repeats[i].size*repeats[i].rows-1;
            continue;
        }
        if (nodes[i].call) printf("case %d: %s return 1;\n", i, nodes[i].call);
    }
    puts("default: return 0;\n}\n}");
    puts("#ifdef EX_TEST");
    if (observe_sounds) {
        puts("#define EX_TEST_SOUNDS 1\nstatic bool test_sound(const char *,double,bool);");
        puts("static const char *const test_sound_files[]={");
        for (int i=0;i<sound_count;++i) printf("%s,\n",declared_sounds[i]);
        puts("NULL};");
    }
    if (property_path) emit_properties();
    puts("static bool test_pending_providers(void) {");
    for (int i = 0; i < provider_count; ++i)
        if (pending_reads[i] && !eq(pending_reads[i], "0"))
            printf("if (!!(%s)) return true;\n", pending_reads[i]);
    puts("return false; }\nint find(const char *id);\nint ex_tests(void) {\nint errors=0;");
    for (int i = 0; i < steps; ++i)
        puts(tests[i]);
    if (property_path) property_totals();
    puts("errors+=test_clock_failures;");
    printf("printf(\"%d tests, %%d failures\\n\",errors);\n", cases);
    puts("return errors;\n}\n#endif\n#endif");
}
