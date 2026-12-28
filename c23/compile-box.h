// LLP 1261.001. Only authored physical edges conflict. Remember zero
// declarations and edges from either class branch, independently of
// computed geometry and any defaults supplied by the host.
static const char *physical_edges[][5]={
    {"padding","padding-top","padding-bottom","padding-left","padding-right"},
    {"margin","margin-top","margin-bottom","margin-left","margin-right"},
    {"inset","top","bottom","left","right"}
};
static void remember_edge(Node *n,const char *key) {
    if (!web_target && !native_model_target) return;
    int family=*key=='p' ? 0 : *key=='m' ? 1 : 2;
    for (int i=0;i<5;++i)
        if (eq(key,physical_edges[family][i])) n->box_edges|=1u<<(5*family+i);
}
static const char *box_axis(const char *key) {
    if (!web_target && !native_model_target) return NULL;
    if (eq(key,"inset-inline-start") || eq(key,"inset-inline-end")) return key+6;
    const char *axis=!strncmp(key,"padding-",8) ? key+8 : !strncmp(key,"margin-",7) ? key+7 : NULL;
    if (axis && (eq(axis,"inline") || eq(axis,"inline-start") || eq(axis,"inline-end") || eq(axis,"block")))
        return axis;
    return NULL;
}
static void check_box_edges(const Node *n) {
    if (!n->box_edges) return;
    for (int j=0;j<n->style_count;++j) {
        const char *key=n->styles[j].key,*axis=box_axis(key);
        if (!axis) continue;
        int family=*key=='p' ? 0 : *key=='m' ? 1 : 2;
        for (int i=0;i<5;++i) {
            if (i && (i<3)!=eq(axis,"block")) continue;
            if (n->box_edges & (1u<<(5*family+i)))
                fail("lower-attr-value: `%s` and `%s` can set the same edge",key,physical_edges[family][i]);
        }
    }
}
// CSS whitespace separates values only outside functions. A computed
// condition can itself contain strings, so inspect just the result arms.
static void check_box_value(const char *key,const char *axis,const char *code) {
    for (int j=mode_count-1;j>=0;--j) {
        ModeChoice *choice=&mode_choices[j];
        if (choice->result!=code) continue;
        check_box_value(key,axis,choice->yes);
        check_box_value(key,axis,choice->no);
        return;
    }
    char css[CAP];
    if (!decoded_bytes(code,css)) return;
    char *at=css,*words[2];
    int count=0;
    while (*at) {
        if (isspace((unsigned char)*at)) { ++at; continue; }
        if (count && eq(axis,"block")) fail("lower-css-shorthand: `%s` takes one value",key);
        if (count==2 || (count && !eq(axis,"inline"))) fail("lower-attr-value: too many values for `%s`",key);
        words[count++]=at;
        int depth=0;
        while (*at && (depth || !isspace((unsigned char)*at))) {
            if (*at=='(') ++depth;
            if (*at==')' && --depth<0) fail("lower-attr-value: unmatched ')' in `%s`",key);
            ++at;
        }
        if (depth) fail("lower-attr-value: unclosed function in `%s`",key);
        if (*at) *at++=0;
    }
    for (int i=0;i<count;++i) {
        char *end;
        double number=strtod(words[i],&end);
        bool token=false;
        for (int t=0;t<token_count;++t) if (eq(words[i],tokens[t].key)) token=true;
        if (token) continue;
        for (char *c=words[i];*c;++c) *c=(char)tolower((unsigned char)*c);
        if (*key=='p' && (number<0 || eq(words[i],"auto")))
            fail("lower-attr-value: `%s` expects a nonnegative length",key);
        if (count==1 && number && !*end) fail("lower-attr-value: write a number without quotes for `%s`",key);
        if (end==words[i] && !strchr(end,'(') && !eq(end,"auto") && !eq(end,"unset") && !eq(end,"-exact-hairline"))
            fail("lower-attr-value: invalid length for `%s`",key);
    }
}
