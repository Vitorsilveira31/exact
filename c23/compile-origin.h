// Device-backed collections expose immutable rows and write receipts. Keep
// the site names separate from HTTP mutations and from state variables.
enum { ORIGIN_WRITES=16 };
static struct {
    char *name, *key, *order;
    Type type;
    char *receipts[ORIGIN_WRITES], *added[ORIGIN_WRITES];
    int writes, list, path;
    bool descending, anonymous, account;
} origin;

// An action can call a later declaration. Keep the sequence and choices
// until all calls have targets, then compute each path's write bound.
enum OriginStep { WRITE_ROW, WRITE_CALL, WRITE_CALLBACK, WRITE_CHOICE };
typedef struct {
    enum OriginStep op;
    int before, arg, bound;
} WriteStep;
static WriteStep origin_steps[2*MAX_LINES+1];
static int step_count;
static void origin_step(enum OriginStep op,int arg) {
    if (step_count==2*MAX_LINES) fail("too many collection steps");
    origin_steps[++step_count]=(WriteStep){op,origin.path,arg,-1};
    origin.path=step_count;
}

typedef struct { int start, longest; } OriginBranches;
static void origin_branch(OriginBranches *b,bool done) {
    if (b->longest && b->longest!=origin.path) origin_step(WRITE_CHOICE,b->longest);
    b->longest=origin.path;
    origin.path=done?b->longest:b->start;
}

static Expr origin_sequence(void) {
    return (Expr){(Type)(origin.type|ARRAY),"origin_rows"};
}

static int origin_receipt(const char *id) {
    for (int j=0;j<origin.writes;++j) if (eq(id,origin.receipts[j])) return j;
    return -1;
}

static void origin_read(const char *id,const Binding *b) {
    if (eq(id,origin.name)) fail("a collection can only be read in its list");
    int slot=origin_receipt(id);
    if (slot>=0 && b && origin.added[slot] && b->value.code==origin.added[slot]) {
        need("."); need("id");
    }
}

static int origin_field(const char *name) {
    Shape *s=&shapes[origin.type-RECORD];
    for (int i=0;i<s->count;++i) if (eq(name,s->fields[i])) return i;
    fail("unknown collection field '%s'",name);
    return 0;
}

static const char *origin_kind(Type t) {
    if (t==NUMBER) return "J_NUMBER";
    if (t==BOOL) return "J_BOOL";
    if (t==STRING) return "J_STRING";
    fail("expected a string, number or boolean collection field");
    return NULL;
}

static bool statement_verb(const char *word);
static void origin_decl(void) {
    if (!target || !eq(target,"linux")) fail("device collections require the Linux host");
    if (origin.name) fail("expected one device collection");
    origin.name=name();
    need(":");
    origin.type=record_type();
    if (origin.type<RECORD || origin.type>=ARRAY) fail("expected a collection record");
    Shape *s=&shapes[origin.type-RECORD];
    int level=0;
    if (!take("key")) { level=block(0); need("key"); }
    origin.key=name();
    origin.order=origin.key;
    if (!level) { need("origin"); next(); level=indent; }
    else next();
    if (level>0 && indent==level && take("order")) {
        need("(");
        origin.order=name();
        origin.descending=take("desc");
        if (!origin.descending) take("asc");
        need(")");
        next();
    }
    if (level>0 && indent==level && take("partition")) {
        need("account"); need("keep-sealed");
        origin.account=true;
        next();
    }
    if (indent>0) fail("unsupported collection partition or index");
    for (int j=0;j<s->count;++j) origin_kind(s->types[j]);
    if (s->types[origin_field(origin.key)]!=STRING) fail("expected a string collection key");
    if (s->types[origin_field(origin.order)]==BOOL) fail("expected string or numeric collection ordering");
    origin.list=-1;
    bind(origin.name,origin_sequence(),false);

    // Derives can inspect a receipt before the action that declares it.
    char *saved=p;
    for (char *q=cursor;q<limit;q+=strlen(q)+1) {
        p=q;
        if (!statement_verb("write")) continue;
        char *id=name();
        if (eq(id,origin.name) && take(".")) { origin.anonymous=true; continue; }
        need("=");
        if (origin.writes==ORIGIN_WRITES) fail("too many collection writes");
        if (origin_receipt(id)>=0 || eq(id,origin.name)) fail("duplicate collection receipt");
        origin.receipts[origin.writes++]=id;
    }
    p=saved;
}

static char *origin_write_statement(void) {
    origin_step(WRITE_ROW,0);
    char *id=name();
    int slot=origin.writes;
    if (!eq(id,origin.name)) {
        slot=origin_receipt(id);
        if (slot<0) fail("expected a collection write receipt");
        need("="); need(origin.name);
    }
    need(".");
    bool remove=take("remove"), patch=!remove && take("set");
    bool add=!remove && !patch && take("add");
    if (!remove && !patch && !add) need("put");
    need("(");
    char *key=NULL;
    if (patch || remove) {
        key=as(expression(0),STRING);
        if (remove) {
            need(")");
            return format("origin_write(&pending.origin,model.origin.count,%d,ORIGIN_REMOVE,%s,NULL,0);",slot+1,key);
        }
        need(",");
    } else {
        if (record_type()!=origin.type) fail("wrong record type for collection");
        need("(");
    }
    Shape *s=&shapes[origin.type-RECORD];
    bool seen[MAX_FIELDS]={0};
    char *fields="";
    int n=0;
    while (!take(")")) {
        char *field=name();
        int j=origin_field(field);
        if (seen[j]) fail("duplicate collection field '%s'",field);
        seen[j]=true;
        need("=");
        Type t=s->types[j];
        char *value=as(expression(0),t);
        if (eq(field,origin.key)) {
            if (patch || add) fail("unexpected collection key");
            key=value;
        } else {
            fields=format("%s{.key=\"%s\",.kind=%s,.%s=%s},",fields,field,origin_kind(t),
                          t==STRING ? "text":"number",value);
            ++n;
        }
        if (!take(",")) { need(")"); break; }
    }
    if (!patch) need(")");
    if ((patch ? !n : n!=s->count-1) || (!add && !key)) fail("missing collection write field");
    char *write=format("origin_write(&pending.origin,model.origin.count,%d,%s,%s,%s,%d);",slot+1,
                       add ? "ORIGIN_ADD" : patch ? "ORIGIN_SET" : "ORIGIN_PUT",key?key:"NULL",
                       n ? format("(const Json[]){%s}",fields) : "NULL",n);
    if (add && slot<origin.writes) {
        char *var=format("added_key%d",slot);
        origin.added[slot]=var;
        bind(id,(Expr){STRING,var},false);
        return format("const char *%s=%s (void)%s;",var,write,var);
    }
    return write;
}
