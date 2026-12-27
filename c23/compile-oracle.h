// Only --test-oracle may resolve undeclared data sources in difftest fixtures.
static bool test_oracle;
static int oracle_count, oracle_forwards;
static const char *oracle_bindings[MAX_PROVIDERS], *oracle_forward[MAX_PROVIDERS];
static int oracle_index(const char *binding) {
    for (int i=0;i<oracle_count;++i)
        if (oracle_bindings[i] && eq(oracle_bindings[i],binding)) return i;
    return -1;
}
static int oracle_slot(const char *binding) {
    if (oracle_count==MAX_PROVIDERS) fail("too many test source slots");
    oracle_bindings[oracle_count]=binding;
    return oracle_count++;
}
static char *oracle_shape(Type t, bool flags, int depth) {
    if (depth>=32) fail("test source shape too deep");
    if (t==NUMBER_OPTIONS || t==MATRIX)
        return format(".kind=J_ARRAY,.fields=(const OracleType[]){{%s}}",
                      oracle_shape(t==MATRIX ? NUMBERS : NUMBER|OPTIONAL,false,depth+1));
    if (t&OPTIONAL || t&ARRAY || t==NUMBERS || t==LIST) {
        Type inner=t&OPTIONAL ? t&~OPTIONAL : t&ARRAY ? t&~ARRAY :
                   t==LIST ? STRING : flags ? BOOL : NUMBER;
        return format(".kind=%s,.fields=(const OracleType[]){{%s}}",t&OPTIONAL?"O_OPTION":"J_ARRAY",
                      oracle_shape(inner,flags,depth+1));
    }
    // A send may precede the first write that determines an option's scalar type.
    if (t==OPEN_VALUE) return ".kind=O_OPEN";
    if (t==NUMBER) return ".kind=J_NUMBER";
    if (t==BOOL) return ".kind=J_BOOL";
    if (t==STRING) return ".kind=J_STRING";
    if (vocabulary(t)) {
        Vocabulary *v=&vocabularies[t-VOCAB];
        char *values="";
        for (int i=0;i<v->count;++i) values=format("%s%s,",values,v->values[i]);
        return format(".kind=J_STRING,.count=%d,.members=(const char *const[]){%s}",v->count,values);
    }
    if (t<RECORD || (int)t>=RECORD+shape_count || enum_for(t)) fail("unsupported test source result type");
    Shape *s=&shapes[t-RECORD];
    char *fields="";
    for (int i=0;i<s->count;++i) {
        if (s->numeric_id[i]) fail("numeric IDs unsupported in test sources");
        fields=format("%s{.key=\"%s\",%s},",fields,s->fields[i],
                      oracle_shape(s->types[i],s->flags[i],depth+1));
    }
    return format(".kind=J_OBJECT,.count=%d,.fields=(const OracleType[]){%s{0}}",s->count,fields);
}
static char *oracle_type(Type t) {
    return format("&(const OracleType){%s}",oracle_shape(t,declared_flags,0));
}
static char *oracle_args(void) {
    char *args="";
    if (!take(")")) {
        do {
            Expr a=expression(0);
            if (a.type>=RECORD) {
                args=format("%soracle_input(%s,%s,&(OracleInput){0}),",args,a.code,oracle_type(a.type));
                continue;
            }
            const char *kind=a.type==NUMBER ? "J_NUMBER,.number" : a.type==BOOL ? "J_BOOL,.number" :
                             string_type(a.type) ? "J_STRING,.text" : NULL;
            if (!kind) fail("unsupported test source argument");
            if (a.type==NUMBER) a.code=format("slot_number(%s)",a.code);
            args=format("%s{.kind=%s=%s},",args,kind,a.code);
        } while (take(","));
        need(")");
    }
    return format("(const Json[]){%s{0}}",args);
}
static Type oracle_decl(int i, char *source) {
    char *args=oracle_args();
    char *gate=take("when") ? as(expression(0),BOOL) : "1";
    need("as");need("shape");
    Type result=type();
    if (take("?")) result|=OPTIONAL;
    if (take("else")) {need("empty");need("(");need(")");}
    int slot=oracle_slot(provider_names[i]);
    provider_reads[i]=format("oracle_read(%d,\"%s\",%s,(%s)?%s:NULL)",slot,source,oracle_type(result),gate,args);
    // The differential source returns synchronously and never reports a failure.
    pending_reads[i]=failed_reads[i]="0";
    return result;
}
