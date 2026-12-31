// String enums retain their vocabulary until code generation. Both the
// inline form and named declarations store ordinary strings at runtime.
typedef struct {
    char *values[MAX_FIELDS];
    int count;
} Vocabulary;
static Vocabulary vocabularies[ID_BASE - VOCAB];
static int vocabulary_count;

static bool has_literal(const Vocabulary *v, const char *literal) {
    for (int i = 0; i < v->count; ++i)
        if (eq(v->values[i], literal)) return true;
    return false;
}
static bool accepts_literal(Type t, Expr e) {
    Vocabulary *v = &vocabularies[t - VOCAB];
    if (e.type == STRING) return has_literal(v, e.code);
    if (!vocabulary(e.type)) return false;
    Vocabulary *other = &vocabularies[e.type - VOCAB];
    for (int i = 0; i < other->count; ++i)
        if (!has_literal(v, other->values[i])) return false;
    return true;
}
static Type read_vocabulary(int level) {
    Vocabulary v = {0};
    bool has_default = false;
    do {
        if (level > 0 && v.count) take("|");
        if (level >= 0 && take("*")) {
            if (has_default) fail("duplicate default in string enum");
            has_default = true;
        }
        char *literal = string();
        if (has_literal(&v, literal)) fail("duplicate string enum member");
        if (v.count == MAX_FIELDS) fail("too many string enum members");
        v.values[v.count++] = literal;
        if (level > 0) next();
    } while (level > 0 ? indent == level : take(level < 0 ? "," : "|"));
    for (int i = 0; i < vocabulary_count; ++i) {
        Vocabulary *other = &vocabularies[i];
        if (v.count != other->count) continue;
        int j = 0;
        while (j < v.count && eq(v.values[j], other->values[j])) ++j;
        if (j == v.count) return (Type)(VOCAB + i);
    }
    if (vocabulary_count == ID_BASE - VOCAB) fail("too many string enums");
    vocabularies[vocabulary_count] = v;
    return (Type)(VOCAB + vocabulary_count++);
}
static Type inline_vocabulary(void) {
    need("<");
    Type t = read_vocabulary(-1);
    need(">");
    return t;
}

// A tagged enum owns a distinct type in the record namespace. Its cases
// share the JSON wire layout {"$":"Case", ...payload}, including empty cases.
// NULL stays available for none, even for an option of a fieldless enum.
typedef struct {
    char *name;
    int first, count;
} EnumDecl;
typedef struct {
    char *name;
    int first, count;
} Variant;
static EnumDecl enums[MAX_SHAPES];
static Variant variants[MAX_LINES];
static struct {
    char *name;
    Type type;
    int limit;
} payload[MAX_LINES];
static int variant_count, payload_count;

static EnumDecl *enum_for(Type t) {
    return t >= RECORD && t < RECORD + MAX_SHAPES && enums[t - RECORD].name
               ? &enums[t - RECORD] : NULL;
}
static Type enum_type(char *id) {
    LocalName ref = resolve_local(id);
    for (int i = 0; i < shape_count; ++i)
        if (shapes[i].owner == ref.owner && enums[i].name && eq(enums[i].name, ref.name))
            return (Type)(RECORD + i);
    return NUMBER;
}
static Variant *find_variant(EnumDecl *e, const char *id) {
    for (int i = 0; i < e->count; ++i) {
        Variant *v = &variants[e->first + i];
        if (eq(v->name, id)) return v;
    }
    return NULL;
}
static void variant_decl(void) {
    if (shape_count == MAX_SHAPES) fail("too many types");
    EnumDecl *e = &enums[shape_count];
    Shape *s = &shapes[shape_count];
    s->owner = path;
    s->name = name();
    check_local(s->name);
    for (int i = 0; i < shape_count; ++i)
        if ((!shapes[i].owner || shapes[i].owner == path) && eq(s->name, shapes[i].name))
            fail("duplicate type '%s'", s->name);
    need("=");
    int level = end() ? block(0) : 0;
    take("|");
    space();
    if (*p == '"' || *p == '*') {
        s->vocabulary = read_vocabulary(level);
        if (!level) next();
        ++shape_count;
        return;
    }
    e->name = s->name;
    e->first = variant_count;
    do {
        if (e->count) {
            if (level) take("|");
            else need("|");
        }
        if (variant_count == MAX_LINES || e->count == MAX_FIELDS) fail("too many variants");
        char *id = name();
        if (*id < 'A' || *id > 'Z') fail("variant '%s' must start with an uppercase letter", id);
        if (find_variant(e, id)) fail("duplicate variant '%s'", id);
        Variant *v = &variants[variant_count++];
        *v = (Variant){id, payload_count, 0};
        ++e->count;
        if (take("(")) {
            while (!take(")")) {
                if (payload_count == MAX_LINES || v->count == 23) fail("too many enum fields");
                char *key = name();
                for (int i = v->first; i < payload_count; ++i)
                    if (eq(payload[i].name, key)) fail("duplicate variant field '%s'", key);
                need(":");
                payload[payload_count].name = key;
                payload[payload_count].type = function_type();
                payload[payload_count++].limit = open_number_list ? 0 : declared_limit;
                ++v->count;
                if (!take(",")) { need(")"); break; }
            }
        }
        if (level) next();
    } while (level ? indent == level : !end());
    if (!level) next();
    ++shape_count;
}

static char *bounded_field(const char *, Type, int);
static char *field_init(const char *, Type);
static char *object_call(char *, int);
static Expr make_variant(Type t) {
    EnumDecl *e = enum_for(t);
    need(".");
    char *id = name();
    Variant *v = find_variant(e, id);
    if (!v) fail("unknown variant '%s.%s'", e->name, id);
    char *fields = format("{.key=\"$\",.kind=J_STRING,.text=\"%s\"},", id);
    if (take("(")) {
        for (int j = v->first; j < v->first + v->count; ++j) {
            if (j != v->first) need(",");
            fields = format("%s%s", fields, bounded_field(payload[j].name, payload[j].type, payload[j].limit));
        }
        if (v->count) take(",");
        need(")");
    } else if (v->count) fail("expected %d arguments to '%s.%s'", v->count, e->name, id);
    return (Expr){t, object_call(fields, v->count + 1)};
}

// Expressions, actions and views check the same patterns. Only bindings
// introduced in this arm must be distinct, and '_' never introduces a name.
typedef struct {
    Expr subject;
    EnumDecl *decl;
    char *seen[MAX_FIELDS];
    int count;
    bool wildcard;
} Match;
static Match match_subject(void) {
    Expr x = expression(0);
    EnumDecl *e = enum_for(x.type);
    if (!e && !(x.type & OPTIONAL) && !string_type(x.type))
        fail("expected an enum, string or option in match");
    return (Match){.subject = x, .decl = e};
}
static void matched(Match *m, char *id) {
    for (int i = 0; i < m->count; ++i)
        if (eq(m->seen[i], id)) fail("duplicate match pattern '%s'", id);
    if (m->count == MAX_FIELDS) fail("too many match patterns");
    m->seen[m->count++] = id;
}
static void match_binding(int start, Expr value) {
    char *id = name();
    if (eq(id, "_")) return;
    for (int i = start; i < bound; ++i)
        if (eq(bindings[i].name, id)) fail("duplicate binding '%s'", id);
    if (bound == MAX_LINES) fail("too many names");
    bindings[bound++] = (Binding){id, value, false, 0};
}
static char *match_pattern(Match *m, bool braced) {
    if (m->wildcard) fail("unreachable arm after wildcard");
    if (braced || !modern) need("case"); else take("case");
    Type t = m->subject.type;
    char *code = m->subject.code;
    int start = bound;
    if (take("_")) {
        if ((t & OPTIONAL) && m->count != 1) fail("expected one option arm before wildcard");
        m->wildcard = true;
        return "1";
    }
    if (t & OPTIONAL) {
        if (take("none")) {
            matched(m, "none");
            return format("(!%s)", code);
        }
        need("some");
        matched(m, "some");
        need("(");
        match_binding(start, project((Type)(t & ~OPTIONAL), code));
        need(")");
        return code;
    }
    if (string_type(t)) {
        char *condition = NULL;
        do {
            char *literal = string();
            if (vocabulary(t) && !has_literal(&vocabularies[t - VOCAB], literal))
                fail("unknown string enum member");
            matched(m, literal);
            char *test = format("equal(%s,%s)", code, literal);
            condition = condition ? format("(%s||%s)", condition, test) : test;
        } while (take("|"));
        return condition;
    }
    char *id = name();
    if (take(".")) {
        if (enum_type(id) != t) fail("expected a '%s' pattern", m->decl->name);
        id = name();
    }
    Variant *v = find_variant(m->decl, id);
    if (!v) fail("unknown variant '%s.%s'", m->decl->name, id);
    matched(m, id);
    if (take("(")) {
        for (int j = v->first; j < v->first + v->count; ++j) {
            if (j != v->first) need(",");
            char *member = format("json_member(%s,\"%s\")", code, payload[j].name);
            match_binding(start, project(payload[j].type, member));
        }
        if (v->count) take(",");
        need(")");
    } else if (v->count) fail("expected %d bindings for '%s'", v->count, id);
    return format("equal(json_text(json_member(%s,\"$\")),\"%s\")", code, id);
}
static void match_complete(const Match *m, bool in_view) {
    if (m->wildcard) return;
    if (m->decl) {
        if (m->count != m->decl->count) fail("incomplete match on '%s'", m->decl->name);
    } else if (vocabulary(m->subject.type)) {
        if (m->count != vocabularies[m->subject.type - VOCAB].count) fail("incomplete string enum match");
    } else if (m->subject.type == STRING) fail("match on string needs a wildcard");
    else if (m->count != 2 && !(in_view && m->count == 1 && eq(m->seen[0], "some")))
        fail("incomplete option match");
}
static Expr typed_empty(Expr, Type);
static void track_list(Expr, const char *, int, bool);
static Expr match_expression(void) {
    Match m = match_subject();
    need("{");
    char *conditions[MAX_FIELDS + 1], *branches[MAX_FIELDS + 1];
    Type type = NUMBER;
    int count = 0;
    bool all_empty = true;
    while (!take("}")) {
        int saved = bound;
        if (count == MAX_FIELDS + 1) fail("too many match arms");
        conditions[count] = match_pattern(&m, true);
        need("=>");
        Expr value = expression(0);
        bound = saved;
        // The first typed list fixes the element type of all preceding [] arms.
        if (all_empty && !empty_literal(value)) {
            Type prior = type;
            for (int j = 0; j < count; ++j) {
                Expr fixed = typed_empty((Expr){prior, branches[j]}, value.type);
                type = fixed.type;
                branches[j] = fixed.code;
            }
            all_empty = false;
        }
        if (count) value = typed_empty(value, type);
        // A state initialized with none may first be read through a match.
        // The concrete branch fixes the type of its unwrapped payload.
        if (count==1 && type==OPEN_VALUE && value.type!=OPEN_VALUE) {
            Expr prior=typed_argument((Expr){type,branches[0]},value.type);
            type=prior.type;
            branches[0]=prior.code;
        } else if (count && value.type==OPEN_VALUE && type!=OPEN_VALUE) {
            value=typed_argument(value,type);
        }
        // An absent optional CSS value clears the inline declaration.
        if (untyped_none(value)) value = optional_style ? (Expr){STRING,"\"\""} : (Expr){EMPTY_OPTION,value.code};
        if (!count || (type == EMPTY_OPTION && (value.type & OPTIONAL))) type = value.type;
        if (value.type == EMPTY_OPTION && (type & OPTIONAL)) value.type = type;
        if (length_expression && count && type==NUMBER && value.type==STRING) {
            for (int j=0;j<count;++j)
                branches[j]=concat(format("decimal(%s,%s)",buffer(),branches[j]),"\"px\"");
            type=STRING;
        } else if (length_expression && count && type==STRING && value.type==NUMBER)
            value=(Expr){STRING,concat(format("decimal(%s,%s)",buffer(),value.code),"\"px\"")};
        type=joined_id(type,value.type);
        branches[count++] = as(value, type);
        take(",");
    }
    match_complete(&m, false);
    if (duo && (m.subject.type & OPTIONAL) && eq(m.subject.code, "NULL"))
        return (Expr){type, branches[eq(m.seen[0], "some")]};
    char *result = branches[--count];
    while (count > 0) {
        --count;
        const char *prior=result;
        result = format("(%s?%s:%s)", conditions[count], branches[count], result);
        if (check_only && type==STRING) check_match_choices(result,branches[count],prior);
    }
    Expr value = {type, result};
    if (all_empty) track_list(value, NULL, 0, true);
    return value;
}
