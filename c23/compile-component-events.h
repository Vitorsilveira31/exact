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
static void emit_component_events(void) {
    bool any=map_import;
    for(int j=0;j<count;++j) if(nodes[j].mask>=EX_CONTEXTMENU) any=true;
    if (!any) return;
    puts("#define EX_COMPONENT_EVENTS 1");
    if (window_unload) puts("#define EX_WINDOW_UNLOAD 1");
    if (wheel_events) puts("#define EX_WHEEL_EVENTS 1");
    if (wheel_events && wheel_event_type) {
        const Shape *wheel=&shapes[wheel_event_type-RECORD];
        printf("#define EX_WHEEL_FIELDS %d\n",wheel->count);
        puts("static const struct {const char *key;int kind;} wheel_fields[]={");
        for (int i=0;i<wheel->count;++i)
            printf("{\"%s\",%s},\n",wheel->fields[i],wheel->types[i]==NUMBER ? "J_NUMBER" :
                   wheel->types[i]==STRING ? "J_STRING" : "J_BOOL");
        puts("};");
    }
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
    puts("return 0;}");
}
