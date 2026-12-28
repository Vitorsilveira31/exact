// Evaluate the closed scalar subset of a pure assertion. Never invoke a host
// or compile and execute generated code. An unsupported operand leaves the
// whole assertion to --test-asserts, including the unchosen arm of a choice.
#include <math.h>
typedef struct { Type type; double value; const char *text; } AssertScalar;
typedef struct { const Function *fn; AssertScalar args[MAX_ARGS]; } AssertScope;
static int assert_budget;
static bool assert_expression(const AssertScope *,int,int,AssertScalar *);

static bool assert_equal(AssertScalar a,AssertScalar b) {
    return a.type==b.type && (a.type==STRING ? eq(a.text,b.text) : a.value==b.value);
}
static bool assert_binary(AssertScalar *left,const BinaryOp *op,AssertScalar right) {
    if (left->type!=right.type) return false;
    double x=left->value, y=right.value;
    const char *token=op->token;
    if (op->rank==3) {
        bool same=assert_equal(*left,right);
        *left=(AssertScalar){BOOL,same==eq(token,"=="),NULL};
    } else if (op->rank<=2 && left->type==BOOL) {
        left->value=op->rank==1 ? x || y : x && y;
    } else if (left->type!=NUMBER) return false;
    else if (op->rank==4) {
        left->type=BOOL;
        left->value=eq(token,"<") ? x<y : eq(token,">") ? x>y : eq(token,"<=") ? x<=y : x>=y;
    } else if (eq(token,"+")) left->value=x+y;
    else if (eq(token,"-")) left->value=x-y;
    else if (eq(token,"*")) left->value=x*y;
    else if (eq(token,"/")) {
        if (y!=0) left->value=x/y;
        else if (x==0 || isnan(x)) left->value=NAN;
        else left->value=signbit(x)==signbit(y) ? INFINITY : -INFINITY;
    } else if (eq(token,"%")) {
        if (!y) left->value=NAN;
        else if (x>=-0x1p53 && x<=0x1p53 && y>=-0x1p53 && y<=0x1p53 &&
                 (long long)x==x && (long long)y==y) {
            left->value=(long long)x % (long long)y;
            if (!left->value && signbit(x)) left->value=-0.0;
        } else return false;
    } else return false;
    return true;
}

static bool assert_name(const AssertScope *scope,int level,AssertScalar *out) {
    char *id=name();
    if (!take("(")) {
        if (!scope) return false;
        for (int i=0;i<scope->fn->count;++i) if (eq(id,scope->fn->params[i])) {
            *out=scope->args[i];
            return true;
        }
        return false;
    }
    LocalName ref=resolve_local(id);
    const Function *fn=NULL;
    for (int i=0;i<function_count;++i)
        if (functions[i].owner==ref.owner && eq(functions[i].name,ref.name)) fn=&functions[i];
    if (!fn || fn->local_count) return false;
    AssertScope child={.fn=fn};
    for (int i=0;i<fn->count;++i) {
        if (i && !take(",")) return false;
        if (!assert_expression(scope,level+1,0,&child.args[i]) || child.args[i].type!=fn->types[i])
            return false;
    }
    if (!take(")")) return false;
    char *after=p;
    const char *caller=path;
    p=fn->rhs;
    path=fn->owner;
    bool ok=assert_expression(&child,level+1,0,out) && end() && out->type==fn->result;
    p=after;
    path=caller;
    return ok;
}

static bool assert_expression(const AssertScope *scope,int level,int prec,AssertScalar *out) {
    if (level>=MAX_DEPTH || --assert_budget<0) return false;
    if (take("(")) {
        if (!assert_expression(scope,level+1,0,out) || !take(")")) return false;
    } else if (take("-") || take("!")) {
        bool negative=p[-1]=='-';
        if (!assert_expression(scope,level+1,6,out) || out->type!=(negative ? NUMBER : BOOL)) return false;
        out->value=negative ? -out->value : !out->value;
    } else if (take("true")) *out=(AssertScalar){BOOL,1,NULL};
    else if (take("false")) *out=(AssertScalar){BOOL,0,NULL};
    else if (digit(*p)) *out=(AssertScalar){NUMBER,strtod(number_literal(),NULL),NULL};
    else if (*p=='"') {
        // The assertion can contain a string outside the runtime's escape
        // repertoire. Leave it to the full test path in that case.
        size_t n=strcspn(p+1,"\"\\");
        if (n>=CAP || p[n+1]!='"') return false;
        *out=(AssertScalar){STRING,0,string()};
    } else if (!alpha(*p) || !assert_name(scope,level,out)) return false;
    for (;;) {
        const BinaryOp *op=binary_op(prec,true);
        if (!op) break;
        AssertScalar right;
        if (!assert_expression(scope,level+1,op->rank,&right) || !assert_binary(out,op,right))
            return false;
    }
    if (!prec && take("?")) {
        AssertScalar yes,no;
        if (out->type!=BOOL || !assert_expression(scope,level+1,0,&yes) || !take(":") ||
            !assert_expression(scope,level+1,0,&no) || yes.type!=no.type) return false;
        *out=out->value ? yes : no;
    }
    return true;
}
static void check_scalar_assertion(void) {
    char *start=p;
    size_t before=used;
    bool large=large_literal;
    assert_budget=MAX_LINES;
    AssertScalar lhs,rhs={BOOL,1,NULL};
    if (assert_expression(NULL,0,0,&lhs) && (!take("===") || assert_expression(NULL,0,0,&rhs)) &&
        end() && !assert_equal(lhs,rhs)) {
        if (lhs.type==NUMBER && rhs.type==NUMBER)
            fail("[assert-failed] expected %.17g, got %.17g",rhs.value,lhs.value);
        fail("[assert-failed] compile-time assertion failed");
    }
    large_literal=large;
    used=before;
    p=start;
}
