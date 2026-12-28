// A source signature belongs to one component. Both "resource" and "send"
// contribute uses. Host projections instead select a shape per reader.
typedef struct {
    const char *id, *target;
    Type params[MAX_ARGS], result;
    int count, owner;
} WorkerCall;
static WorkerCall worker_calls[MAX_LINES];
static int worker_call_count;
static int worker_owner(void);

static bool worker_compatible(Type a, Type b) {
    if (a==b || same_entity(a,b)) return true;
    return (a&OPTIONAL)==(b&OPTIONAL) && string_type(a&~OPTIONAL) && string_type(b&~OPTIONAL);
}

static void worker_signature(WorkerCall call, Type result) {
    if (host_source(call.id)) return;
    call.result=result;
    call.owner=worker_owner();
    for (int i=0;i<worker_call_count;++i) {
        WorkerCall *other=&worker_calls[i];
        if (other->owner!=call.owner || !eq(call.id,other->id)) continue;
        if (call.count!=other->count || !worker_compatible(result,other->result))
            fail("[type-source-signature] inconsistent argument count or reply for %s",call.id);
        for (int k=0;k<call.count;++k)
            if (!worker_compatible(call.params[k],other->params[k]))
                fail("[type-source-signature] inconsistent argument %d for %s",k,call.id);
        return;
    }
    if (worker_call_count==MAX_LINES) fail("too many worker operations");
    worker_calls[worker_call_count++]=call;
}

static const Shape *worker_record(Type t) {
    return t>=RECORD && (int)t<RECORD+shape_count ? &shapes[t-RECORD] : NULL;
}

static void music_fields(Type type, const char *const *fields, const char *code) {
    const Shape *shape=worker_record(type);
    if (!shape) fail("[%s] expected a record",code);
    for (int i=0;i<shape->count;++i) {
        int j=0;
        while (fields[j] && !eq(fields[j],shape->fields[i])) ++j;
        if (!fields[j]) fail("[%s] unsupported field %s.%s",code,shape->name,shape->fields[i]);
    }
}

// plan/analysis/src/lib.rs and contract/cli/src/midi.rs. A reader can
// select a subset of the fields, also within port and message lists.
static void music_shape(const char *id, Type type) {
    static const char *const transport[]={"state","reason","bpm","anchorAt","anchorBeat","clock",NULL};
    static const char *const midi[]={"state","inputs","outputs","sent",NULL};
    static const char *const port[]={"id","name","manufacturer","state",NULL};
    static const char *const sent[]={"output","data","timeStamp",NULL};
    if (eq(id,"exactTransport")) music_fields(type,transport,"bake-transport-field");
    else {
        music_fields(type,midi,"bake-midi-field");
        const Shape *shape=worker_record(type);
        for (int i=0;i<shape->count;++i) {
            const char *name=shape->fields[i];
            if (eq(name,"state")) continue;
            Type list=shape->types[i];
            if (!(list&ARRAY)) fail("[bake-midi-field] expected a list of records for %s",name);
            music_fields(list&~ARRAY,eq(name,"sent") ? sent : port,"bake-midi-field");
        }
    }
    if (check_only) fail("android host does not admit resource.%s",id);
}

static void geometry_threshold(int index) {
    if (index!=1 || !take("threshold") || !take("="))
        fail("[type-geometry-argument] exactGeometry takes only threshold= after the id");
    space();
    char *end;
    double value=strtod(p,&end);
    end+=strspn(end," \t");
    if (!digit(*p) || value<0 || value>1 || (*end!=')' && *end!=','))
        fail("[type-geometry-threshold] expected a literal number from 0 to 1");
}

typedef struct {
    const char *id, *file;
    Type keys;
    int owner, line;
} GeometryReader;
static GeometryReader geometry_readers[MAX_PROVIDERS];
static int geometry_count;
static void check_visible_keys(void);

static const Type *geometry_field(const Shape *shape, const char *name) {
    if (shape) for (int i=0;i<shape->count;++i)
        if (eq(shape->fields[i],name)) return &shape->types[i];
    return NULL;
}

static void geometry_reader(const WorkerCall *call, Type result) {
    const Type *scroll=geometry_field(worker_record(result&~OPTIONAL),"scroll");
    const Shape *port=scroll ? worker_record(*scroll&~OPTIONAL) : NULL;
    const Type *keys=geometry_field(port,"visibleKeys");
    if (!keys) {
        if (call->count>1) fail("[lower-visible-keys] threshold requires scroll.visibleKeys");
        return;
    }
    if (*keys!=LIST && *keys!=NUMBERS)
        fail("[lower-visible-keys] expected string[] or number[] for visibleKeys");
    if (port->count!=1) fail("[lower-visible-keys] read other scroll fields separately");
    char id[CAP];
    if (decoded_bytes(call->target,id))
        geometry_readers[geometry_count++]=(GeometryReader){format("%s",id),path,*keys,worker_owner(),line};
}
