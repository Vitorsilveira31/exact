// Custom views expose typed Contract handlers in addition to scalar props.
static bool map_property(Node *n, char *key) {
    if (!map_import || !n->tag || !eq(n->tag, "exact-map")) return false;
    if (eq(key, "change") || eq(key, "moveend")) {
        bool camera = eq(key, "moveend");
        need("=");
        Action *a = find_action(name());
        if (!a || a->count != 1 || a->types[0] != (camera ? camera_type : STRING))
            fail("wrong map callback type");
        int mask = camera ? EX_MOVEEND : EX_CHANGE;
        if (n->mask & mask) fail("duplicate map callback");
        n->mask |= mask;
        n->custom[camera] = format("act%td(%s);", a - actions, camera ? "camera" : "data");
        return true;
    }
    if (!eq(key, "latitude") && !eq(key, "longitude") && !eq(key, "zoomLevel") && !eq(key, "selected") &&
        !eq(key, "markers"))
        return false;
    need("=");
    if (n->style_count == 64) fail("too many properties");
    int i = n->style_count++;
    n->styles[i].key = key;
    Expr x = atom();
    if (eq(key, "markers"))
        n->styles[i].value =
            format("encoded(map_props%d,16384,%s)", (int)(n - nodes), as(x, marker_type | ARRAY));
    else if (eq(key, "selected"))
        n->styles[i].value = as(x, STRING);
    else
        n->styles[i].value = format("decimal(%s,%s)", buffer(), as(x, NUMBER));
    return true;
}
static void emit_event_fields(const char *name, Type type) {
    printf("#define EX_%s_EVENTS 1\n",name);
    if (!type) return;
    const Shape *shape=&shapes[type-RECORD];
    printf("#define EX_%s_FIELDS %d\n",name,shape->count);
    printf("static const EventField %s_fields[]={\n",name);
    for (int i=0;i<shape->count;++i)
        printf("{\"%s\",%s},\n",shape->fields[i],shape->types[i]==NUMBER ? "J_NUMBER" :
               shape->types[i]==STRING ? "J_STRING" : "J_BOOL");
    puts("};");
}
// The control family shares a bit in the node mask. Individual listeners
// retain separate identities even when one field subscribes to all four.
static bool control_listener(Node *n,const char *key) {
    if (eq(key,"change") && (n->kind==EX_COLUMN || n->kind==EX_ROW) &&
        !(n->tag && eq(n->tag,"select"))) {
        if (n->custom[19]) fail("duplicate change listener");
        need("=");
        n->custom[19]=handler(INPUT);
        n->change_arg=event_payload;
        n->mask|=EX_CHANGE<<19;
        return true;
    }
    static const char *names[]={"select","selectionchange","compositionstart","compositionend","toggle","scrollend","intersect","scroll","atompress"};
    for (int j=0;j<9;++j) {
        if (!eq(key,names[j])) continue;
        if (j==7 && (!n->list_rows || live_list || reflow_used)) return false;
        if (j<4 && n->kind!=EX_INPUT) fail("expected a text control for '%s'",key);
        if (j==8) atom_shape();
        if (n->control_event[j]) fail("duplicate control listener '%s'",key);
        need("=");
        n->control_event[j]=handler(j<2 ? SELECT_INPUT : j<4 ? COMPOSE_INPUT : j==4 ? TOGGLE_INPUT :
                                    j==6 ? INTERSECT_INPUT : j==7 ? SCROLL_INPUT : j==8 ? ATOM_INPUT : PRESS);
        if (j==7) n->scroll_arg=event_payload;
        n->mask|=EX_CONTROL;
        return true;
    }
    return false;
}
static void emit_focus_case(int index,const Node *n) {
    if (!n->focused && !n->blurred) return;
    printf("case %d:if(on){%s}else{%s}return 1;\n",index,
           n->focused ? n->focused : "return 0;",n->blurred ? n->blurred : "return 0;");
}
static void emit_component_events(void) {
    bool any=map_import || pointer_events,resize=false;
    for (int i=0;i<count;++i) {
        if ((nodes[i].mask & ~EX_RESIZE)>=EX_CONTEXTMENU) any=true;
        if (!nodes[i].resized) continue;
        if (!resize) {
            puts("#define EX_RESIZE_EVENTS 1");
            puts("static int resize_event(int i,double width,double height){switch(i){");
            resize=true;
        }
        printf("case %d: %s return 1;\n",i,nodes[i].resized);
    }
    if (resize) puts("default:return 0;}}");
    bool controls=false;
    for (int i=0;i<count;++i) if (nodes[i].mask&EX_CONTROL) {
        if (!controls) {
            puts("#define EX_CONTROL_EVENTS 1");
            puts("EX_API(ex_control_mask) int ex_control_mask(int i){switch(i){");
            controls=true;
        }
        int mask=0;
        for (int j=0;j<9;++j) if (nodes[i].control_event[j]) mask|=1<<j;
        printf("case %d:return %d;\n",i,mask);
    }
    if (controls) puts("default:return 0;}}");
    if (!any) return;
    puts("#define EX_COMPONENT_EVENTS 1");
    if (snap_event_type) puts("#define EX_SNAP_EVENTS 1");
    if (key_events) puts("#define EX_KEY_EVENTS 1\nstatic DeviceEvent shortcut_event;");
    if (window_unload) puts("#define EX_WINDOW_UNLOAD 1");
    if (wheel_events || pointer_events || controls) puts("typedef struct {const char *key;int kind;} EventField;");
    if (wheel_events) emit_event_fields("WHEEL",wheel_event_type);
    if (controls && atom_event_type) emit_event_fields("ATOM",atom_event_type);
    if (pointer_events) emit_event_fields("POINTER",pointer_event_type);
    for (int i = 0; i < count; ++i)
        if (nodes[i].tag && eq(nodes[i].tag, "exact-map"))
            printf("[[maybe_unused]] static char map_props%d[16384];\n", i);
    puts("static int component_event(int i,int kind,const char *data,const Json *camera){"
         "const char *value=data;(void)camera;(void)value;(void)i;(void)kind;");
    for (int i = 0; i < count; ++i)
        for (int j = 0; j < (int)(sizeof nodes[i].custom/sizeof *nodes[i].custom); ++j)
            if (nodes[i].custom[j])
                printf("if(i==%d && kind==%d){%s return 1;}\n", i, EX_CHANGE<<j,
                       nodes[i].custom[j]);
    for (int i=0; i<count; ++i)
        if (nodes[i].snapped)
            printf("if(i==%d && kind==EX_SNAP){%s return 1;}\n",i,nodes[i].snapped);
    if (controls) for (int i=0;i<count;++i)
        for (int j=0;j<9;++j) if (nodes[i].control_event[j])
            printf("if(i==%d && kind==EX_CONTROL+%d){%s return 1;}\n",i,j,nodes[i].control_event[j]);
    if (pointer_events) for (int i=0; i<count; ++i)
        for (int j=0; j<4; ++j)
            if (nodes[i].pointer[j])
                printf("if(i==%d && kind==%d){%s return 1;}\n",i,1<<j,nodes[i].pointer[j]);
    puts("return 0;}");
}
