// A handler can supply the type of an unannotated action before its
// first invocation in the view. Read only type information here. The
// expression pass still checks every argument and builds each call once.
typedef struct { int level; char *name; Type type; } InferenceScope;

static Type view_reference(InferenceScope *locals, int size) {
    space();
    if (take_id_form("parseId")) return read_id();
    if (!alpha(*p)) return OPEN_VALUE;
    char *key=name();
    Binding *binding=lookup(key);
    Type t=binding ? binding->value.type : OPEN_VALUE;
    for (int i=size;i-->0;) if (locals[i].name && eq(locals[i].name,key)) {
        t=locals[i].type;
        break;
    }
    while (take(".")) {
        if (t<RECORD || (int)t>=RECORD+shape_count || !alpha(*p)) return OPEN_VALUE;
        Shape *s=&shapes[t-RECORD];
        key=name();
        int i=0;
        while (i<s->count && !eq(s->fields[i],key)) ++i;
        if (i==s->count) return OPEN_VALUE;
        t=s->types[i];
    }
    return t;
}

// Skip a quoted attribute as a whole. A title containing press=... is
// text, even if it names a real action.
static void skip_inference_literal(void) {
    char delimiter=*p++;
    while (*p && *p!=delimiter) {
        if (*p=='\\' && p[1]) ++p;
        ++p;
    }
    if (*p) ++p;
}

// A derive may use an empty state before the action supplying its
// first item. Inspect simple, unambiguous writes without generating C.
// More complex expressions are constrained at the assignment itself.
static Type incoming_item(void) {
    space();
    if (!take_id_form("parseId")) return view_reference(NULL,0);
    Type t=read_id();
    if (!take("(")) return OPEN_VALUE;
    int nesting=1;
    while (nesting && !end()) {
        if (*p=='"' || *p==96) { skip_inference_literal(); continue; }
        if (*p=='(') ++nesting;
        if (*p==')') --nesting;
        ++p;
    }
    return nesting ? OPEN_VALUE : t;
}

static Type incoming_list(const char *id) {
    bool call=take(id);
    if (call && !take(".")) return OPEN_VALUE;
    if (call && (take("append") || take("prepend"))) {
        if (!take("(")) return OPEN_VALUE;
        Type t=incoming_item();
        return id_type(t) && take(")") && end() ? text_list_of(t) : OPEN_VALUE;
    }
    if (call && !(take("concat") && take("("))) return OPEN_VALUE;
    if (!take("[")) {
        Type t=view_reference(NULL,0);
        return id_list(t) && (!call || take(")")) && end() ? t : OPEN_VALUE;
    }
    Type t=incoming_item();
    if (!id_type(t)) return OPEN_VALUE;
    while (take(",")) {
        Type u=incoming_item();
        if (!same_entity(t,u)) return OPEN_VALUE;
        t=joined_id(t,u);
    }
    return take("]") && (!call || take(")")) && end() ? text_list_of(t) : OPEN_VALUE;
}

static Type initial_list_type(const char *id) {
    char *saved=p, *after=cursor;
    int at=line, level=indent;
    Type inferred=OPEN_VALUE;
    bool in_action=false;
    for (skip_line(); indent>=level; skip_line()) {
        if (indent==level) in_action=take("action");
        else if (in_action && take(id) && take("=")) {
            if (take("[]") && end()) continue;
            inferred=incoming_list(id);
            break;
        }
    }
    p=saved;
    cursor=after;
    line=at;
    indent=level;
    return inferred;
}

static Type view_argument_type(int level, const char *action) {
    while (indent>=level && !(indent==level && take("view"))) skip_line();
    if (indent<level) return OPEN_VALUE;
    InferenceScope locals[MAX_DEPTH];
    int size=0;
    for (skip_line();indent>level;skip_line()) {
        while (size && locals[size-1].level>=indent) --size;
        if (size==MAX_DEPTH) return OPEN_VALUE;
        if (take("match")) {
            Type t=view_reference(locals,size);
            locals[size++]=(InferenceScope){indent,NULL,t};
            continue;
        }
        if (take("some") && take("(") && size && !locals[size-1].name) {
            Type t=locals[size-1].type;
            locals[size++]=(InferenceScope){indent,name(),t&~OPTIONAL};
            continue;
        }
        if (take("for")) {
            space();
            if (!alpha(*p)) continue;
            char *id=name();
            if (!take("in")) continue;
            Type t=view_reference(locals,size);
            Type element=t&ARRAY ? t&~ARRAY : text_list(t) ? list_item(t) : t==NUMBERS ? NUMBER : OPEN_VALUE;
            locals[size++]=(InferenceScope){indent,id,element};
            continue;
        }
        bool menu=take("select"), listener=false;
        Type choice=OPEN_VALUE;
        while (!end()) {
            if (*p=='"' || *p==96) { skip_inference_literal(); continue; }
            if (!alpha(*p)) { ++p; continue; }
            char *key=name();
            if (!take("=")) continue;
            if (menu && eq(key,"value")) choice=view_reference(locals,size);
            else if ((eq(key,"press") || eq(key,"input") || eq(key,"change")) && take(action)) {
                if (take("(")) return view_reference(locals,size);
                listener=true;
            }
        }
        if (listener && menu && choice!=OPEN_VALUE)
            return id_type(choice) ? (Type)(choice&~1u) : STRING;
    }
    return OPEN_VALUE;
}
