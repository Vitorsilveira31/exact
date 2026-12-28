// Each entity gets a pair of scalar types. The low bit distinguishes
// a numeric wire value from an already printed ID. The table belongs
// to the compiler. Generated code still stores the canonical spelling.
static const char *id_entities[(RECORD-ID_BASE)/2];
static int entity_count;
static bool numeric_ids;

static bool id_type(Type t) { return t>=ID_BASE && t<RECORD; }
static bool numeric_id(Type t) { return id_type(t&~OPTIONAL) && (t&1); }
static bool stored_text(Type t) { return string_type(t) || id_type(t); }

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
        if (index==(RECORD-ID_BASE)/2) fail("too many ID entities");
        id_entities[entity_count++]=entity;
    }
    return (Type)(ID_BASE+2*index+numeric);
}

static bool same_entity(Type a, Type b) {
    return id_type(a&~OPTIONAL) && (a&~1u)==(b&~1u);
}

static const char *id_label(Type t) {
    const char *entity=id_entities[((t&~OPTIONAL)-ID_BASE)/2];
    return format("Id<%s, %s>",entity,numeric_id(t)?"number":"string");
}

// Widen a numeric ID to the same entity's text carrier. Going the
// other way would erase significant leading zeros in an external key.
static void check_id(Type have, Type want) {
    if (same_entity(have,want)) {
        if (numeric_id(want) && !numeric_id(have))
            fail("cannot pass %s as %s",id_label(have),id_label(want));
        return;
    }
    if (id_type(have&~OPTIONAL) && id_type(want&~OPTIONAL))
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
    left->type=right->type=(Type)(STRING | (left->type&OPTIONAL));
}

static char *key_text(Expr value) {
    if (!stored_text(value.type)) fail("expected text or an ID");
    return value.code;
}
