// One empty case and one case with named scalar fields. The optional
// JSON record is a value snapshot, independent of the next source reply.
static struct {
    Type type;
    char *name, *empty, *full;
} enum_decl;
static void variant_decl(void) {
    if (enum_decl.type || shape_count == MAX_SHAPES) fail("unsupported second enum");
    Shape *shape = &shapes[shape_count];
    enum_decl.name = shape->name = name();
    enum_decl.type = (RECORD + shape_count++) | OPTIONAL;
    need("=");
    enum_decl.empty = name();
    need("|");
    enum_decl.full = name();
    need("(");
    do {
        if (shape->count == MAX_ARGS) fail("too many enum fields");
        char *key = name();
        need(":");
        Type t = type();
        if (t != STRING && t != BOOL && t != NUMBER) fail("expected scalar enum field");
        shape->fields[shape->count] = key;
        shape->types[shape->count++] = t;
    } while (take(","));
    need(")");
    next();
}
static char *field_init(const char *, Type);
static char *object_call(char *, int);
static Expr make_variant(void) {
    need(".");
    if (take(enum_decl.empty)) return (Expr){enum_decl.type,"NULL"};
    need(enum_decl.full);
    need("(");
    Shape *s=&shapes[(enum_decl.type & ~OPTIONAL)-RECORD];
    char *fields="";
    for (int j=0;j<s->count;++j) {
        if (j) need(",");
        fields=format("%s%s",fields,field_init(s->fields[j],s->types[j]));
    }
    need(")");
    return (Expr){enum_decl.type,object_call(fields,s->count)};
}
static Expr match_variant(Expr what) {
    need("{"); need("case"); need(enum_decl.empty); need("=>");
    Expr fallback=expression(0);
    need(","); need("case"); need(enum_decl.full); need("(");
    Shape *s=&shapes[(enum_decl.type & ~OPTIONAL)-RECORD];
    int outer=bound;
    for (int j=0;j<s->count;++j) {
        if (j) need(",");
        char *key=name();
        if (!eq(key,"_"))
            bind(key,project(s->types[j],format("json_member(%s,\"%s\")",what.code,s->fields[j])),false);
    }
    need(")"); need("=>");
    char *found=as(expression(0),fallback.type);
    bound=outer;
    need("}");
    return (Expr){fallback.type,format("(%s?%s:%s)",what.code,found,fallback.code)};
}
