// Read the design next to the root contract. Theme expressions are data,
// never C identifiers. Split the light/dark alternatives once at build time.
enum { AXES = 16, VARIANTS = 16, TOKENS = 512, OVERRIDES = 2048 };
typedef struct {
    char *name, *value[VARIANTS], *scheme;
    int count;
} Axis;
typedef struct {
    char *key, *light, *dark;
    int token, axis;
    char *variant;
    bool dial, length, color, checking, checked;
} Paint;
static Axis axes[AXES];
static Paint tokens[TOKENS], overrides[OVERRIDES];
static int axis_count, token_count, override_count;

// Validate only literal outputs of a mode expression. A comparison inside
// the condition can use ordinary strings and computed pins belong to the host.
typedef struct { const char *result, *yes, *no, *condition; } ModeChoice;
static ModeChoice mode_choices[MAX_LINES];
static int mode_count;
static bool reading_mode, checking_choices;
static void check_match_choices(const char *result,const char *yes,const char *no) {
    if (!checking_choices) return;
    if (mode_count==MAX_LINES) fail("too many image choices");
    mode_choices[mode_count++]=(ModeChoice){result,yes,no,NULL};
}
static void check_mode(const char *code) {
    for (int j=mode_count-1; j>=0; --j) {
        ModeChoice *choice=&mode_choices[j];
        if (code!=choice->result) continue;
        check_mode(choice->yes);
        check_mode(choice->no);
        return;
    }
    char pins[CAP];
    if (!decoded_bytes(code,pins) || !pins[strspn(pins," \n\t")]) return;
    unsigned seen=0;
    char *pin=pins;
    while (*pin) {
        pin+=strspn(pin," ,");
        if (!*pin) break;
        char *end=pin+strcspn(pin," ,");
        if (*end) *end++=0;
        char *value=strchr(pin,'=');
        if (!value) fail("forma-mode: expected axis=value in '%s'",pin);
        *value++=0;
        int i=0;
        while (i<axis_count && !eq(axes[i].name,pin)) ++i;
        if (i==axis_count) fail("forma-mode: unknown design axis '%s'",pin);
        if (seen & (1u<<i)) fail("forma-mode: duplicate axis '%s'",pin);
        seen|=1u<<i;
        int k=0;
        while (k<axes[i].count && !eq(axes[i].value[k],value)) ++k;
        if (k==axes[i].count) fail("forma-mode: unknown value '%s' for '%s'",value,pin);
        pin=end;
    }
    if (!seen) fail("forma-mode: expected a design axis");
}
static Expr mode_expression(void) {
    mode_count=0;
    reading_mode=true;
    Expr value=atom();
    reading_mode=false;
    check_mode(as(value,STRING));
    return value;
}

static char *data_string(const char *s, int len) {
    if (len < 1 || len >= CAP) fail("empty or oversized design value");
    char str[4 * CAP + 1];
    for (int i = 0; i < len; ++i)
        sprintf(str + 4 * i, "\\%03o", (unsigned char)s[i]);
    return format("\"%s\"", str);
}

// The nine built-in lengths from kernel/tables/schema.json (scale).
// Only register referenced defaults, after reading every override. Web,
// Linux and Windows use the neutral column, which matches Material here.
static const char *base_length_value(const char *key) {
    static const struct { const char *name, *neutral, *ios, *mac; } rows[]={
        {"space.xs","4","5","6"}, {"space.sm","8","8","8"},
        {"space.md","16","16","10"}, {"space.lg","24","20","20"},
        {"space.xl","32","35","30"}, {"radius.sm","4","5.6","5"},
        {"radius.md","8","17","6"}, {"radius.lg","12","26","10"},
        {"radius.full","9999","9999","9999"}
    };
    for (size_t i=0;i<sizeof rows/sizeof *rows;++i) {
        if (!eq(key,rows[i].name)) continue;
        return target && eq(target,"ios") ? rows[i].ios :
               target && eq(target,"macos") ? rows[i].mac : rows[i].neutral;
    }
    return NULL;
}
static bool base_length(const char *key) {
    const char *px=base_length_value(key);
    if (!px) return false;
    if (token_count==TOKENS) fail("too many design tokens");
    char *value=format("\"%spx\"",px);
    tokens[token_count++]=(Paint){.key=format("%s",key),.light=value,.dark=value,.length=true,.checked=true};
    return true;
}

static void check_length_token(int i);
// Only a standalone design name is a reference. Numeric CSS lengths,
// functions and computed strings are evaluated by their existing readers.
static void check_length_name(const char *code) {
    char text[CAP];
    if (!decoded_bytes(code,text)) return;
    if (*text=='#') fail("forma-kind: expected a length, found a color");
    if (!alpha(*text)) return;
    for (const char *s=text;*s;++s) if (!part(s) && *s!='.') return;
    for (int i=0;i<token_count;++i) if (eq(text,tokens[i].key)) {
        check_length_token(i);
        return;
    }
    if (base_length(text)) return;
    static const char *const keywords[]={
        "auto","none","normal","min-content","max-content","fit-content","stretch",
        "thin","medium","thick","inherit","initial","unset","revert","revert-layer",NULL
    };
    for (int i=0;keywords[i];++i) if (eq(text,keywords[i])) return;
    // Unknown dotted names refer to the design. An ordinary unrecognized
    // word is an invalid length in the Contract itself.
    if (!strchr(text,'.')) fail("lower-attr-value: invalid length '%s'",text);
    fail("forma-unknown-token: no length named '%s'",text);
}
static void check_length_token(int i) {
    Paint *t=&tokens[i];
    if (t->color) fail("forma-kind: '%s' is a color, expected a length",t->key);
    if (t->checking) fail("forma-cycle: cyclic length '%s'",t->key);
    if (t->checked || t->dial) return;
    t->checking=true;
    check_length_name(t->light);
    if (t->light!=t->dark) check_length_name(t->dark);
    for (int j=0;j<override_count;++j) if (overrides[j].token==i) {
        check_length_name(overrides[j].light);
        if (overrides[j].light!=overrides[j].dark) check_length_name(overrides[j].dark);
    }
    t->checking=false;
    t->checked=true;
}
static void check_length_choices(const char *code) {
    for (int j=mode_count-1;j>=0;--j) if (mode_choices[j].result==code) {
        check_length_choices(mode_choices[j].yes);
        check_length_choices(mode_choices[j].no);
        return;
    }
    check_length_name(code);
}
static char *design_name(void) {
    char *key = name();
    while (take("."))
        key = format("%s.%s", key, name());
    return key;
}
static int axis_index(const char *id) {
    for (int i = 0; i < axis_count; ++i)
        if (eq(id, axes[i].name)) return i;
    fail("unknown design axis '%s'", id);
}
static char *variant(int i) {
    char *id = name();
    for (int j = 0; j < axes[i].count; ++j)
        if (eq(axes[i].value[j], id)) return id;
    fail("unknown variant '%s' for axis '%s'", id, axes[i].name);
}
static char *set_mode(void) {
    need("(");
    need("\"");
    int i = axis_index(name());
    need("\"");
    need(",");
    need("\"");
    char *value = variant(i);
    need("\"");
    need(")");
    return format("pending.modes[%d]=\"%s\";", i, value);
}
static void axis_decl(void) {
    if (axis_count == AXES) fail("too many design axes");
    Axis *a = &axes[axis_count];
    a->name = name();
    for (int i = 0; i < axis_count; ++i)
        if (eq(a->name, axes[i].name)) fail("duplicate axis");
    ++axis_count;
    need("=");
    do {
        if (a->count == VARIANTS) fail("too many design variants");
        a->value[a->count++] = name();
    } while (take("|"));
    if (take("under")) {
        need("scheme");
        need("=");
        a->scheme = name();
        if (!eq(a->scheme, "dark") && !eq(a->scheme, "light")) fail("unknown color scheme");
    }
    next();
}
static char *paint_part(char until) {
    space();
    char *s = p;
    int level = 0;
    while (*p && (level || *p != until)) {
        if (!level && (!strncmp(p, "  ", 2) || !strncmp(p, "//", 2))) break;
        if (*p == '(') ++level;
        if (*p == ')' && --level < 0) fail("unbalanced theme expression");
        ++p;
    }
    if (level) fail("unfinished theme expression");
    int n = p - s;
    while (n && s[n - 1] == ' ')
        --n;
    return data_string(s, n);
}
static void paint(Paint *t) {
    if (take("light-dark")) {
        need("(");
        t->light = paint_part(',');
        need(",");
        t->dark = paint_part(')');
        need(")");
    } else
        t->light = t->dark = paint_part(0);
    if (take("scheme")) {
        need("=");
        need("fixed");
    }
}
static void token_decl(int level, const char *component) {
    if (token_count == TOKENS) fail("too many design tokens");
    Paint *t = &tokens[token_count];
    t->key = design_name();
    if (component) {
        t->key = format("%s.%s", component, t->key);
        need(":");
        name(); // The native component consumes the typed parameter.
    } else if (take(":")) {
        if (take("length")) t->length=true;
        else { need("color"); t->color=true; }
    }
    for (int i = 0; i < token_count; ++i)
        if (eq(t->key, tokens[i].key)) fail("duplicate design token");
    need("=");
    paint(t);
    if (component) p += strlen(p); // Remaining fields describe editor controls.
    next();
    while (indent > level) {
        if (override_count == OVERRIDES) fail("too many token overrides");
        Paint *v = &overrides[override_count++];
        need("when");
        v->token = token_count;
        v->axis = axis_index(name());
        need("=");
        v->variant = variant(v->axis);
        need(":");
        paint(v);
        next();
    }
    ++token_count;
}
// Only declared local SVGs can back a design symbol. The Web publisher
// consumes these as image masks, never as executable inline SVG markup.
typedef struct { char *key, *file; } DesignIcon;
static DesignIcon design_icons[TOKENS], image_symbols[TOKENS];
static int design_icons_count, image_symbols_count;
static bool reading_image, changing_images;
static void icon_decl(void) {
    char *key=design_name();
    need("="); need("icon"); need("("); need("sf"); string(); need(","); need("svg");
    char file[CAP];
    if (!decoded_bytes(string(),file)) fail("expected a literal SVG name");
    need(")");
    if (web_target) {
        if (design_icons_count==TOKENS) fail("too many design icons");
        for (int j=0;j<design_icons_count;++j)
            if (eq(design_icons[j].key,key)) fail("duplicate icon '%s'",key);
        const char *segment=file;
        for (const char *c=file;*c;++c) {
            if (*c=='/') {
                if (c==segment || *segment=='.') fail("invalid icon path");
                segment=c+1;
            } else if (!(alpha(*c) || digit(*c) || *c=='-' || *c=='.')) fail("invalid icon path");
        }
        const char *ext=strrchr(segment,'.');
        if (*segment=='.' || !ext || !eq(ext,".svg")) fail("expected a relative SVG path");
        char *relative=format("assets/%s",file);
        static char svg[1<<18];
        int size=read_bundle_file(svg,sizeof svg,relative);
        if (size<5 || strncmp(svg,"<svg",4) || !isspace((unsigned char)svg[4]))
            fail("invalid SVG icon '%s'",relative);
        design_icons[design_icons_count++]=(DesignIcon){key,relative};
    }
    next();
}
static void check_web_symbol(const char *key);
static void image_symbol(const char *code) {
    char value[CAP];
    if (!decoded_bytes(code,value) || strncmp(value,"symbol:",7)) return;
    char *key=value+7;
    // An earlier expression may have mentioned this name in its condition.
    if (web_target && check_only && !reading_image) check_web_symbol(key);
    for (int j=0;j<image_symbols_count;++j) if (eq(image_symbols[j].key,key)) return;
    if (image_symbols_count==TOKENS) fail("too many Web symbols");
    char *file=NULL;
    for (int j=0;j<design_icons_count;++j)
        if (eq(design_icons[j].key,key)) file=design_icons[j].file;
    if (!file && !strncmp(key,"icon.",5)) fail("undeclared design icon '%s'",key);
    // The emitted manifest only contains symbol names and valid relative paths.
    for (char *q=key;*q;++q)
        if (!(alpha(*q) || digit(*q) || *q=='.' || *q=='-' || *q=='/')) fail("invalid symbol name");
    image_symbols[image_symbols_count++]=(DesignIcon){format("%s",key),file};
}

static void read_design(void) {
    const char *root = path, *file = strrchr(path, '/');
    file = file ? file + 1 : path;
    if (!eq(file, "app.contract")) return;
    char *design = format("%.*sapp.forma", (int)(file - path), path);
    FILE *f = fopen(design, "rb");
    if (!f && errno == ENOENT) return;
    if (!f) fail("cannot read %s", design);
    path = design;
    static char file_data[1 << 18];
    size_t n = fread(file_data, 1, sizeof file_data, f);
    if (ferror(f) || n == sizeof file_data || memchr(file_data, 0, n)) fail("invalid design file");
    fclose(f);
    cursor = file_data;
    limit = cursor + n;
    for (char *s = cursor; s < limit; ++s)
        if (*s == '\n' || *s == '\r') *s = *s == '\r' && s[1] == '\n' ? ' ' : 0;
    next();
    need("forma");
    name();
    next();
    while (!indent) {
        if(take("icons")) {
            int level=block(0);
            while (indent==level) icon_decl();
        } else if (take("dials")) {
            int level=block(0);
            while (indent==level) {
                if (token_count==TOKENS)fail("too many dials");
                Paint *v=&tokens[token_count++];
                v->key=design_name();
                need(":");
                bool color=take("color");
                if(!color)need("length");
                v->color=color;
                need("=");
                need("inherit");
                v->dial=true;
                v->light=v->dark=color?"\"AccentColor\"":"\"0px\"";
                next();
            }
        } else if (take("axes")) {
            int level = block(0);
            while (indent == level)
                axis_decl();
        } else if (take("theme")) {
            int level = block(0);
            while (indent == level)
                token_decl(level, NULL);
        } else if (take("component")) {
            char *component = name();
            int level = block(0);
            need("params");
            level = block(level);
            while (indent == level)
                token_decl(level, component);
        } else
            fail("unsupported design section near %.40s", p);
    }
    if (indent != -1) fail("unexpected indentation");
    for (int i=0;i<token_count;++i) if (tokens[i].length) check_length_token(i);
    path = root;
    p = NULL;
    line = 0;
}
static void emit_design(void) {
    if (image_symbols_count) {
        printf("#define EX_IMAGE_SYMBOLS [");
        for (int j=0;j<image_symbols_count;++j) {
            DesignIcon icon=image_symbols[j];
            printf("%s[\"symbol:%s\",\"%s\"]",j ? "," : "",icon.key,icon.file ? icon.file : "");
        }
        puts("]");
        if (changing_images) puts("#define EX_CHANGING_IMAGES 1");
    }
    if (axis_count) {
        printf("#define EX_AXES %d\nstatic const ThemeAxis axes[EX_AXES]={\n", axis_count);
        for (int i = 0; i < axis_count; ++i) {
            Axis a = axes[i];
            int scheme = !a.scheme ? -1 : eq(a.scheme, "dark");
            printf("{\"%s\",\"%s\",%d},\n", a.name, a.value[0], scheme);
        }
        puts("};");
    }
    if (token_count) {
        printf("#define EX_TOKENS %d\nstatic const Token tokens[EX_TOKENS]={\n", token_count);
        for (int i = 0; i < token_count; ++i)
            printf("{\"%s\",%s,%s},\n", tokens[i].key, tokens[i].light, tokens[i].dark);
        puts("};");
    }
    bool dial = false;
    for (int i = 0; i < token_count; ++i) {
        if (!tokens[i].dial) continue;
        if (!dial) puts("#define EX_DIALS 1\nstatic const bool inherited_dial[EX_TOKENS]={");
        dial = true;
        printf("[%d]=true,\n", i);
    }
    if (dial) puts("};");
    if (override_count) {
        printf("#define EX_OVERRIDES %d\nstatic const Override overrides[EX_OVERRIDES]={\n",
               override_count);
        for (int i = 0; i < override_count; ++i) {
            Paint v = overrides[i];
            printf("{%d,%d,\"%s\",%s,%s},\n", v.token, v.axis, v.variant, v.light, v.dark);
        }
        puts("};");
    }
}
