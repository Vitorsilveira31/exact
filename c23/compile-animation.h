// Each keyframe property has its own row. Preserve source order, including
// multiple properties at a stop and duplicate values under different names.
typedef struct {
    char *name, *key, *value;
    int percent;
} FrameDecl;
static FrameDecl frames[1024];
static int frame_count;
// LLP 1055 D5. A style can name keyframes declared after the component.
// Resolve the distinct names once, after reading the whole document.
typedef struct {
    const char *name, *file;
    int line;
} AnimationRef;
static AnimationRef animations[1024];
static int animation_count;
static void reference_animation(const char *id) {
    for (int i=0;i<animation_count;++i)
        if (eq(animations[i].name,id)) return;
    if (animation_count==1024) fail("too many animation names");
    animations[animation_count++]=(AnimationRef){format("%s",id),path,line};
}

// Return the unit following a CSS decimal. strtod also accepts nan, hex,
// and trailing decimal points, none of which is a Contract opacity.
static const char *animation_number(const char *s) {
    const char *start=s;
    if (*s=='+' || *s=='-') ++s;
    if (!digit(*s) && !(*s=='.' && digit(s[1]))) return NULL;
    while (digit(*s)) ++s;
    if (*s=='.' && digit(s[1])) {
        ++s;
        while (digit(*s)) ++s;
    }
    if (*s=='e' || *s=='E') {
        ++s;
        if (*s=='+' || *s=='-') ++s;
        if (!digit(*s)) return NULL;
        while (digit(*s)) ++s;
    }
    double n=strtod(start,NULL);
    return n>=-DBL_MAX && n<=DBL_MAX ? s : NULL;
}

// The animation shorthand assigns each keyword to its longhand first.
// Only the remaining name is case sensitive. Commas and spaces inside
// easing functions belong to that function, not to the animation list.
static void animation_list(const char *text,bool exiting) {
    char css[CAP];
    strcpy(css,text);
    char *at=css;
    int count=0;
    while (*at) {
        char *id=NULL;
        bool eased=false, counted=false, directed=false, filled=false, stated=false, endless=false;
        int times=0;
        while (*at) {
            if (isspace((unsigned char)*at)) { ++at; continue; }
            if (*at==',') { ++at; break; }
            char *part=at, word[CAP];
            int depth=0;
            while (*at && (depth || (*at!=',' && !isspace((unsigned char)*at)))) {
                if (*at=='(') ++depth;
                if (*at==')' && --depth<0) fail("lower-attr-value: unmatched animation parenthesis");
                ++at;
            }
            if (depth) fail("lower-attr-value: unfinished animation function");
            char end=*at;
            *at=0;
            size_t n=strlen(part);
            for (size_t i=0;i<=n;++i) word[i]=(char)tolower((unsigned char)part[i]);
            const char *unit=animation_number(word);
            if (unit && (eq(unit,"s") || eq(unit,"ms"))) {
                if (++times>2) fail("lower-attr-value: too many animation times");
            } else if (!eased && (eq(word,"ease") || eq(word,"ease-in") || eq(word,"ease-out") ||
                       eq(word,"ease-in-out") || eq(word,"linear") || eq(word,"step-start") ||
                       eq(word,"step-end") || !strncmp(word,"steps(",6) ||
                       !strncmp(word,"linear(",7) || !strncmp(word,"cubic-bezier(",13))) {
                if (check_only && eq(target,"android") &&
                    (eq(word,"step-start") || eq(word,"step-end") || !strncmp(word,"steps(",6)))
                    fail("value.style.%s: Android does not admit step easing",exiting ? "exit_animation" : "animation");
                eased=true;
            } else if (!counted && ((unit && !*unit) || eq(word,"infinite"))) {
                counted=true;
                endless|=eq(word,"infinite");
            } else if (!directed && (eq(word,"normal") || eq(word,"reverse") ||
                       eq(word,"alternate") || eq(word,"alternate-reverse"))) {
                directed=true;
            } else if (!filled && (eq(word,"none") || eq(word,"both") ||
                       eq(word,"backwards") || eq(word,"forwards"))) {
                filled=true;
            } else if (!stated && (eq(word,"running") || eq(word,"paused"))) {
                stated=true;
                endless|=eq(word,"paused");
            } else {
                if (id) fail("lower-attr-value: more than one animation name");
                if (n>=2 && (*part=='\'' || *part=='"') && part[n-1]==*part) {
                    part[n-1]=0;
                    ++part;
                }
                id=eq(word,"none") ? "none" : part;
            }
            if (end) ++at;
            if (end==',') break;
        }
        if (id && !eq(id,"none")) {
            if (++count>8) fail("lower-attr-value: too many animations");
            if (exiting && endless) fail("lower-exit-endless: an exit animation must finish");
            reference_animation(id);
        }
    }
}
static void check_animation(const char *text) { animation_list(text,false); }
static void check_exit_animation(const char *text) { animation_list(text,true); }
static void check_choice_literals(const char *,void (*)(const char *));
static char *animation_expression(bool exiting) {
    mode_count=0;
    checking_choices=reading_mode=true;
    char *value=as(atom(),STRING);
    checking_choices=reading_mode=false;
    check_choice_literals(value,exiting ? check_exit_animation : check_animation);
    return value;
}

static bool frame_property(const char *key) {
    static const char *const allowed[]={
        "opacity","translate","scale","rotate","transform","stroke-dashoffset",
        "r","cx","cy","x","y","rx","ry","color","background-color","border-color",
        "border-top-color","border-right-color","border-bottom-color","border-left-color",
        "-exact-tint-color","box-shadow","fill","stroke","font-weight","font-stretch",
        "font-variation-settings","animation-timing-function",NULL
    };
    for (int i=0;allowed[i];++i) if (eq(allowed[i],key)) return true;
    return false;
}
static void keyframes_decl(void) {
    char *id = name();
    for (int i = 0; i < frame_count; ++i)
        if (eq(frames[i].name, id)) fail("duplicate keyframe name '%s'", id);
    int level = block(0);
    while (indent == level) {
        int stop;
        if (take("from"))
            stop = 0;
        else if (take("to"))
            stop = 100;
        else {
            stop = integer();
            if (stop > 100) fail("invalid animation stop");
            need("%");
        }
        if (end()) fail("empty animation stop");
        while (!end()) {
            if (frame_count == 1024) fail("too many animation properties");
            char *key = take("-") ? format("-%s",name()) : name();
            if (!frame_property(key)) fail("lower-keyframe-property: cannot animate '%s'",key);
            need("=");
            space();
            char *value;
            if (*p == '"')
                value = string();
            else {
                space();
                char *s = p;
                take("-");
                integer();
                if (take(".")) integer();
                value = data_string(s, p - s);
            }
            if (eq(key,"opacity")) {
                char text[CAP];
                if (!decoded_bytes(value,text)) fail("lower-keyframes: invalid opacity");
                const char *s=text;
                while (isspace((unsigned char)*s)) ++s;
                const char *unit=animation_number(s);
                if (!unit) fail("lower-keyframes: invalid opacity");
                if (*unit=='%') ++unit;
                while (isspace((unsigned char)*unit)) ++unit;
                if (*unit) fail("lower-keyframes: invalid opacity");
            }
            frames[frame_count++] = (FrameDecl){id, key, value, stop};
        }
        next();
    }
}
static void emit_frames(void) {
    for (int i=0;i<animation_count;++i) {
        int j=0;
        while (j<frame_count && !eq(frames[j].name,animations[i].name)) ++j;
        if (j==frame_count) {
            path=animations[i].file;
            line=animations[i].line;
            fail("lower-animation-name: no keyframes named '%s'",animations[i].name);
        }
    }
    if (!frame_count) return;
    printf("#define EX_FRAMES %d\nstatic const Frame frames[EX_FRAMES]={\n", frame_count);
    for (int i = 0; i < frame_count; ++i) {
        FrameDecl f = frames[i];
        printf("{\"%s\",\"%s\",%s,%d},\n", f.name, f.key, f.value, f.percent);
    }
    puts("};");
}
