// State paths in test scripts can cross optional values and index lists.
// Keep them separate from application expressions. A missing parent or
// out-of-range index must not satisfy a check for an absent optional field.
static char *test_path_check(Expr root, bool wait) {
    Type t=root.type;
    bool length=false, direct=id_list(root.type);
    char *v=root.code, *valid="!boot_refused";
    while (take(".")) {
        t &= ~OPTIONAL;
        if (direct) {
            if (*p=='0' && digit(p[1])) fail("leading zero in observation index");
            int index=integer();
            valid=format("%s && (%s)->count>%d",valid,v,index);
            v=format("list_text(%s,%d)",v,index);
            t=list_item(t);
            break;
        }
        valid=format("%s && (%s)!=NULL",valid,v);
        if ((t&ARRAY) || t==MATRIX || t==NUMBERS || text_list(t) || t==NUMBER_OPTIONS) {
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
            t=t&ARRAY ? t&~ARRAY : t==MATRIX ? NUMBERS : text_list(t) ? list_item(t) :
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
    if (!length && !direct) valid=format("%s && (%s)!=NULL",valid,v);
    t &= ~OPTIONAL;
    // Observations see the original carrier, including numeric JSON
    // values and leading zeros in string IDs.
    if (id_type(t)) {
        if (!direct) v=format("record_id(%s,%s)",buffer(),v);
        if (numeric_id(t)) {
            v=format("parse_numeric(%s)",v);
            valid=format("%s && (%s)!=NULL",valid,v);
            t=NUMBER;
        }
    }
    bool choices=eq(op,"in");
    char *matches="0";
    do {
        char *cmp;
        if (stored_text(t)) {
            if (!choices && !eq(op,"==") && !eq(op,"!=")) fail("expected a text equality check");
            char *text=id_type(t) ? v : format("json_text(%s)",v);
            cmp=format("%sequal(%s,%s)",eq(op,"!=")?"!":"",text,string());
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
        bool path=*p=='.', index=path && digit(p[1]);
        p=start;
        if (b && ((id_list(b->value.type) && index) ||
                  (b->value.type>=RECORD && (path || (wait && (b->value.type&OPTIONAL))))))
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

// Compile inline corpus steps only into the headless test binary.
static char *tests[MAX_LINES];
static int steps, cases;
#include "compile-assert-check.h"
// Assertions in a file or its local dependencies are compiled only in
// the separate test invocation. They cannot add buffers to a shipped app.
static void pure_assertion(void) {
    if (check_only) check_scalar_assertion();
    if (!test_asserts) {
        skip_line();
        return;
    }
    if (steps==MAX_LINES) fail("too many assertions");
    in_assert=true;
    Expr lhs=expression(0);
    char *ok;
    if (take("===")) {
        Expr rhs=expression(0);
        lhs=typed_empty(lhs,rhs.type);
        rhs=typed_empty(rhs,lhs.type);
        if (id_value(lhs.type) || id_value(rhs.type)) id_operands(&lhs,&rhs,true);
        char *a=lhs.code, *b=as(rhs,lhs.type);
        if (string_type(lhs.type)) ok=format("equal(%s,%s)",a,b);
        else if (lhs.type==NUMBERS || lhs.type==BOOLS) ok=format("numbers_equal(%s,%s)",a,b);
        else if (lhs.type==LIST) ok=format("strings_equal(%s,%s)",a,b);
        else if (lhs.type>=RECORD) ok=format("json_equal(%s,%s)",a,b);
        else if (lhs.type==BOOL || lhs.type==NUMBER) ok=format("((%s)==(%s))",a,b);
        else fail("expected comparable values");
    } else ok=as(lhs,BOOL);
    in_assert=false;
    if (!end()) fail("expected a pure assertion");
    ++cases;
    tests[steps++]=format("overflow=0; if (!(%s) || overflow) { fprintf(stderr,"
        "\"%%s:%d: assertion failed\\n\",%s); ++errors; }",ok,line,data_string(path,(int)strlen(path)));
    next();
}
#include "compile-properties.h"
static void test_cases(void) {
    if (property_path) property_sidecar();
    while (indent == 0 && take("test")) {
        char *title=string();
        if (oracle_count) {
            // script.rs uses the fixture path relative to semantics/ and the test title.
            const char *file=property_path ? property_source : path;
            for (const char *s=file;(s=strstr(s,"/corpus/"));++s) file=s+1;
            if (steps==MAX_LINES) fail("too many test steps");
            tests[steps++]=format("oracle_begin(%s \": \" %s);",data_string(file,(int)strlen(file)),title);
        }
        ++cases;
        if (steps==MAX_LINES) fail("too many test steps");
        int level = block(0);
        bool wait = false;
        char *boot = property_path ? property_boot(level)
                                   : "ex_init(); test_clock_start(); if (overflow && !boot_refused) ++errors;";
        tests[steps++] = boot;
        while (indent == level) {
            char *step;
            if (property_path && take("reload")) {
                step = boot;
            } else if (take("clock")) {
                if (take("until")) {
                    need("state");
                    char *check=test_state_check(true);
                    need("within");
                    integer();
                    // Like settle.rs, an unmet wait stops this script's prefix.
                    wait = property_path != NULL;
                    step=format("%s if (!(%s)) { fprintf(stderr,\"unmet wait at line %d\\n\"); ++errors; %s }",
                                property_clock("test_land();"),check,line,wait ? format("goto end%d;",cases) : "");
                } else if (take("settle")) step = property_clock("test_settle();");
                else if (take("data")) step = property_clock("test_data_clock();");
                else {
                    need("+");
                    space();
                    if (!digit(*p)) fail("expected clock milliseconds");
                    step = property_clock(format("test_advance(%s);", number_literal()));
                }
                if (!end()) fail("unexpected clock syntax");
            } else if (take("tap")) {
                char *id = string();
                step = property_path ? property_input(format("ex_press(find(%s))", id))
                                     : format("test_press(find(%s));", id);
            } else if (take("type")) {
                char *i = format("find(%s)", string());
                char *value = string();
                step = property_path ? property_input(format("ex_input(%s,%s)", i, value))
                                     : format("test_input(%s,%s);", i, value);
            } else {
                need("expect");
                char *check;
                if (take("state"))
                    check = test_state_check(false);
                else if (take("sound")) check=test_sound_check();
                else if (take("tree")) {
                    bool has = take("has");
                    if (!has) need("missing");
                    check = format("(%sex_visible(find(%s)))", has ? "" : "!", string());
                } else {
                    need("text");
                    char *i = format("find(%s)", string());
                    need("==");
                    need("\"");
                    char *text=read_literal('"',true);
                    ++p;
                    check=format("test_text_is(%s,%s,sizeof(%s)-1)",i,text,text);
                }
                step = format("if (!(%s)) { fprintf(stderr,\"failed at line %d\\n\"); ++errors; }",
                              check, line);
            }
            if (steps==MAX_LINES) fail("too many test steps");
            tests[steps++] = step;
            next();
        }
        if (wait) {
            if (steps==MAX_LINES) fail("too many test steps");
            tests[steps++] = format("end%d: ;", cases);
        }
    }
}
