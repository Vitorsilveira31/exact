// Device-backed collections expose immutable rows and write receipts. Keep
// the site names separate from HTTP mutations and from state variables.
enum { ORIGIN_WRITES=16 };
static struct {
    char *name, *key, *label, *order;
    Type type;
    char *receipts[ORIGIN_WRITES];
    int writes, list;
    bool descending;
} origin;

static int origin_receipt(const char *id) {
    for (int j=0;j<origin.writes;++j) if (eq(id,origin.receipts[j])) return j;
    return -1;
}

static void origin_decl(void) {
    if (!target || !eq(target,"linux")) fail("device collections require the Linux host");
    if (origin.name) fail("expected one device collection");
    origin.name=name();
    need(":");
    origin.type=record_type();
    if (origin.type<RECORD || origin.type>=ARRAY) fail("expected a collection record");
    Shape *s=&shapes[origin.type-RECORD];
    need("key");
    origin.key=name();
    need("origin");
    int level=block(0);
    need("order"); need("(");
    origin.order=name();
    origin.descending=take("desc");
    if (!origin.descending) need("asc");
    need(")");
    next();
    if (indent>=level) fail("unsupported collection partition or index");
    // This projection stores an ordered numeric field and one text value.
    // It never infers the schema from the collection or component name.
    if (s->count!=3 || eq(origin.key,origin.order))
        fail("expected a string key, a text value and a numeric order field");
    for (int j=0;j<s->count;++j) {
        char *key=s->fields[j];
        if (eq(key,origin.key)) {
            if (s->types[j]!=STRING) fail("expected a string collection key");
        } else if (eq(key,origin.order)) {
            if (s->types[j]!=NUMBER) fail("expected numeric collection ordering");
        } else {
            if (origin.label || s->types[j]!=STRING) fail("invalid collection fields");
            origin.label=key;
        }
    }
    if (!origin.label) fail("missing collection text field");
    origin.list=-1;
    bind(origin.name,(Expr){(Type)(origin.type|ARRAY),"origin_rows"},false);

    // Derives can inspect a receipt before the action that declares it.
    char *saved=p;
    for (char *q=cursor;q<limit;q+=strlen(q)+1) {
        p=q;
        if (!take("write")) continue;
        char *id=name();
        need("=");
        if (origin.writes==ORIGIN_WRITES) fail("too many collection writes");
        if (origin_receipt(id)>=0 || eq(id,origin.name)) fail("duplicate collection receipt");
        origin.receipts[origin.writes++]=id;
    }
    p=saved;
}

static char *origin_write_statement(void) {
    int slot=origin_receipt(name());
    if (slot<0) fail("expected a collection write receipt");
    need("="); need(origin.name); need(".");
    bool add=take("add");
    if (!add) need("put");
    need("(");
    if (record_type()!=origin.type) fail("wrong record type for collection");
    need("(");
    char *key=NULL,*label=NULL,*order=NULL;
    for (;;) {
        char *field=name();
        need("=");
        if (!add && !key && eq(field,origin.key)) key=as(expression(0),STRING);
        else if (!label && eq(field,origin.label)) label=as(expression(0),STRING);
        else if (!order && eq(field,origin.order)) order=as(expression(0),NUMBER);
        else fail("unexpected collection write field '%s'",field);
        if (!take(",")) break;
    }
    need(")"); need(")");
    if (!label || !order || (!add && !key)) fail("missing collection write field");
    return format("origin_write(&pending.origin,%d,%s,%s,%s);",slot+1,key?key:"NULL",label,order);
}
