// State, action declarations and atomic updates.
static bool blur_used, focus_target_used;
static bool stop_events;
static char *catalog_home, *product_resource_name;
static Action *catalog_scroll;
static const char *catalog_page_key, *catalog_page_list;
static const char *catalog_scroll_write(int index) {
    const struct TaskWrite *write = &task_writes[index];
    if (write->owner != catalog_scroll - actions) return NULL;
    Binding *state = lookup(write->name);
    if (!state || state->name != write->name || !state->writable || state->value.type != NUMBER) return NULL;
    return state->value.code;
}
static bool bind_catalog_scroll(Action *handler) {
    if (!handler || handler->count != 3 || handler->types[0] != NUMBER || handler->types[1] != NUMBER ||
        !scroll_event_type || handler->types[2] != scroll_event_type) return false;
    if (catalog_scroll) return handler == catalog_scroll;
    catalog_scroll = handler;
    for (int i = 0; i < task_write_count; ++i) {
        const char *slot = catalog_scroll_write(i);
        if (!slot) continue;
        if (catalog_page_key && slot != catalog_page_key) {
            catalog_page_key = NULL;
            break;
        }
        catalog_page_key = slot;
    }
    return true;
}

// A listener can update several numbers. The indicator compares the
// selected position with the index of a row in the same list.
static void catalog_page_comparison(const char *left, const char *right) {
    const char *slot = left == catalog_row_index ? right : right == catalog_row_index ? left : NULL;
    if (!slot) return;
    for (int i = 0; i < task_write_count; ++i) {
        if (slot != catalog_scroll_write(i)) continue;
        if (catalog_page_key && catalog_page_key != slot) fail("ambiguous scroll position");
        catalog_page_key = slot;
        return;
    }
}
static int catalog_page_index(const char *key);
// Before a name, these words start statements. Before parentheses they name callbacks.
static bool statement_verb(const char *word) {
    char *saved=p;
    if (take(word)) {
        space();
        if (alpha(*p)) return true;
    }
    p=saved;
    return false;
}
// Dedicated media and document hosts dispatch their own commands.
static bool uses_generic_host(void) {
    return !duo && !local_chat && !chat_history && !player && !files_app &&
        !sheet_app && !input_shape && !caltrain;
}
static int presentation_commands;
static int state_number_limit[MAX_LINES];
static bool editing_rows, editing_state[MAX_LINES];
static Type initial_list_type(const char *id);
static Type sheet_edits;
static bool sheet_record(Type t) {
    if (!sheet_edits) return false;
    if (t==sheet_edits) return true;
    const Shape *selection=worker_record(t);
    return selection && selection->count==6 &&
           provider_has_field(t,"row",NUMBER) && provider_has_field(t,"column",NUMBER) &&
           provider_has_field(t,"anchorRow",NUMBER) && provider_has_field(t,"anchorColumn",NUMBER) &&
           provider_has_field(t,"whole",STRING) && provider_has_field(t,"protectDraft",BOOL);
}
static void select_sheet_storage(Type edits) {
    sheet_edits=edits;
    // The input provider can follow its state. Keep any storage
    // already referenced by generated actions unchanged.
    if (action_count) return;
    for (int i=0;i<bound;++i) {
        Binding *b=&bindings[i];
        if (b->writable && sheet_record(b->value.type) && !strncmp(b->value.code,"model.s",7))
            small_state[atoi(b->value.code+7)]=true;
    }
}
static int sheet_slot(const Binding *resource) {
    if (sheet_app && resource) for (int i=0;i<provider_count;++i)
        if (resource->name==provider_names[i]) return sheet_slots[i]-1;
    return -1;
}
static void state_decl(void) {
    if (states==MAX_LINES) fail("too many state fields");
    char *id = name();
    bool typed = take(":");
    Type t = typed ? type() : NUMBER;
    int capacity=typed ? declared_limit : 0;
    if(typed && take("?")) t|=OPTIONAL;
    if (t==NUMBERS) {
        state_number_limit[states]=declared_limit;
        if (declared_flags) t=BOOLS;
    }
    need("=");
    if (!typed && router) {
        char *start=p;
        if (take(router) && end()) {
            field[states]=format("Navigation s%d;NavStack savedTabs%d[%d];",states,states,tab_count);
            init[states]=save_router("model",states);
            saved_stacks[states]=format("(&model.savedTabs%d[model.s%d.selected])",states,states);
            bind(id,(Expr){STACK,saved_stacks[states]},true);
            ++states;
            next();
            return;
        }
        p=start;
    }
    number_extent=0;
    Expr e;
    if (typed && (t & OPTIONAL) && take("none")) e = (Expr){t, "NULL"};
    else if (typed && (t & ARRAY) && !(t & OPTIONAL) && take("[]")) e = (Expr){t, "NULL"};
    else {
        collect_video_literal();
        e = expression(0);
    }
    if (typed && (t==NUMBERS || t==BOOLS || id_list(t))) e=typed_empty(e,t);
    if (typed && t==NUMBERS && e.type==RANGE) e=typed_argument(e,t);
    if (typed) as(e, t);
    bool open=!typed && e.type==LIST && empty_literal(e);
    if (open) {
        Type inferred=initial_list_type(id);
        if (id_list(inferred)) { e.type=inferred; open=false; }
    }
    if (id_list(t)) check_list_length(e,capacity,"type-state-initializer");
    if (!typed && untyped_none(e)) e.type = OPEN_OPTION;
    Type binding_type = typed ? t : e.type;
    char *key = format("s%d", states);
    char *target = format("model.%s", key);
    if (editing_rows) {
        if (e.type>STRING) fail("numeric editor rows require scalar local state");
        editing_state[states]=true;
        target=format("%s[editor_slot]",target);
        key=format("%s[EX_EDITOR_ROWS]",key);
    }
    if (take("persist")) keep_state(id, target, binding_type, typed);
    if (e.type >= RECORD) {
        small_state[states]=sheet_record(binding_type);
        field[states] = format("const Json *%s;", key);
        init[states++] = format("%s=%s;", target, e.code);
        bind(id, (Expr){binding_type, target}, true);
        next();
        return;
    }
    if (stored_text(e.type)) e.type = STRING;
    if (id_list(e.type)) e.type = LIST;
    if (e.type > LIST && e.type!=NUMBERS && e.type!=BOOLS && e.type!=RANGE) fail("unsupported state type");
    field[states] = format("%s %s%s;",
                           e.type == STRING ? "char"
                           : e.type == LIST ? "List"
                                            : ctype_name(e.type),
                           key, e.type == STRING ? "[CAP]" : "");
    init[states++] = assign(target, e);
    bind(id, (Expr){binding_type, e.type == LIST ? format("&%s", target) : target}, true);
    if (open || (id_list(t) && capacity<EX_ROWS))
        track_list(bindings[bound-1].value,id,open ? 0 : capacity,open);
    if (binding_type==NUMBERS || binding_type==BOOLS || binding_type==RANGE)
        bindings[bound-1].number_extent=typed ? state_number_limit[states-1] : number_extent;
    next();
}
// Action reads use the snapshot taken before the first assignment. Track
// scalar writes on the current block path, including enclosing blocks.
// Sibling branches and separate actions must never inherit those writes.
typedef struct { const Binding *state; int line; } ActionWrite;
static ActionWrite action_writes[MAX_LINES];
static int write_count;
// Defer opening a string assigned by an action until it is actually used
// as a video source. Other strings named assets/... remain ordinary data.
static struct VideoWrite { char *state, *literal; } video_writes[MAX_LINES];
static int video_write_count;
static void collect_video_writes(const char *state) {
    char *saved=p;
    for (int j=0; j<video_write_count; ++j) if (eq(video_writes[j].state,state)) {
        p=video_writes[j].literal;
        collect_video_literal();
    }
    p=saved;
}
static void check_action_read(const Binding *b) {
    if (!write_count) return;
    int i=(int)(b-bindings);
    int through=look_bindings[i].name==b->name ? look_bindings[i].through : 0;
    for (int j=0;j<write_count;++j) {
        ActionWrite w=action_writes[j];
        if (b==w.state || (through && reads_name(through,w.state->name)))
            fail("analyze-read-after-assign: '%s' was assigned at line %d, save its value in a let binding",
                 w.state->name,w.line);
    }
}
#include "compile-command-checks.h"

// Checkpoint restoration writes the optional note passed to checkpointDraft.
// The discard completion clears that state and copies the edit counter into
// the committed counter. Keep unrelated branches and delete targets separate.
typedef struct {
    const char *action, *draft, *value, *edits, *committed;
    bool ambiguous;
} NoteBlock;
static NoteBlock note_blocks[MAX_LINES+1];
static void note_assignment(Expr state, Expr value) {
    NoteBlock *block=&note_blocks[send_block];
    block->action=current_action->name;
    if (state.type==(notes.note|OPTIONAL)) {
        if (block->draft && !eq(block->draft,state.code)) block->ambiguous=true;
        block->draft=state.code;
        block->value=value.code;
    } else if (state.type==NUMBER && !eq(state.code,value.code) && note_state(value)) {
        for (int j=2;j<4;++j)
            if (eq(state.code,notes.inputs[j]) || eq(value.code,notes.inputs[j])) return;
        if (block->committed && !eq(block->committed,state.code)) block->ambiguous=true;
        block->edits=value.code;
        block->committed=state.code;
    }
}
static void note_checkpoint(const char *arg) {
    for (int i=send_block;i;i=send_blocks[i].parent) {
        NoteBlock *block=&note_blocks[i];
        if (!block->draft || !eq(block->value,arg)) continue;
        if (block->ambiguous || (notes.draft && !eq(notes.draft,block->draft)))
            fail("ambiguous checkpointDraft state");
        notes.draft=block->draft;
        return;
    }
    fail("checkpointDraft requires its note in an optional state");
}
static void resolve_note_checkpoint(void) {
    if (!notes.draft || !notes.discard) fail("note store requires checkpointDraft and discardDraft");
    for (int i=1;i<=send_block_count;++i) {
        NoteBlock *block=&note_blocks[i];
        if (!block->action || !eq(block->action,notes.discard) || !block->draft ||
            !eq(block->draft,notes.draft) || !eq(block->value,"NULL") || !block->edits) continue;
        if (block->ambiguous || (notes.edits && (!eq(notes.edits,block->edits) ||
                                                !eq(notes.committed,block->committed))))
            fail("ambiguous discardDraft counters");
        notes.edits=block->edits;
        notes.committed=block->committed;
    }
    if (!notes.edits) fail("discardDraft completion must clear the draft and acknowledge edits");
}

// The same name may denote a state in an assignment and a host command in a call.
static bool action_assignment(void) {
    char *start=p;
    while (part(p)) ++p;
    space();
    bool assigning=*p=='=';
    p=start;
    if (!assigning) return false;

    char *id=name();
    if (router && eq(id, router)) {
        emit(nav_statement());
        return true;
    }
    int m=mutation_index(id);
    if(m<mutation_count) {
        task_write(lookup(id));
        need("=");
        bool buffered=(mutations[m].queue || mutations[m].parallel) && source_count;
        if (buffered && take("some")) {
            Type t = mutations[m].type;
            if (t < RECORD) fail("expected a record response");
            need("(");
            char *value = as(expression(0), t);
            need(")");
            emit(format("pending.replies[%d]=(Result){.pending=pending.replies[%d].pending,"
                        ".external=save_patch(http_answers[%d],model.replies[%d].external,%s)};",
                        m,m,http_queue_index(m),m,value));
            return true;
        }
        need("none");
        if (buffered)
            emit(format("pending.replies[%d]=(Result){.pending=pending.replies[%d].pending};",m,m));
        else emit(format("pending.replies[%d]=(Result){0};",m));
        if (test_oracle)
            emit(format("#ifdef EX_ORACLE_MUTATIONS\npending.sends[%d]=(TestSend){"
                        ".version=model.sends[%d].version};\n#endif", m, m));
        if(storm_used) emit(format("storm_cancel(&pending.storm,%d);",m));
        return true;
    }
    Binding *b = lookup(id);
    if (!b || !b->writable) fail("expected a state assignment, got '%s'", id);
    task_write(b);
    need("=");
    if (web_target && b->value.type==STRING) {
        space();
        if (!strncmp(p,"\"assets/",8)) {
            if (video_write_count==MAX_LINES) fail("too many media sources");
            video_writes[video_write_count++]=(struct VideoWrite){b->value.code,p};
        }
    }
    int snapshot=saved_router(b);
    if (snapshot>=0) {
        need(router);
        emit(save_router("pending",snapshot));
        return true;
    }
    bool patch = false;
    Expr rhs = (b->value.type & ARRAY) && take("[]") ?
               (Expr){b->value.type,"NULL"} : parse_expression(0, b->value.code, &patch);
    constrain_list(b,rhs);
    if (b->value.type==NUMBERS || b->value.type==BOOLS || id_list(b->value.type))
        rhs=typed_empty(rhs,b->value.type);
    if (b->value.type==NUMBERS && rhs.type==RANGE) rhs=typed_argument(rhs,NUMBERS);
    if (rhs.type & OPTIONAL) {
        if (untyped_none(rhs) && (b->value.type & OPTIONAL)) rhs.type = b->value.type;
        else write_option(b, rhs);
    }
    as(rhs, b->value.type);
    if (fieldbook && current_action) note_assignment(b->value,rhs);
    style_write(b);
    if (check_only) record_worker_write(b);
    if (web_target && (rhs.type==NUMBER || rhs.type==BOOL || stored_text(rhs.type)) &&
        !eq(rhs.code,b->value.code)) {
        if (write_count==MAX_LINES) fail("too many state assignments");
        action_writes[write_count++]=(ActionWrite){b,line};
    }
    const char *key = b->value.code + strlen("model.") + text_list(rhs.type);
    if (patch) {
        if (small_state[atoi(key + 1)]) fail("expected a record field");
        emit(format("pending.%s=save_patch(%s_storage,model.%s,%s);", key, key, key, rhs.code));
    } else emit(assign(format("pending.%s", key), rhs));
    return true;
}

// Keep the candidate and its children in the same action. The predicate
// of every can then read the candidate, its child, and action parameters.
static Expr find_rows(Expr rows, bool every) {
    if (!(rows.type & ARRAY) || !worker_record(rows.type & ~ARRAY)) fail("expected a record array");
    need("."); need(every ? "every" : "find"); need("(");
    char *key = name();
    need("=>");
    int saved = bound, slot = local++;
    char *list = format("items%d", slot), *row = format("l%d", slot);
    Expr candidate = {rows.type & ~ARRAY, row};
    bind(key, candidate, false);
    emit(format("const Json *%s=%s,*%s=%s?%s->first:NULL;", list, rows.code, row, list, list));
    emit(format("for(;%s;%s=%s->next){", row, row, row));
    if (every) {
        char *test = as(expression(0), BOOL);
        emit(format("if(!(%s))break;}", test));
    } else {
        need(key); need(".");
        Expr match = find_rows(record_member(candidate), true);
        emit(format("if(%s)break;}", match.code));
    }
    bound = saved;
    need(")");
    return every ? (Expr){BOOL, format("!%s", row)} : (Expr){candidate.type | OPTIONAL, row};
}

static bool nested_find(bool field) {
    if (field) {
        if (!take(".")) return false;
        name();
    }
    if (!take(".") || !take("find") || !take("(")) return false;
    space();
    if (!alpha(*p)) return false;
    char *key = name();
    if (!take("=>") || !take(key) || !take(".")) return false;
    name();
    return take(".") && take("every");
}

static bool find_every(char *id) {
    char *start = p;
    space();
    Binding *source = alpha(*p) ? lookup(name()) : NULL;
    char *member = p;
    bool field = source && worker_record(source->value.type);
    if (!source || (!field && !(source->value.type & ARRAY)) || !nested_find(field)) {
        p = start;
        return false;
    }
    p = member;
    check_action_read(source);
    Expr rows = source->value;
    if (field) {
        need(".");
        rows = record_member(rows);
    }
    bind(id, find_rows(rows, false), false);
    return true;
}

static void request_page(char *key, bool more) {
    int page = catalog_page_index(key);
    if (page >= 0) {
        // Local pages have no outstanding transport failures to retry.
        if (more) emit(format("shop_next(%d);", page));
        return;
    }
    task_write(lookup(key));
    int slot = resource_index(key);
    if (resources[slot].pages)
        emit(format("pending.refresh[%d]|=%s;", slot, more ? "PAGE_MORE" : "PAGE_RETRY"));
    else if (more) fail("more requires a paginated resource");
    else emit(format("if(source_failed(&resources[%d])) pending.refresh[%d]=1;", slot, slot));
}
static void body(int parent) {
    enter();
    if (send_block_count==MAX_LINES) fail("too many action blocks");
    send_blocks[++send_block_count].parent=send_block;
    if (!send_block) action_block[current_action-actions]=send_block_count;
    send_block=send_block_count;
    int prior_writes=write_count;
    int level = block(parent), saved = bound;
    while (indent == level) {
        if (take("if")) {
            OriginBranches branches={.start=origin.path};
            emit(format("if (!!(%s)) {", as(expression(0), BOOL)));
            body(level);
            while (indent == level) {
                bool elif=take("elif");
                if (!elif && !take("else")) break;
                origin_branch(&branches,false);
                if (elif || take("if")) {
                    emit(format("} else if (!!(%s)) {", as(expression(0), BOOL)));
                    body(level);
                    continue;
                }
                emit("} else {");
                body(level);
                break;
            }
            origin_branch(&branches,true);
            emit("}");
            continue;
        }
        if(take("match")){match_statement(level);continue;}
        if (action_assignment()) {
            next();
            continue;
        }
        check_host_call();
        char *platform=platform_action(action_count-1);
        if(platform) emit(platform);
        else if (local_chat && take("setRangeText")) {
            need("("); need("\"draft\""); need(",");
            char *value=as(expression(0),STRING);
            need(","); need("0"); need(","); need("4096"); need(","); need("\"end\""); need(")");
            Action *edit=find_action("edit");
            if (!edit || edit->count!=1 || edit->types[0]!=STRING) fail("missing draft edit action");
            emit(format("act%td(%s);",edit-actions,value));
        }
        else if (take("stopPropagation")) {
            need("(");need(")");
            // Native keydown already dispatches once at the innermost handler.
            if (web_target && uses_generic_host()) {
                stop_events=true;
                emit("pending.stopped=1;");
            }
        } else if (take("preventDefault")) {
            need("(");
            need(")");
            emit("pending.prevented=1;");
        }
        else if (duo && take("blur")) {need("(");need(")");emit("pending.duo_blur=1;");}
        else if (take("blur")) {
            blur_used=effects_used=true;
            need("(");
            if (take(")")) emit("control_effect(\"blur\",NULL,NULL);");
            else {
                emit(format("control_effect(\"blur\",\"id\",%s);",as(expression(0),STRING)));
                need(")");
            }
        }
        else if (!caltrain && take("focus")) {
            ++presentation_commands;
            need("(");
            if (take(")")) {
                if (web_target && !current_action->focus_line) {
                    current_action->focus_line=line;
                    current_action->focus_path=path;
                }
                focus_used=true;
                emit("request_focus(NULL);");
            } else {
                focus_target_used=targets=true;
                emit(format("request_focus(%s);",as(expression(0),STRING)));
                need(")");
            }
        } else if (fence_import && take("removeGeofence")) {
            need("("); need("name"); need("=");
            emit(format("fence_request(&pending.fences,-1,1,%s,0,0,0);",as(expression(0),STRING)));
            need(")");
        } else if (fence_import && notification_import && take("showNotification")) {
            need("("); need("title"); need("=");
            char *title=as(expression(0),STRING);
            need(",");need("body");need("=");
            char *body=as(expression(0),STRING);
            need(")");
            emit(format("copy_text(pending.fences.title,%s);copy_text(pending.fences.body,%s);",title,body));
        } else if (take("requestFullscreen")) {
            targets=true;
            need("(");
            emit(format("pending.screen_request=%s;",string()));
            need(")");
        } else if (origin.name && statement_verb("write")) {
            emit(origin_write_statement());
        } else if (statement_verb("send")) {
            emit(send_stmt());
        } else if (caltrain && (take("deliveryActivate") || take("reload"))) {
            need("(");need(")");
        } else if (take("setScheme")) {
            ++presentation_commands;
            scheme_used=true;
            need("(");
            emit(format("copy_text(pending.scheme,%s);control_effect(\"setScheme\",\"scheme\",pending.scheme);",
                        as(expression(0),STRING)));
            need(")");
        } else if (take("setMode")) {
            emit(set_mode());
        } else if ((web_target || shop_app) && statement_verb("more")) {
            request_page(name(), true);
        } else if ((web_target || shop_app) && statement_verb("retry")) {
            request_page(name(), false);
        } else if (statement_verb("refresh")) {
            if (current_action) current_action->refreshes=true;
            char *which=name();
            Binding *resource=lookup(which);
            task_write(resource);
            int sheet=sheet_slot(resource);
            // Device facts already sample the current host state on every commit.
            if (wall_binding(which)) emit("request_wall_sample();");
            else if (!shop_http && catalog_home && eq(which, catalog_home)) emit(";");
            else if (resource && resource->name == product_resource_name) emit(";");
            else if (device_binding(which)) emit(";");
            else if (oracle_index(which)>=0) emit(format("oracle[%d].dirty=true;",oracle_index(which)));
            else if (sheet>=0) emit(format("sheet_refresh(%d);",sheet));
            else if (fieldbook && resource && resource->name==notes.binding) emit(";");
            else if (chat_history && document_refresh(resource))
                emit("emit_effect(&pending.effects,\"openDocument\",&(Json){.kind=J_OBJECT});");
            else if(storm_counter && eq(which,storm_counter)) emit("storm_sample(&pending.storm);");
            else if (reporter && eq(which,reporting_name)) {
                emit(format("service_start(&pending.calls[%d],%s);",reporting_slot,services[reporting_slot].args));
            } else {
                int slot=resource_index(which);
                const ResourceDecl *r=&resources[slot];
                if (!r->pages && !r->events && !r->family && !r->completion) http_members=true;
                emit(format("pending.refresh[%d]=1;",slot));
            }
        } else if (statement_verb("let")) {
            char *id = name();
            need("=");
            if (find_every(id)) {
                next();
                continue;
            }
            bool opening = router && take("open");
            if (opening || (router && take("go"))) {
                need("("); need(router); need(",");
                char *start = p;
                char *url=as(look_expression(&address_reads,true),STRING);
                check_location(start, p, url);
                need(")");
                int slot=local++;
                emit(format("Navigation preview%d_nav=model.nav;NavStack preview%d[%d];"
                            "for(int j=0;j<%d;++j) preview%d[j]=model.tabs[j];"
                            "nav_apply(route_table,&preview%d_nav,preview%d,%s,%s);",
                            slot,slot,tab_count,tab_count,slot,slot,slot,opening ? "NAV_OPEN" : "NAV_GO",url));
                bind(id,(Expr){STACK,format("(&preview%d[preview%d_nav.selected])",slot,slot)},false);
                next(); continue;
            }
            space();
            if (*p && (p[strlen(p)-1]=='{' || p[strlen(p)-1]=='(')) {
                char endchar=p[strlen(p)-1]=='{' ? '}' : ')';
                char *value=p;
                do {
                    p+=strlen(p);next();
                    if (indent<level) fail("unclosed match");
                    value=format("%s %s",value,p);
                } while (*p!=endchar);
                p=value;
            }
            Expr e = expression(0);
            if (e.type == VISIT_IDS) {
                bind(id, e, false);
                next();
                continue;
            }
            char *temp = format("l%d", local++);
            emit(format("%s %s=%s; (void)%s;", ctype_name(e.type), temp, e.code, temp));
            bind(id, (Expr){e.type, temp}, false);
        } else {
            char *id = name();
            need("(");
            Binding *callback=lookup(id);
            if (callback && callback->value.type == CALLBACK) {
                ActionCall call=callback_call(callback->value);
                action_arguments(&call,false);
                if(call.count!=call.action->count) fail("wrong argument count for '%s'",id);
                action_link(current_action,call.action);
                if (origin.name) origin_step(WRITE_CALLBACK,(int)(call.action-actions));
                emit(format("act%td(%s);",call.action-actions,call.args));
            } else emit(forward(id,true));
        }
        next();
    }
    bound = saved;
    write_count=prior_writes;
    send_block=send_blocks[send_block].parent;
    --depth;
}

#include "compile-inference.h"

// A parameter without an annotation can get its type from its assignment.
// An option initialized with none can also need its caller's type.
static Type inferred_type(int level, const char *param, const char *action, int index) {
    char *saved = p, *after = cursor;
    int old_line = line, old_indent = indent;
    Type t = STRING;
    bool from_caller=false;
    for (;;) {
        p += strlen(p);
        next();
        if (indent <= level) break;
        if (!alpha(*p)) continue;
        Binding *target = lookup(name());
        if (target && target->writable && take("=")) {
            if (take(param) && end()) {
                t=target->value.type;
                from_caller=false;
                break;
            }
            if (take("some") && take("(") && take(param) && take(")") && end()) {
                Type slot=target->value.type;
                if (slot==OPEN_OPTION) from_caller=true;
                else if (slot&OPTIONAL) {
                    t=slot&~OPTIONAL;
                    from_caller=false;
                    break;
                }
            }
        }
    }
    if (from_caller && !index) {
        Type supplied=view_argument_type(level,action);
        if (supplied!=OPEN_VALUE) t=supplied;
    }
    p = saved;
    cursor = after;
    line = old_line;
    indent = old_indent;
    return t;
}

// A failure arm has the action language and captures this component's
// props. Its error binding points at the just-delivered response.
static void failure_handler(int index) {
    int level=indent, saved=bound;
    need("on"); need("failed"); need("(");
    char *key=name();
    need(")");
    char *error=mutations[index].parallel ? "result_error(parallel_failure)" :
                format("result_error(&model.replies[%d])",index);
    bind(key,(Expr){request_failure_type(),error},false);
    if (action_count==MAX_LINES) fail("too many actions");
    current_action=&actions[action_count];
    current_action->name="";
    current_action->web_reachable=true;
    emit(format("static void act%d(void) {",action_count++));
    mutations[index].failure=action_count;
    failure_handlers=true;
    body(level);
    emit("}");
    current_action=NULL;
    bound=saved;
}

static Type reorder_type;
static void action(int level) {
    origin.path=0;
    char *id = name();
    check_host_declaration(id);
    if (find_action(id) || lookup(id)) fail("duplicate action '%s'", id);
    int saved = bound;
    if(action_count==MAX_LINES) fail("too many actions");
    Action *a = &actions[action_count];
    a->name = id;
    char *args = "";
    if (take("(") && !take(")")) {
        do {
            if (a->count >= MAX_ARGS) fail("too many action parameters");
            int i = a->count++;
            a->params[i] = name();
            if (take(":")) {
                if (take("ReorderEvent")) {
                    if (!reorder_type) reorder_type=imported_shape((Shape){.name="ReorderEvent",
                        .fields={"from","to"},.types={STRING,STRING},.count=2});
                    a->types[i]=reorder_type;
                } else a->types[i]=type();
                if (take("?")) a->types[i]|=OPTIONAL;
            } else a->types[i]=inferred_type(level,a->params[i],id,i);
            char *arg = format("a%d", i);
            args = format("%s%s%s %s", args, i ? "," : "", ctype_name(a->types[i]), arg);
            for (int k=saved;k<bound;++k)
                if(eq(bindings[k].name,a->params[i]))fail("duplicate parameter");
            if (bound==MAX_LINES) fail("too many names");
            bindings[bound++]=(Binding){a->params[i],{a->types[i],arg},false,0};
        } while (take(","));
        need(")");
    }
    emit(format("[[maybe_unused]] static void act%d(%s) {", action_count++, *args ? args : "void"));
    for (int i = 0; i < a->count; ++i)
        emit(format("(void)a%d;", i));
    emit("if(overflow)return;");
    current_action=a;
    body(level);
    a->write_path=origin.path;
    current_action=NULL;
    emit("}");
    bound = saved;
}

enum { PRESS, INPUT, CHANGE, RANGE_INPUT, FOCUS_INPUT, WHEEL_INPUT, POINTER_INPUT, HOVER_INPUT, RESIZE_INPUT, SNAP_INPUT, SELECT_INPUT, COMPOSE_INPUT, TOGGLE_INPUT, INTERSECT_INPUT, SCROLL_INPUT, ATOM_INPUT, TAP_INPUT };
static const char *event_payload;
static int press_action;
static bool web_clicks;
// A control and a component binding both read the live state. The setter
// patches the pending record so a sibling edit in the same action survives.
static Expr binding_value(Binding *state,char **member) {
    if (!state || !state->writable) fail("expected a writable binding");
    Expr value=state->value;
    if (!take(".")) return value;
    if (value.type<RECORD || value.type>=ARRAY || strncmp(value.code,"model.s",7) ||
        small_state[atoi(value.code+7)]) fail("expected a writable record");
    Shape *shape=&shapes[value.type-RECORD];
    *member=name();
    for (int i=0;i<shape->count;++i) {
        if (!eq(*member,shape->fields[i])) continue;
        Type t=shape->types[i];
        if (t!=STRING && t!=NUMBER && t!=BOOL && !id_type(t)) fail("expected a scalar field binding");
        return project(t,format("json_member(%s,\"%s\")",value.code,*member));
    }
    fail("unknown member %s.%s",shape->name,*member);
}
static char *binding_edit(Binding *state,const char *member,Expr edit) {
    if (strncmp(state->value.code,"model.",6)) fail("expected a scalar or record binding");
    const char *slot=state->value.code+6;
    if (!member) return assign(format("pending.%s",slot),edit);
    require_object_fields(shapes[state->value.type-RECORD].count);
    const char *entry=stored_text(edit.type) ? format(".kind=J_STRING,.text=%s",edit.code) :
                      edit.type==BOOL ? format(".kind=J_BOOL,.number=%s",edit.code) :
                      format(".kind=J_NUMBER,.number=slot_number(%s)",edit.code);
    return format("pending.%s=save_patch(%s_storage,model.%s,"
                  "update_record(&objects[%d],pending.%s,&(Json){.key=\"%s\",%s},1));",
                  slot,slot,slot,builder_count++,slot,member,entry);
}
// A browser can report both input and change for one toggle. Change
// carries the same checked bit even when input already rendered. The
// ordinary press API supplies an empty string and inverts the model.
static char *const web_checked="(*value?equal(value,\"true\"):!nodes[i].checked)";
// A single-choice menu has no editable text selection. Expose the
// printed value in the optional InputEvent as well as the typed argument.
static char *choice_event(void) {
    return object_call("{.key=\"value\",.kind=J_STRING,.text=value},"
        "{.key=\"checked\",.kind=J_BOOL},"
        "{.key=\"selectionStart\",.kind=J_NUMBER},"
        "{.key=\"selectionEnd\",.kind=J_NUMBER},"
        "{.key=\"selectionDirection\",.kind=J_STRING,.text=\"none\"},"
        "{.key=\"inputType\",.kind=J_STRING,.text=\"\"},"
        "{.key=\"data\",.kind=J_NULL},"
        "{.key=\"cancelable\",.kind=J_BOOL},"
        "{.key=\"isComposing\",.kind=J_BOOL},",9);
}
static char *invoke_handler(int event, bool direct, Type *choice) {
    char *id = name();
    ActionCall call={find_action(id),0,""};
    if (!call.action) {
        Binding *callback=lookup(id);
        if(callback && callback->value.type==CALLBACK) call=callback_call(callback->value);
    }
    Action *a=call.action;
    if(!a && direct && (modern || live_list) && (event==PRESS || event==FOCUS_INPUT))
        return forward(id,take("("));
    if (!a) fail("unknown action '%s'", id);
    if (take("(")) action_arguments(&call,direct);
    if (!direct) return callback_value(call).code;
    action_link(NULL,a);
    int n=call.count;
    event_payload=a->count>n ? a->params[a->count-1] : NULL;
    char *args=call.args;
    if (event==PRESS && n+1==a->count && a->types[n]==MOUSE) {
        bool desktop=files_app || sheet_app;
        if (!desktop && web_target && uses_generic_host()) web_clicks=true;
        if (desktop || web_clicks) {
            args=format("%s%s&%s",args,n?",":"",desktop?"shortcut_event":"click_event");
            ++n;
        }
    }
    if (event==TAP_INPUT) {
        if (n<a->count) {
            if (n+1!=a->count || !tap_event_type || a->types[n]!=tap_event_type)
                fail("type-handler-payload: expected a final TapEvent in '%s'",id);
            args=format("%s%s&tap",args,n?",":"");
            ++n;
        }
    } else if (event==INTERSECT_INPUT || event==SCROLL_INPUT) {
        if (event==SCROLL_INPUT) {
            if (n+2>a->count || a->types[n]!=NUMBER || a->types[n+1]!=NUMBER)
                fail("expected scroll offsets in '%s'",id);
            args=format("%s%sjson_num(json_member(camera,\"scrollLeft\")),json_num(json_member(camera,\"scrollTop\"))",
                        args,n?",":"");
            n+=2;
        }
        if (n<a->count) {
            Type type=event==INTERSECT_INPUT ? intersection_event_type : scroll_event_type;
            if (!type || a->types[n]!=type) fail("wrong visibility event type in '%s'",id);
            args=format("%s%scamera",args,n?",":"");
            ++n;
        }
    } else if (event==SELECT_INPUT || event==COMPOSE_INPUT || event==TOGGLE_INPUT) {
        if (event==COMPOSE_INPUT) {
            if (n==a->count || a->types[n]!=STRING) fail("expected composition value");
            args=format("%s%sjson_text(json_member(camera,\"value\"))",args,n?",":"");
            ++n;
        }
        if (n<a->count) {
            Type type=event==SELECT_INPUT ? input_event_type :
                      event==COMPOSE_INPUT ? composition_event_type : toggle_event_type;
            if (!type || a->types[n]!=type) fail("wrong control event type in '%s'",id);
            args=format("%s%scamera",args,n?",":"");
            ++n;
        }
    } else if (event==FOCUS_INPUT || event==WHEEL_INPUT || event==POINTER_INPUT || event==SNAP_INPUT || event==ATOM_INPUT) {
        // A listener may accept a final event record after authored arguments.
        if (n<a->count) {
            Type type=event==ATOM_INPUT ? atom_event_type : event==FOCUS_INPUT ? focus_event_type :
                      event==POINTER_INPUT ? pointer_event_type :
                      event==SNAP_INPUT ? snap_event_type : wheel_event_type;
            if (!type || a->types[n]!=type)
                fail("expected %s in '%s'",event==ATOM_INPUT ? "AtomEvent" : event==FOCUS_INPUT ? "FocusEvent" :
                     event==POINTER_INPUT ? "PointerEvent" : event==SNAP_INPUT ? "SnapEvent" : "WheelEvent",id);
            args=format("%s%scamera",args,n?",":"");
            if (event==FOCUS_INPUT) focus_events=true;
            ++n;
        }
    } else if (event==RESIZE_INPUT) {
        if (n+2!=a->count || a->types[n]!=NUMBER || a->types[n+1]!=NUMBER)
            fail("expected resize(width: number, height: number)");
        args=format("%s%swidth,height",args,n?",":"");
        n+=2;
    } else if (event==HOVER_INPUT) {
        if (n==a->count || a->types[n]!=BOOL) fail("expected hover(bool)");
        args=format("%s%sequal(data,\"true\")",args,n?",":"");
        ++n;
    } else if (choice) {
        if (n==a->count || (a->types[n]!=STRING && !id_type(a->types[n])))
            fail("type-handler-payload: expected a select value in '%s'",id);
        *choice=a->types[n++];
        args=format("%s%svalue",args,n>1?",":"");
        if (n<a->count && input_event_type && a->types[n]==input_event_type) {
            args=format("%s,%s",args,choice_event());
            ++n;
        }
    } else if (event != PRESS) {
        if (n == a->count || a->types[n] != (event == RANGE_INPUT ? NUMBER : event == CHANGE ? BOOL : STRING))
            fail("expected %s event parameter in '%s'", event == CHANGE ? "bool" : "string", id);
        const char *payload=event==RANGE_INPUT ? "range_value(value)" : "value";
        if (event==CHANGE) payload=web_target ? web_checked : "!nodes[i].checked";
        args = format("%s%s%s",args,n ? "," : "",payload);
        ++n;
    }
    if (n != a->count) fail("wrong argument count for '%s'", id);
    if (event==PRESS) press_action=(int)(a-actions)+1;
    if (property_path) return format("pending.property_action=%td; act%td(%s);", a-actions+1, a-actions, args);
    return format("act%td(%s);", a - actions, args);
}

static char *action_invocation(int event, bool direct) {
    return invoke_handler(event,direct,NULL);
}
static char *handler(int event) {
    press_action=0;
    return action_invocation(event, true);
}
