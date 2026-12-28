#ifdef EX_MAP
const char *ex_map_config(void) { return map_config; }
#else
const char *ex_map_config(void) {return "";}
#endif
static int prevented_event;
int ex_prevented(void) { return prevented_event; }
#ifdef EX_STOP_EVENTS
static int stopped_event;
EX_API(ex_stopped) int ex_stopped(void) { return stopped_event; }
#endif
#ifdef EX_RESIZE_EVENTS
// Border boxes are fractional CSS pixels. Keep both dimensions as numbers
// across the Wasm boundary and apply one action per observed sample.
EX_API(ex_resize) int ex_resize(int i,double width,double height) {
    if (!ex_visible(i) || !(ex_event_mask(i)&EX_RESIZE)) return 0;
    if (!(width>=0 && width<=1e8 && height>=0 && height<=1e8)) return 0;
    pending=model;
    return resize_event(i,width,height) && commit();
}
#endif
#ifdef EX_COMPONENT_EVENTS
#if defined(EX_POINTER_FIELDS) || defined(EX_WHEEL_FIELDS) || defined(EX_CONTROL_EVENTS)
enum { EVENT_OPTIONAL_STRING=-1 };
static const Json *read_event(const EventField *fields,int count,Json *values,const char *data,int len) {
    static char bytes[CAP];
    const Json *record=json_read_into(bytes,CAP,values,count+1,data,len);
    if (!record || record->kind!=J_ARRAY || record->count!=count) return NULL;
    int j=0;
    for (Json *f=record->first;f;f=f->next,++j) {
        if (f->kind!=fields[j].kind &&
            !(fields[j].kind==EVENT_OPTIONAL_STRING && (f->kind==J_NULL || f->kind==J_STRING))) return NULL;
        f->key=fields[j].key;
    }
    values[0].kind=J_OBJECT;
    return values;
}
#endif
int ex_event(int i, int kind, const char *data) {
    prevented_event = 0;
#ifdef EX_STOP_EVENTS
    stopped_event=0;
#endif
    if (!data || !ex_visible(i) || ex_disabled(i) || !(ex_event_mask(i) & kind)) return 0;
    int len = 0;
    while (len < CAP && data[len])
        ++len;
    if (len == CAP || !utf8_valid(data, len)) return 0;
    if (kind==EX_HOVER && !equal(data,"true") && !equal(data,"false")) return 0;
    if (kind==(EX_CHANGE<<19) && ex_kind(i)==EX_TOGGLE && !ex_radio(i) &&
        !equal(data,"true") && !equal(data,"false")) return 0;
    const Json *record = NULL;
#ifdef EX_CONTROL_EVENTS
    if (kind>=EX_CONTROL) {
        int event=kind-EX_CONTROL;
        if (event>=9 || !(ex_control_mask(i)&(1<<event))) return 0;
        static const EventField input[]={
            {"value",J_STRING},{"checked",J_BOOL},{"selectionStart",J_NUMBER},{"selectionEnd",J_NUMBER},
            {"selectionDirection",J_STRING},{"inputType",J_STRING},{"data",EVENT_OPTIONAL_STRING},{"cancelable",J_BOOL},{"isComposing",J_BOOL}
        };
        static const EventField composition[]={{"value",J_STRING},{"data",J_STRING}};
        static const EventField toggle[]={{"oldState",J_STRING},{"newState",J_STRING}};
        static const EventField intersect[]={{"isIntersecting",J_BOOL},{"intersectionRatio",J_NUMBER}};
        static const EventField scroll[]={
            {"scrollLeft",J_NUMBER},{"scrollTop",J_NUMBER},{"scrollWidth",J_NUMBER},{"scrollHeight",J_NUMBER},
            {"clientWidth",J_NUMBER},{"clientHeight",J_NUMBER},{"firstVisibleKey",EVENT_OPTIONAL_STRING},
            {"firstVisibleOffset",J_NUMBER}
        };
        static Json values[10];
        const EventField *fields=event<2?input:event<4?composition:event==6?intersect:event==7?scroll:toggle;
        int count=event<2?9:event==5?0:event==7?8:2;
#ifdef EX_ATOM_FIELDS
        if (event==8) {
            fields=ATOM_fields;
            count=EX_ATOM_FIELDS;
        }
#endif
        record=read_event(fields,count,values,data,len);
        if (!record) return 0;
    }
#endif
#ifdef EX_WHEEL_FIELDS
    if (kind==(EX_CHANGE<<21)) {
        static Json values[EX_WHEEL_FIELDS+1];
        record=read_event(WHEEL_fields,EX_WHEEL_FIELDS,values,data,len);
        if (!record) return 0;
    }
#endif
#ifdef EX_POINTER_FIELDS
    if (kind==EX_DOWN || kind==EX_MOVE || kind==EX_UP || kind==EX_CANCEL || kind==EX_CONTEXTMENU) {
        static Json values[EX_POINTER_FIELDS+1];
        record=read_event(POINTER_fields,EX_POINTER_FIELDS,values,data,len);
        if (!record) return 0;
    }
#endif
#ifdef EX_SNAP_EVENTS
    if (kind==EX_SNAP) {
        static char bytes[CAP];
        static Json values[7];
        record=json_read_into(bytes,CAP,values,7,data,len);
        if (!record || record->kind!=J_ARRAY || record->count!=2) return 0;
        values[0].kind=J_OBJECT;
        for (Json *f=record->first;f;f=f->next) {
            f->key=f==record->first ? "snapTargetBlock" : "snapTargetInline";
            if (f->kind==J_NULL) continue;
            if (f->kind!=J_ARRAY || f->count!=2 || f->first->kind!=J_STRING) return 0;
            Json *key=f->first->next;
            if (key->kind!=J_STRING && key->kind!=J_NULL) return 0;
            f->kind=J_OBJECT;
            f->first->key="id";
            key->key="key";
        }
    }
#endif
#ifdef EX_FOCUS_EVENTS
    if (kind==(EX_CHANGE<<13) || kind==(EX_CHANGE<<14) ||
        kind==(EX_CHANGE<<15) || kind==(EX_CHANGE<<16)) {
        // Validate the complete event before entering the action. A null
        // relatedTarget is projected as none by the usual record reader.
        static char bytes[CAP];
        static Json values[4];
        record=json_read_into(bytes,CAP,values,4,data,len);
        if (!record || record->kind!=J_OBJECT || record->count!=3) return 0;
        int seen=0;
        for (const Json *f=record->first;f;f=f->next) {
            if (equal(f->key,"target") && f->kind==J_STRING) seen|=1;
            if (equal(f->key,"relatedTarget") && (f->kind==J_STRING || f->kind==J_NULL)) seen|=2;
            if (equal(f->key,"within") && f->kind==J_BOOL) seen|=4;
        }
        if (seen!=7) return 0;
    }
#endif
#ifdef EX_VIEWER
    if ((kind == 65536 || kind == 131072) && equal(ex_tag(i),"live-video")) {
        static Document input;
        record=json_read(&input,data,len);
        if (!record || record->kind!=J_OBJECT) return 0;
        if (kind == 65536) {
            double width=json_num(json_member(record,"width")), height=json_num(json_member(record,"height"));
            if (!(width>0 && height>0 && width<=16384 && height<=16384 &&
                  width==(int)width && height==(int)height)) return 0;
        } else if (!*json_text(json_member(record,"kind"))) return 0;
    }
#endif
    if (kind == EX_MOVEEND) {
        static Document doc;
        record = json_read(&doc, data, len);
        const Json *zoom = json_member(record, "zoom");
        if (!zoom || zoom->kind != J_NUMBER || zoom->number < 0 || zoom->number > 30) return 0;
    }
    pending = model;
#ifdef EX_STOP_EVENTS
    pending.stopped=0;
#endif
#ifdef EX_PRESENTATION
    pending.prevented = 0;
#endif
    if (!component_event(i, kind, data, record) || !commit()) return 0;
#ifdef EX_STOP_EVENTS
    stopped_event=model.stopped;
#endif
#ifdef EX_PRESENTATION
    prevented_event = model.prevented;
#endif
    return 1;
}
#else
int ex_event(int i, int kind, const char *data) {
    (void)i;
    (void)kind;
    (void)data;
    return 0;
}
#endif

#ifdef EX_NATIVE_DUAL_INPUT
static bool dual_editor(int node) {
    return ex_kind(node)==EX_INPUT && (ex_event_mask(node)&(EX_CHANGE<<19)) &&
           !equal(ex_tag(node),"range");
}

static void start_edit(int node) {
    edit.node=node;
    copy_text(edit.base,ex_text(node));
    copy_text(edit.last,edit.base);
}
#endif

int ex_accepts_submit(int node) {
#if defined(EX_NATIVE_DUAL_INPUT) && defined(EX_SUBMIT)
    return dual_editor(node) && accepts_submit(node);
#else
    (void)node;
    return 0;
#endif
}

int ex_field_commit(int node) {
#ifdef EX_NATIVE_DUAL_INPUT
    if (node<0 || node!=edit.node || !dual_editor(node) || equal(edit.base,edit.last)) return 0;
    if (equal(property(node,"readonly"),"true") || !ex_event(node,EX_CHANGE<<19,edit.last)) return 0;
    copy_text(edit.base,edit.last);
    return 1;
#else
    (void)node;
    return 0;
#endif
}

// Keep the original target and route even if a handler edits the view.
// The direct focus/blur event precedes focusin/out, from field to root.
int ex_field_focus(int node,int related,int entering) {
#ifdef EX_NATIVE_INPUT_EVENTS
#ifdef EX_NATIVE_DUAL_INPUT
    if (!entering && node==edit.node && (!ex_visible(node) || ex_disabled(node))) edit.node=-1;
#endif
    if (!ex_visible(node) || ex_disabled(node)) return 0;
    bool field=ex_kind(node)==EX_INPUT;
    if (!field && ex_kind(node)!=EX_BUTTON) return 0;
    int direct=entering ? EX_FOCUS_EVENT : EX_BLUR_EVENT;
    int bubble=entering ? EX_FOCUS_IN : EX_FOCUS_OUT;
    struct { int node, kind; bool within; } route[sizeof nodes/sizeof *nodes+1];
    int count=0;
    if (ex_event_mask(node)&direct) {
        route[count].node=node;
        route[count++].kind=direct;
    }
    // Native buttons can receive direct focus and blur. Only fields
    // deliver focusin/out to their enclosing form on these hosts.
    for (int i=field ? node : -1;i>=0;i=ex_parent(i)) if (ex_event_mask(i)&bubble) {
        route[count].node=i;
        route[count++].kind=bubble;
    }
#ifdef EX_NATIVE_DUAL_INPUT
    if (!count && !dual_editor(node)) return 0;
#else
    if (!count) return 0;
#endif
#ifdef EX_FOCUS_EVENTS
    if (related==node || !ex_visible(related) || ex_disabled(related)) related=-1;
    for (int j=0;j<count;++j) {
        route[j].within=false;
        for (int i=related;i>=0;i=ex_parent(i))
            if (route[j].node==i) { route[j].within=true; break; }
    }
    char payload[CAP];
    JsonWriter w={.out=payload,.cap=CAP};
    if (overflow) return 0;
    json_raw(&w,"{\"target\":");
    json_quote(&w,ex_dom_id(node));
    json_raw(&w,",\"relatedTarget\":");
    const char *other=related<0 ? "" : ex_dom_id(related);
    if (*other) json_quote(&w,other);
    else json_raw(&w,"null");
    json_raw(&w,",\"within\":");
    if (overflow || w.n>CAP-7) { overflow=0; return 0; }
#else
    (void)related;
    const char *payload="";
#endif
    int changed=0;
#ifdef EX_NATIVE_DUAL_INPUT
    if (dual_editor(node)) {
        if (entering) {
            if (edit.node==node) return 0;
            start_edit(node);
        } else {
            if (edit.node!=node) return 0;
            changed=ex_field_commit(node);
            edit.node=-1;
        }
    }
#endif
    for (int j=0;j<count;++j) {
        int i=route[j].node;
        if (!ex_visible(i) || ex_disabled(i)) continue;
#ifdef EX_FOCUS_EVENTS
        JsonWriter event=w;
        json_raw(&event,route[j].within ? "true}" : "false}");
        payload[event.n]=0;
#endif
        if (!ex_event(i,route[j].kind,payload)) break;
        changed=1;
#ifdef EX_STOP_EVENTS
        if (route[j].kind==bubble && stopped_event) break;
#endif
    }
    return changed;
#else
    (void)node;
    (void)related;
    (void)entering;
    return 0;
#endif
}

#if defined(__wasm__) && defined(EX_PRESENTATION)
// The browser blocks physical input outside a modal. A script can still
// invoke a mounted button's click handler, as in expr-browser.test.mjs.
static bool scripted_dialog_click;
#endif
#if defined(EX_WEB_CLICK) || (defined(__wasm__) && defined(EX_PRESENTATION))
EX_API(ex_web_click) int ex_web_click(int i,int detail,int modifiers) {
#if defined(__wasm__) && defined(EX_PRESENTATION)
    scripted_dialog_click=(modifiers&16) && ex_dialog()>=0 && ex_modal()<0;
#endif
#ifdef EX_WEB_CLICK
    click_event=(DeviceEvent){.detail=detail,.shiftKey=modifiers&1,.ctrlKey=modifiers&2,
                              .altKey=modifiers&4,.metaKey=modifiers&8};
#else
    (void)detail;
#endif
    int accepted=ex_press(i);
#ifdef EX_WEB_CLICK
    click_event=(DeviceEvent){0};
#endif
#if defined(__wasm__) && defined(EX_PRESENTATION)
    scripted_dialog_click=false;
#endif
    return accepted;
}
#endif

#ifdef EX_KEY_EVENTS
EX_API(ex_web_keydown) int ex_web_keydown(int i,const char *key,int modifiers) {
    shortcut_event=(DeviceEvent){.shiftKey=modifiers&1,.ctrlKey=modifiers&2,.altKey=modifiers&4,
                                 .metaKey=modifiers&8,.repeat=modifiers&16};
    int accepted=ex_event(i,EX_CHANGE<<10,key);
    shortcut_event=(DeviceEvent){0};
    return accepted;
}
#endif
