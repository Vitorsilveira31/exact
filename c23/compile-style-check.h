// Check only the literal results of an authored style. In particular,
// strings compared by the condition of a ternary are not style values.
static char *style_trim(char *s) {
    while (isspace((unsigned char)*s)) ++s;
    char *end=s+strlen(s);
    while (end>s && isspace((unsigned char)end[-1])) *--end=0;
    return s;
}

static void style_lower(char *s) {
    for (;*s;++s) *s=(char)tolower((unsigned char)*s);
}

// LLP 1121 D3. A duration or easing in a motion shorthand needs a
// dotted name so it cannot also be a CSS keyword or keyframes name.
static void check_motion_token(const Paint *t) {
    char bytes[CAP];
    if (strchr(t->key,'.') || !decoded_bytes(t->light,bytes)) return;
    char *text=style_trim(bytes);
    style_lower(text);
    const char *unit=animation_number(text);
    if ((unit && (eq(unit,"ms") || eq(unit,"s"))) || eq(text,"linear") ||
        eq(text,"ease") || eq(text,"ease-in") || eq(text,"ease-out") ||
        eq(text,"ease-in-out") || eq(text,"step-start") || eq(text,"step-end") ||
        !strncmp(text,"linear(",7) || !strncmp(text,"cubic-bezier(",13) ||
        !strncmp(text,"steps(",6) || !strncmp(text,"-exact-spring(",14))
        fail("forma-motion-name: duration or easing '%s' needs a dotted name",t->key);
}

// forma/src/typeface.rs and plan/src/family_name.rs. A quoted generic
// is a family name, and a quoted comma is part of the name.
static bool family_first(char c) { return alpha(c) || (unsigned char)c>=128; }
static void check_family_member(char *name) {
    name=style_trim(name);
    if (!*name || strpbrk(name,";{}")) fail("lower-font-family-list: invalid family");
    if (*name=='\'' || *name=='"') {
        char quote=*name++;
        char *end=strchr(name,quote);
        if (!end || end[1] || end==name || *name=='"' || end[-1]=='"')
            fail("lower-font-family-list: invalid quoted family");
        return;
    }
    style_lower(name);
    if (eq(name,"cursive") || eq(name,"fantasy") || eq(name,"math") ||
        eq(name,"emoji") || eq(name,"fangsong"))
        fail("lower-font-family-generic: unsupported generic family '%s'",name);
    if (eq(name,"inherit") || eq(name,"initial") || eq(name,"unset") ||
        eq(name,"revert") || eq(name,"revert-layer"))
        fail("lower-font-family-wide: CSS-wide keyword in family list");
    if (eq(name,"default")) fail("lower-font-family-list: reserved name");
    for (char *s=name;*s;) {
        char *first=s;
        if (!family_first(*s) && !(*s=='-' && (s[1]=='-' || family_first(s[1]))))
            fail("lower-font-family-list: expected a CSS identifier");
        while (family_first(*s) || digit(*s) || *s=='-') ++s;
        if (!*s) break;
        if (!isspace((unsigned char)*s)) fail("lower-font-family-list: quote this family name");
        *s++=0;
        if (first==name && (eq(first,"serif") || eq(first,"sans-serif") || eq(first,"cursive") ||
            eq(first,"fantasy") || eq(first,"monospace") || eq(first,"system-ui") || eq(first,"math")))
            fail("lower-font-family-list: quote a family starting with a generic");
        while (isspace((unsigned char)*s)) ++s;
    }
}

static void check_family(char *text) {
    if (eq(text,"inherit")) return;
    char quote=0, *member=text;
    int count=0;
    for (char *s=text;;++s) {
        if (*s=='\\') fail("lower-font-family-list: CSS escapes are unsupported");
        if (!*s || (!quote && *s==',')) {
            if (quote || ++count>64) fail("lower-font-family-list: unbalanced quote or too many families");
            bool last=!*s;
            *s=0;
            check_family_member(member);
            if (last) return;
            member=s+1;
        } else if (quote) {
            if (*s==quote) quote=0;
        } else if (*s=='\'' || *s=='"') quote=*s;
    }
}

// kernel/style/src/svg/transform.rs. Only keywords can swap axes.
static void check_transform_origin(char *text) {
    enum { X, Y, CENTER, LENGTH } axis[3];
    int count=0;
    style_lower(text);
    for (char *s=text;*s;) {
        if (count==3) fail("lower-attr-value: too many transform-origin values");
        char *word=s;
        while (*s && !isspace((unsigned char)*s)) ++s;
        if (*s) *s++=0;
        while (isspace((unsigned char)*s)) ++s;
        const char *unit=animation_number(word);
        if (unit && (!*unit || eq(unit,"%") || eq(unit,"px") || eq(unit,"in") || eq(unit,"cm") ||
                     eq(unit,"mm") || eq(unit,"q") || eq(unit,"pc") || eq(unit,"pt"))) {
            if (count==2 && (*unit=='%' || strtod(word,NULL)!=0))
                fail("lower-attr-value: transform-origin depth must be zero");
            axis[count++]=LENGTH;
        } else if (eq(word,"left") || eq(word,"right")) axis[count++]=X;
        else if (eq(word,"top") || eq(word,"bottom")) axis[count++]=Y;
        else if (eq(word,"center")) axis[count++]=CENTER;
        else fail("lower-attr-value: invalid transform-origin value");
    }
    if (!count || (count==3 && axis[2]!=LENGTH))
        fail("lower-attr-value: expected origin and optional zero depth");
    if (count>=2 && (axis[0]==Y || axis[1]==X) &&
        (axis[0]==LENGTH || axis[1]==LENGTH || axis[0]==X || axis[1]==Y))
        fail("lower-attr-value: invalid transform-origin axes");
}

// IntersectionObserver takes one to four absolute pixel or percentage
// offsets. An expanded prop may supply the literal.
static void check_intersection_margin(const char *code) {
    char bytes[CAP];
    if (!decoded_bytes(code,bytes)) fail("lower-intersect-margin: expected a literal margin");
    style_lower(bytes);
    int count=0;
    for (const char *s=style_trim(bytes);*s;) {
        const char *unit=animation_number(s);
        if (++count>4 || !unit || (*unit!='%' && strncmp(unit,"px",2)))
            fail("lower-intersect-margin: expected one to four px or %% margins");
        s=unit+(*unit=='%'?1:2);
        if (*s && !isspace((unsigned char)*s)) fail("lower-intersect-margin: invalid unit");
        while (isspace((unsigned char)*s)) ++s;
    }
    if (!count) fail("lower-intersect-margin: empty margin");
}

static void check_style_token(const char *key,char *text) {
    bool variable=!strncmp(text,"var(",4);
    if (variable) {
        text=style_trim(text+4);
        if (strncmp(text,"--",2)) fail("forma-unknown-token: expected a custom property");
        text+=2;
        text[strcspn(text,",) \t\r\n")]=0;
        if (!strncmp(text,"exact-safe-area-inset-",22)) return;
    }
    for (int i=0;i<token_count;++i) {
        const Paint *token=&tokens[i];
        if (!eq(token->key,text)) continue;
        if (token->length || (token->dial && !token->color) || (token->color && eq(key,"opacity")))
            fail("forma-kind: token '%s' has the wrong kind for '%s'",text,key);
        return;
    }
    if (variable) fail("forma-unknown-token: no design token named '%s'",text);
    if (base_length_value(text)) fail("forma-kind: '%s' does not take a length",key);
}

static void check_style_result(const char *key,const char *code) {
    if (!code) return;
    for (int i=mode_count-1;i>=0;--i) {
        const ModeChoice *choice=&mode_choices[i];
        if (choice->result!=code) continue;
        check_style_result(key,choice->yes);
        check_style_result(key,choice->no);
        return;
    }
    char bytes[CAP];
    if (!decoded_bytes(code,bytes)) {
        // The compiler writes the bytes of string fragments as octal.
        // A platform colour cannot be assembled by concatenation.
        if (strchr(code,'\\')) {
            const char prefix[]="-exact-platform-color(";
            char marker[4*(sizeof prefix-1)+1];
            for (size_t i=0;i<sizeof prefix-1;++i)
                sprintf(marker+4*i,"\\%03o",(unsigned char)prefix[i]);
            if (strstr(code,marker)) fail("lower-platform-color-literal: write a complete literal");
        }
        return;
    }
    char *text=style_trim(bytes);
    if (eq(key,"font-family")) check_family(text);
    else if (eq(key,"transform-origin")) check_transform_origin(text);
    else if (eq(key,"user-select")) {
        if (eq(text,"contain")) fail("lower-css-user-select: contain is unsupported");
        if (!eq(text,"auto") && !eq(text,"none") && !eq(text,"text") && !eq(text,"all"))
            fail("lower-attr-value: invalid user-select");
    } else check_style_token(key,text);
}

// A hatch affects which native view gets built. Its spelling must be
// available before any component arguments or application state are read.
static Expr hatch_literal(void) {
    space();
    if (*p!='"') fail("lower-hatch-value: expected a literal hatch name");
    char *code=string(), word[CAP];
    if (!decoded_bytes(code,word)) fail("lower-hatch-value: invalid hatch");
    bool first=true;
    for (const char *s=word;*s;++s) {
        if (*s>='a' && *s<='z') first=false;
        else if (!first && *s=='-') first=true;
        else if (first || !digit(*s)) fail("lower-hatch-word: invalid hatch name");
    }
    if (first) fail("lower-hatch-word: empty hatch word");
    return (Expr){STRING,code};
}

static Expr style_atom(Node *n,const char *key) {
    if (eq(key,"hatch")) return hatch_literal();
    bool color=eq(key,"color") || eq(key,"background-color") || eq(key,"border-color") ||
               eq(key,"-exact-tint-color") || eq(key,"accent-color") || eq(key,"fill") ||
               eq(key,"stroke") || eq(key,"border-top-color") || eq(key,"border-left-color") ||
               eq(key,"border-bottom-color") || eq(key,"border-right-color");
    bool check=eq(key,"user-select") || eq(key,"transform-origin") || eq(key,"font-family") ||
               eq(key,"opacity") || color;
    if (check) {
        mode_count=0;
        checking_choices=reading_mode=true;
    }
    space();
    bool template=*p=='`';
    Expr value=n->kind==EX_BUTTON && paint_key(key) ? look_expression(&n->paint_reads,false) : atom();
    if (eq(key,"intersect-margin")) check_intersection_margin(value.code);
    if (check) {
        checking_choices=reading_mode=false;
        // Members have their literal names in the expression. User
        // strings are octal escaped, so matching text is not a read.
        if (color && mode_count) {
            const ModeChoice *c=&mode_choices[mode_count-1];
            if (c->result==value.code && c->condition && strstr(c->condition,"\"prefersColorScheme\""))
                fail("lower-scheme-color: use light-dark() to follow the colour scheme");
        }
        char text[CAP];
        if (template && decoded_bytes(value.code,text) && strstr(text,"-exact-platform-color("))
            fail("lower-platform-color-literal: write a complete literal");
        check_style_result(key,value.code);
    }
    return value;
}

// Unlike a CSS declaration, a styleable prop has no reset-to-default
// value. A value on the node itself overrides every class arm.
static void check_class_props(const Node *node,const Node *yes,const Node *no) {
    static const char *const props[]={"backgroundMaterial","glassGroup","buttonStyle",NULL};
    for (int i=0;props[i];++i) {
        const char *key=props[i];
        if (style_value(node,key) || (eq(key,"buttonStyle") && node->button_style)) continue;
        if (!!style_value(yes,key)!=!!style_value(no,key))
            fail("lower-style-prop: set '%s' on every class arm or on the node",key);
    }
}
