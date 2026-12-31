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

// The dedicated canvas implementations already own their renderers and inputs.
static bool android_canvas(void) {
    return android_surfaces() && !caltrain && !meter_used && !terminal_surface && !canvas_used;
}
static struct CanvasBinding { char *name; int start,count; } canvases[MAX_NODES];
static struct SurfaceInput { char *name; Type type; char *value; } canvas_inputs[MAX_LINES];
static int canvas_input_count, canvas_bindings;

static bool terminal_canvas(Node *n) {
    if (!declares_terminal()) return false;
    char *start=p;
    need("=");
    char *surface=name();
    const Json *renderer=json_member(json_member(manifest,"surfaces"),surface);
    if (!terminal_renderer(renderer)) {
        p=start;
        if (caltrain || meter_used || canvas_used || test_oracle || android_canvas()) return false;
        fail("[contract-module-target-unsupported] no C23 renderer for canvas '%s'",surface);
    }
    if (canvas_bindings || (terminal_post.canvas && !eq(surface,terminal_post.canvas)))
        fail("[contract-module-target-unsupported] the terminal renderer needs one surface name");
    terminal_surface=true;
    terminal_post.canvas=surface;
    put_style(n,"surface","\"terminal\"");
    need("(");
    for (int arg=0;arg<2;++arg) {
        if (arg) need(",");
        char *key=arg ? "work" : "name";
        need(key);
        need("=");
        put_style(n,key,as(expression(0),STRING));
    }
    need(")");
    return true;
}

static void canvas_input(struct CanvasBinding *canvas,char *key,Expr x) {
    if (canvas_input_count==MAX_LINES) fail("too many canvas arguments");
    for (int i=canvas->start;i<canvas_input_count;++i) {
        const char *other=canvas_inputs[i].name;
        if (!!*other!=!!*key) fail("use either named or positional surface arguments");
        if (*key && eq(key,other)) fail("duplicate surface argument '%s'",key);
    }
    if (x.type==NUMBER) x.code=format("slot_number(%s)",x.code);
    canvas_inputs[canvas_input_count++]=(struct SurfaceInput){key,x.type,worker_arg(x)};
    ++canvas->count;
}

static void canvas_surface(Node *n) {
    struct CanvasBinding *canvas=&canvases[n-nodes];
    if (canvas->name) fail("duplicate canvas surface");
    ++canvas_bindings;
    canvas->start=canvas_input_count;
    need("=");
    char *start=p;
    canvas->name=name();
    // A method call passes its receiver as the first positional argument.
    if (take(".")) {
        p=start;
        canvas_input(canvas,"",primary());
        need(".");
        canvas->name=name();
    }
    put_style(n,"surface",format("\"%s\"",canvas->name));
    if (!take("(") || take(")")) return;
    do {
        space();
        char *before=p;
        char *key=alpha(*p) ? name() : NULL;
        space();
        if (key && *p=='=' && p[1]!='=') ++p;
        else { p=before; key=""; }
        canvas_input(canvas,key,expression(0));
    } while (take(","));
    need(")");
}

// Surface arguments are separate from style strings. A named argument such
// as "width" cannot override layout or collide with another node's input.
static void emit_canvas_arguments(int i,int rows) {
    struct CanvasBinding *canvas=&canvases[i];
    if (!canvas->name) return;
    if (nodes[i].message) printf("nodes[%d].surface_message=1;\n",i);
    if (!canvas->count) return;
    const char *row=rows ? "row" : "0";
    int capacity=rows ? rows : 1;
    printf("static SurfaceArgument arguments[%d][%d];"
           "nodes[%d].surface_args=arguments[%s];nodes[%d].surface_count=%d;\n",
           capacity,canvas->count,i,row,i,canvas->count);
    for (int j=0;j<canvas->count;++j) {
        struct SurfaceInput input=canvas_inputs[canvas->start+j];
        Type t=input.type;
        const char *kind=t==NUMBER || numeric_id(t) ? "number" : t==BOOL ? "boolean" :
                         stored_text(t) ? "string" : t>=RECORD && t<ARRAY ? "record" : "list";
        const char *limit=stored_text(t) && !numeric_id(t) ? "6*CAP+3" :
                          t==NUMBER || t==BOOL || numeric_id(t) ? "32" : "JSON_BYTES";
        printf("{static char arg[%d][%s];const Json *v=(const Json[]){%s};\n",capacity,limit,input.value);
        if (t&ARRAY) puts("if(v->kind==J_NULL)v=&empty_records;");
        printf("arguments[%s][%d]=(SurfaceArgument){\"%s\",\"%s\",encoded(arg[%s],sizeof arg[0],v)};}\n",
               row,j,input.name,kind,row);
    }
}

static void emit_surface_reads(void) {
    if (!surface_projections) return;
    puts("static const struct { const char *name; int slot; const Schema *shape; }"
         " surface_reads[]={");
    for (int i=0;i<surface_projections;++i)
        printf("{%s,%d,shape%d},\n",surface_reads[i].name,surface_reads[i].slot,surface_reads[i].shape);
    puts("{0}};");
}
