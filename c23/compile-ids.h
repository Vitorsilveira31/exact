// Each entity gets a pair of scalar types. The low bit distinguishes
// a numeric wire value from an already printed ID. The table belongs
// to the compiler. Generated code still stores the canonical spelling.
static const char *id_entities[(ID_LIST-ID_BASE)/2];
static int entity_count;
static bool numeric_ids;

// Scalar ID lists reuse List storage. Keep the list marker separate from
// ARRAY, which selects Json storage and a record shape in the compiler.
static bool id_type(Type t) { return t>=ID_BASE && t<ID_LIST; }
static bool id_list(Type t) { return id_type(t^ID_LIST); }
static bool id_value(Type t) { return id_type(t&~(ID_LIST|OPTIONAL)); }
static bool text_list(Type t) { return t==LIST || id_list(t); }
static Type list_item(Type t) { return t==LIST ? STRING : t&~ID_LIST; }
static Type text_list_of(Type t) { return id_type(t) ? ID_LIST|t : LIST; }
static bool empty_literal(Expr value);
static bool empty_for(Expr value, Type expected) {
    return id_list(expected&~OPTIONAL) && (expected&OPTIONAL)==(value.type&OPTIONAL) && empty_literal(value);
}
static Type read_text_type(Type scalar) {
    if (!take("[")) return scalar;
    declared_limit=*p==']' ? EX_ROWS : integer();
    if (declared_limit<1 || declared_limit>EX_ROWS) fail("unsupported string list capacity");
    need("]");
    return text_list_of(scalar);
}
static bool numeric_id(Type t) { return id_type(t&~OPTIONAL) && (t&1); }
static bool numeric_id_list(Type t) { return id_list(t) && numeric_id(list_item(t)); }
static bool stored_text(Type t) { return string_type(t) || id_type(t); }

// Id and parseId are ordinary names unless the next token is a lone '<'.
static bool take_id_form(const char *word) {
    char *start = p;
    if (!take(word)) return false;
    space();
    if (*p == '<' && p[1] != '=') return true;
    p = start;
    return false;
}

static Type read_id(void) {
    need("<");
    const char *entity=name();
    bool numeric=false;
    if (take(",")) {
        numeric=take("number");
        if (!numeric) need("string");
    }
    need(">");
    numeric_ids|=numeric;
    int index=0;
    while (index<entity_count && !eq(id_entities[index],entity)) ++index;
    if (index==entity_count) {
        if (index==(ID_LIST-ID_BASE)/2) fail("too many ID entities");
        id_entities[entity_count++]=entity;
    }
    return (Type)(ID_BASE+2*index+numeric);
}

static bool same_entity(Type a, Type b) {
    return id_value(a) && (a&~1u)==(b&~1u);
}

static const char *id_label(Type t) {
    const char *entity=id_entities[((t&~(ID_LIST|OPTIONAL))-ID_BASE)/2];
    return format("Id<%s, %s>%s%s",entity,(t&1)?"number":"string",
                  (t&ID_LIST)?"[]":"",(t&OPTIONAL)?"?":"");
}

// Widen a numeric ID to the same entity's text carrier. Going the
// other way would erase significant leading zeros in an external key.
static void check_id(Type have, Type want) {
    if (same_entity(have,want)) {
        if ((want&1) && !(have&1))
            fail("cannot pass %s as %s",id_label(have),id_label(want));
        return;
    }
    if (id_value(have) && id_value(want))
        fail("type-id-mismatch: cannot mix %s and %s",id_label(have),id_label(want));
    fail("type-id-raw: use parseId to create an ID or formatId to read its text");
}

// A conditional, fallback or match has no destination carrier yet.
// Its common type must be independent of the order of its arms.
static Type joined_id(Type a, Type b) {
    return same_entity(a,b) ? (Type)(a&b) : a;
}

static void id_operands(Expr *left, Expr *right, bool equality) {
    if (!equality) fail("type-id-op: opaque IDs support only equality and inequality");
    if (!same_entity(left->type,right->type)) check_id(right->type,left->type);
    // Reuse the ordinary text or optional JSON equality operation.
    Type storage=(left->type&ID_LIST) ? LIST : STRING;
    left->type=right->type=(Type)(storage | (left->type&OPTIONAL));
}

static char *key_text(Expr value) {
    if (!stored_text(value.type)) fail("expected text or an ID");
    return value.code;
}
