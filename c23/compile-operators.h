// Use the same binary precedences for normal expressions and pure assertions.
typedef struct { char *token; int rank; } BinaryOp;
static const BinaryOp *binary_op(int prec,bool assertion) {
    static const BinaryOp ops[] = {
        {"or",1}, {"and",2}, {"==",3}, {"!=",3}, {"<=",4}, {">=",4}, {"<",4},
        {">",4}, {"+",5}, {"-",5}, {"*",6}, {"%",6}, {"/",6}, {"&&",2}, {"||",1}, {NULL,0}
    };
    if (end() || (assertion && !strncmp(p,"===",3))) return NULL;
    // A vendor property can follow an expression on the same line.
    if (!strncmp(p,"-exact-",7) && p[7+strspn(p+7,"abcdefghijklmnopqrstuvwxyz-")]=='=') return NULL;
    for (int i=0;ops[i].token;++i) {
        char *op=ops[i].token;
        if (ops[i].rank<=prec || !take(op)) continue;
        if (check_only && (eq(op,"and") || eq(op,"or")))
            fail("syntax-legacy-boolean-op: use && or ||");
        return &ops[i];
    }
    return NULL;
}
