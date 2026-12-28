// contract/lower/src/disabled_look.rs. A custom button may draw its own
// disabled state. Compare the free names of its paint and disabled bindings,
// following derives on one side at a time. Two different derives of the
// same state do not, on their own, opt out of the default dimming.
typedef enum { BINDING_READ, CALL_READ, CLOCK_READ } ReadKind;
typedef struct {
    const char *name;
    int through, next;
    unsigned visited, field_visit;
    ReadKind kind;
    bool clock;
} LookRead;
static LookRead *look_reads;
static int look_capacity, look_count;
static struct { const char *name; int through; } look_bindings[MAX_LINES];
static int root_look_reads[MAX_LINES];
static int *record_look, look_scope;

static int function_reads[sizeof functions / sizeof *functions];
static bool reads_clock(int head) {
    return head && look_reads[head].clock;
}
static void add_read(const char *name, int through, ReadKind kind) {
    if (!record_look) return;
    if (look_count + 1 >= look_capacity) {
        look_capacity = look_capacity ? look_capacity * 2 : 128;
        look_reads = realloc(look_reads, (size_t)look_capacity * sizeof *look_reads);
        if (!look_reads) fail("out of memory tracking binding reads");
    }
    int head = ++look_count;
    bool clock=kind==CLOCK_READ || reads_clock(through) || reads_clock(*record_look);
    look_reads[head] = (LookRead){name, through, *record_look, 0, 0, kind, clock};
    *record_look = head;
}
static void read_look(const Binding *b) {
    if (!record_look || !b) return;
    int slot = (int)(b - bindings);
    // A callback parameter or a match arm is local to this expression.
    // A lazily resolved derive is external, even if just added to bindings.
    bool derived = look_bindings[slot].name == b->name;
    if (slot >= look_scope && !derived) return;
    add_read(b->name, derived ? look_bindings[slot].through : 0, BINDING_READ);
}
static bool tracks_disabled_look(void) {
    return web_target || (target && (eq(target, "linux") || eq(target, "android")));
}
static Expr look_expression(int *out, bool full) {
    int *saved = record_look, outer = look_scope;
    // Derives can become task inputs on every host.
    record_look = out;
    look_scope = bound;
    Expr e = full ? expression(0) : atom();
    record_look = saved;
    look_scope = outer;
    return e;
}
static void bind_derive(char *key, Expr value, int through) {
    bind(key, value, false);
    look_bindings[bound-1].name = key;
    look_bindings[bound-1].through = through;
}
static bool reaches_name(int head, const char *name, unsigned pass) {
    for (int j = head; j; j = look_reads[j].next) {
        LookRead *read = &look_reads[j];
        if (read->visited == pass) return false;
        read->visited = pass;
        if (read->name == name || reaches_name(read->through, name, pass)) return true;
    }
    return false;
}
static bool reads_name(int head,const char *name) {
    static unsigned pass;
    return reaches_name(head,name,++pass);
}
// A kept request needs its own read set before its URL inputs join the
// web credential checks spanning all requests. Each chain is consumed once.
static void add_address_reads(int head) {
    if (!head) return;
    int tail=head;
    while (look_reads[tail].next) tail=look_reads[tail].next;
    look_reads[tail].next=address_reads;
    address_reads=head;
}

static bool launch_dependency(int head) {
    if (!head) return false;
    if (reads_clock(head)) return true;
    for (int i=0;i<bound;++i)
        if (bindings[i].writable && reads_name(head,bindings[i].name)) return true;
    for (int i=0;i<provider_count;++i)
        if (reads_name(head,provider_names[i])) return true;
    for (int i=0;i<resource_count;++i)
        if (reads_name(head,resources[i].name)) return true;
    for (int i=0;i<mutation_count;++i)
        if (reads_name(head,mutations[i].name)) return true;
    return false;
}

static bool shares_read(int direct, int other) {
    for (int j = direct; j; j = look_reads[j].next)
        if (reads_name(other, look_reads[j].name)) return true;
    return false;
}
// A credential field and an address may read different derives of the
// same state. Unlike button styles, follow aliases on both sides.
static bool field_dependency(int field,int address,unsigned pass) {
    for (int j=field; j; j=look_reads[j].next) {
        LookRead *r=&look_reads[j];
        if (r->field_visit==pass) return false;
        r->field_visit=pass;
        if ((r->kind==BINDING_READ && reads_name(address,r->name)) ||
            field_dependency(r->through,address,pass)) return true;
    }
    return false;
}
static bool paints_disabled(int paint, int disabled) {
    return shares_read(paint, disabled) || shares_read(disabled, paint);
}
static bool paint_key(const char *key) {
    static const char *keys[] = {
        "color", "background", "background-color", "background-image", "filter",
        "border", "border-top", "border-right", "border-bottom", "border-left",
        "border-color", "border-top-color", "border-right-color", "border-bottom-color", "border-left-color", NULL
    };
    for (int j = 0; keys[j]; ++j)
        if (eq(key, keys[j])) return true;
    return false;
}
