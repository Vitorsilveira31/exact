// State paths in test scripts can cross optional values and index lists.
// Keep them separate from application expressions. A missing parent or
// out-of-range index must not satisfy a check for an absent optional field.
static char *test_path_check(Expr root, bool wait) {
    Type t=root.type;
    bool length=false;
    char *v=root.code, *valid="!boot_refused";
    while (take(".")) {
        t &= ~OPTIONAL;
        valid=format("%s && (%s)!=NULL",valid,v);
        if ((t&ARRAY) || t==MATRIX || t==NUMBERS || t==LIST || t==NUMBER_OPTIONS) {
            if (take("length")) {
                length=true;
                v=format("json_count(%s)",v);
                t=NUMBER;
                break;
            }
            if (*p=='0' && digit(p[1])) fail("leading zero in observation index");
            int i=integer();
            valid=format("%s && json_count(%s)>%d",valid,v,i);
            v=format("json_item(%s,%d)",v,i);
            t=t&ARRAY ? t&~ARRAY : t==MATRIX ? NUMBERS : t==LIST ? STRING :
              t==NUMBER_OPTIONS ? NUMBER|OPTIONAL : NUMBER;
            if (t&OPTIONAL) v=format("((%s)->kind==J_NULL?NULL:(%s))",v,v);
        } else {
            if (t<RECORD || (int)t>=RECORD+shape_count) fail("expected a record in state path");
            Shape *s=&shapes[t-RECORD];
            char *member=name();
            int j=0;
            while (j<s->count && !eq(member,s->fields[j])) ++j;
            if (j==s->count) fail("unknown field in state path");
            t=s->types[j];
            v=format("json_member(%s,\"%s\")",v,member);
        }
    }
    const char *op=take("==") ? "==" : wait ? NULL : take("in") ? "in" : take("!=") ? "!=" :
                   take("<=") ? "<=" : take(">=") ? ">=" : take("<") ? "<" : take(">") ? ">" : NULL;
    if (!op) fail("expected a state comparison");
    if ((t&OPTIONAL) && (take("null") || take("none"))) {
        if (!eq(op,"==") && !eq(op,"!=")) fail("expected an equality check");
        return format("(%s && (%s)%sNULL)",valid,v,op);
    }
    if (!length) valid=format("%s && (%s)!=NULL",valid,v);
    t &= ~OPTIONAL;
    bool choices=eq(op,"in");
    char *matches="0";
    do {
        char *cmp;
        if (string_type(t)) {
            if (!choices && !eq(op,"==") && !eq(op,"!=")) fail("expected a text equality check");
            cmp=format("%sequal(json_text(%s),%s)",eq(op,"!=")?"!":"",v,string());
        } else if (t==NUMBER || t==BOOL) {
            cmp=format("(%s%s%s)",length?v:format("json_num(%s)",v),choices?"==":op,as(atom(),t));
        } else fail("expected a scalar observation");
        matches=format("%s || %s",matches,cmp);
    } while (choices && !end());
    return format("(%s && (%s))",valid,matches);
}
static char *test_state_check(bool wait) {
    space();
    char *start=p;
    if (alpha(*p)) {
        Binding *b=resolve(name());
        bool path=*p=='.';
        p=start;
        if (b && b->value.type>=RECORD && (path || (wait && (b->value.type&OPTIONAL))))
            return test_path_check(primary(),wait);
    }
    return format("(!boot_refused && (%s))",as(expression(0),BOOL));
}

static char *test_sound_check(void) {
    observe_sounds=true;
    bool has=take("has");
    if (!has) need("missing");
    char *src=string(), *at=NULL;
    bool cancelled=false;
    while (!end()) {
        if (!at && take("at")) {
            space();
            if (!digit(*p)) fail("expected a sound start time");
            at=number_literal();
        } else if (!cancelled && take("by")) {
            need("cancelled");
            cancelled=true;
        } else fail("unsupported or duplicate sound observation");
    }
    return format("%stest_sound(%s,%s,%d)",has?"":"!",src,at?at:"-1",cancelled);
}
