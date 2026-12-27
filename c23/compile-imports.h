// Sibling Contracts share the compilation unit. Keep each imported source
// alive for later component instantiation and preserve error locations.
enum { IMPORT_LIMIT = 128 };
static struct {
    const char *path;
    bool ready;
} imports[IMPORT_LIMIT];
static int import_count;
static void import_local(char **names, int n) {
    char *base = p;
    while (alpha(*p) || digit(*p) || *p == '-' || *p == '/')
        ++p;
    if (p == base || *base == '/' || p[-1] == '/') fail("invalid import name");
    char *name = format("%.*s.contract", (int)(p - base), base);
    need(".contract\"");
    if(caltrain && eq(name,"deck.contract")) {
        need("by"); need("platform"); name="deck.android.contract";
    }
    const char *slash = strrchr(path, '/');
    const char *file = format("%.*s%s", slash ? (int)(slash - path + 1) : 0, path, name);
    for (int j = 0; j < import_count; ++j)
        if (eq(imports[j].path, file)) {
            if (!imports[j].ready) fail("circular local import");
            next();
            return;
        }
    if (import_count == IMPORT_LIMIT) fail("too many imported files");
    Position outer = position();
    path = file;
    line = 0;
    int index = import_count++;
    imports[index].path = path;
    FILE *f = fopen(path, "rb");
    if (!f) fail("could not open local Contract");
    static char storage[4 << 20];
    static size_t used;
    cursor = storage + used;
    size_t len = fread(cursor, 1, sizeof storage - used, f);
    if (len == sizeof storage - used || ferror(f) || memchr(cursor, 0, len))
        fail("invalid or oversized imports");
    fclose(f);
    used += len + 1;
    // Keep the private type and function names in this sibling module
    // separate from the similarly named safe-area readers.
    if(duo && eq(name,"scroll-policies.contract")) {
        const char *local[]={"Controller","Hierarchy","describe","compare"};
        for(int i=0;i<4;++i) {
            size_t size=strlen(local[i]);
            for(char *q=cursor;(q=strstr(q,local[i]));q+=size)
                if((q==cursor || !part(q-1)) && !part(q+size))*q='_';
        }
    }
    if(shop_app || duo)view_arguments(cursor,len);
    limit = cursor + len;
    for (char *q = cursor; q < limit; ++q)
        if (*q == '\r' && q[1] == '\n')
            *q = ' ';
        else if (*q == '\n' || *q == '\r')
            *q = 0;
    p = NULL;
    next();
    while (!indent && take("use"))
        module_import();
    int first_shape = shape_count, first_function = function_count, first_component = component_count;
    while (!indent) {
        if (take("shape"))
            shape_decl(false);
        else if (take("type")) shape_decl(true);
        else if (take("style")) style_decl();
        else if (take("fn"))
            function();
        else if (take("source"))
            source_decl();
        else
            break;
    }
    if (indent >= 0) {
        if (indent || strncmp(p, "component ", 10)) fail("unsupported local declaration");
        index_components();
    }
    for (int j = 0; j < n; ++j) {
        bool found = false;
        for (int k = first_shape; k < shape_count; ++k)
            found |= eq(shapes[k].name, names[j]);
        for (int k = first_component; k < component_count; ++k)
            found |= eq(components[k].id, names[j]);
        for (int k = first_function; k < function_count; ++k)
            found |= eq(functions[k].name, names[j]);
        if (!found) fail("missing local export '%s'", names[j]);
    }
    imports[index].ready = true;
    restore(outer);
    next();
}

static struct {
    char *name, *target;
} tool_decls[64];
static int tool_count;
static void tool_decl(void) {
    if (tool_count == 64) fail("too many tools");
    tool_decls[tool_count].name = name();
    need("writes");
    string();
    need("=");
    tool_decls[tool_count++].target = name();
    next();
}
static void emit_tools(void) {
    if (!tool_count) return;
    puts("#define EX_TOOLS 1\nstatic int tool_action(const char *key){");
    for (int j = 0; j < tool_count; ++j) {
        Action *a = find_action(tool_decls[j].target);
        if (!a || a->count) fail("expected a tool action with no parameters");
        printf("if(equal(key,\"%s\")){act%td();return 1;}\n", tool_decls[j].name, a - actions);
    }
    puts("return 0;}");
}
