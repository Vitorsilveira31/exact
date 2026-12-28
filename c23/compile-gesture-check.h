// The literal grammar in motion/src/gesture/dsl.rs is independent of the
// host's admission rules. A handler can match any clause on the same node.
static void gesture_require(bool ok,const char *why) {
    if (!ok) fail("lower-gesture-spec: %s",why);
}

static double gesture_number(const char *text) {
    char *end;
    double value=strtod(text,&end);
    gesture_require(end!=text && !*end && !strpbrk(text,"xX") && value>=-DBL_MAX && value<=DBL_MAX,
                    "expected a finite decimal number");
    return value;
}

static unsigned long long gesture_integer(const char *text) {
    char *end;
    errno=0;
    unsigned long long value=strtoull(text,&end,10);
    gesture_require(*text!='-' && !isspace((unsigned char)*text) && end!=text && !*end && !errno,
                    "expected a nonnegative integer");
    return value;
}

typedef struct {
    bool height;
    unsigned count;
    double last;
} GestureDetents;

static void gesture_anchor(GestureDetents *anchors,const char *text) {
    double value=gesture_number(text);
    gesture_require(!anchors->height || (value>=0 && value<=FLT_MAX),"invalid height detent");
    gesture_require(anchors->count<16 && (!anchors->count || value>anchors->last),
                    "expected at most 16 strictly increasing detents");
    anchors->last=value;
    ++anchors->count;
}

typedef struct {
    enum { G_SIMULTANEOUS, G_EXCLUSIVE, G_DEPENDENCY } kind;
    unsigned a,b;
} GestureEdge;

typedef struct {
    // Even the shortest relation requires more than 12 input characters.
    GestureEdge edges[CAP/12];
    unsigned count,clauses;
} GestureGraph;

static void gesture_relation(GestureGraph *g,char *name,char *args) {
    char *second=args ? strchr(args,',') : NULL;
    gesture_require(second!=NULL,"combinator requires two indices");
    *second++=0;
    char *gap=strchr(second,',');
    if (gap) {
        *gap++=0;
        char *value=strchr(gap,'=');
        gesture_require(eq(name,"sequence") && value,"only sequence accepts an optional gap");
        *value++=0;
        gesture_require(eq(style_trim(gap),"gap") && gesture_number(style_trim(value))>0,
                        "expected a positive sequence gap");
    }
    unsigned long long a=gesture_integer(style_trim(args)), b=gesture_integer(style_trim(second));
    gesture_require(a!=b && a<256 && b<256,"expected distinct clause indices within range");
    GestureEdge *edge=&g->edges[g->count++];
    edge->kind=eq(name,"exclusive") ? G_EXCLUSIVE : eq(name,"simultaneous") ? G_SIMULTANEOUS : G_DEPENDENCY;
    // A sequence runs first -> second. A waiter runs after its dependency.
    edge->a=eq(name,"require-failure") ? b : a;
    edge->b=eq(name,"require-failure") ? a : b;
}

static void gesture_graph(const GestureGraph *g) {
    for (unsigned i=0;i<g->count;++i) {
        const GestureEdge *a=&g->edges[i];
        gesture_require(a->a<g->clauses && a->b<g->clauses,"clause index out of bounds");
        if (a->kind==G_DEPENDENCY) continue;
        for (unsigned j=0;j<i;++j) {
            const GestureEdge *b=&g->edges[j];
            if (b->kind==G_DEPENDENCY) continue;
            if (a->a==b->a && a->b==b->b) gesture_require(a->kind==b->kind,"contradictory combinators");
            if (a->a==b->b && a->b==b->a)
                gesture_require(a->kind==G_SIMULTANEOUS && b->kind==G_SIMULTANEOUS,"conflicting combinators");
        }
    }
    // The maximum dependency depth is eight. A cycle also exceeds that
    // bound after at most nine passes, regardless of declaration order.
    unsigned depth[256]={0};
    bool changed;
    do {
        changed=false;
        for (unsigned i=0;i<g->count;++i) {
            const GestureEdge *e=&g->edges[i];
            if (e->kind!=G_DEPENDENCY || depth[e->b]>depth[e->a]) continue;
            depth[e->b]=depth[e->a]+1;
            gesture_require(depth[e->b]<=8,"cyclic or excessively deep gesture dependency");
            changed=true;
        }
    } while (changed);
}

static unsigned gesture_clause(char *name,char *args,GestureGraph *graph) {
    if (eq(name,"simultaneous") || eq(name,"exclusive") || eq(name,"sequence") || eq(name,"require-failure")) {
        gesture_relation(graph,name,args);
        return 0;
    }
    bool swipe=eq(name,"swipe"), drag=eq(name,"height-drag"), sheet=eq(name,"detents");
    bool photo=eq(name,"photo-transform"), tap=eq(name,"tap"), hold=eq(name,"long-press");
    bool pan=eq(name,"pan"), pinch=eq(name,"pinch"), rotate=eq(name,"rotate");
    gesture_require(swipe || drag || sheet || photo || tap || hold || pan || pinch || rotate,
                    "unknown gesture clause");
    ++graph->clauses;
    GestureDetents anchors={.height=drag};
    unsigned directions=1<<EX_SWIPE_RIGHT, i=0;
    double min=photo ? 1 : 0, max=photo ? 4 : 600, resistance=0.2, knee=64;
    unsigned long long taps=1,lo=1,hi=1;
    bool axis=false;
    for (;args;++i) {
        char *key=args;
        args=strchr(key,',');
        if (args) *args++=0;
        char *value=strchr(key,'=');
        if (value) {
            *value++=0;
            value=style_trim(value);
        }
        key=style_trim(key);
        if (!value) {
            if (sheet && !i && (eq(key,"height") || eq(key,"translate"))) anchors.height=eq(key,"height");
            else if (sheet) gesture_anchor(&anchors,key);
            else if (!i && swipe) {
                if (eq(key,"left") || eq(key,"negative")) directions=1<<EX_SWIPE_LEFT;
                else if (eq(key,"both") || eq(key,"either")) directions|=1<<EX_SWIPE_LEFT;
                else gesture_require(eq(key,"right") || eq(key,"positive"),"invalid swipe direction");
            } else if (!i && pan) {
                axis=eq(key,"x") || eq(key,"horizontal") || eq(key,"y") || eq(key,"vertical");
                gesture_require(axis || eq(key,"any"),"invalid pan axis");
            } else fail("lower-gesture-spec: unexpected positional argument in %s",name);
        } else if (eq(key,"scroll")) {
            gesture_require(eq(value,"yield") || eq(value,"block") || eq(value,"simultaneous") ||
                            eq(value,"directional") || eq(value,"handoff"),"invalid scroll policy");
        } else if ((sheet || swipe) && eq(key,"resistance")) resistance=gesture_number(value);
        else if (swipe && eq(key,"knee")) {
            char *percent=strchr(value,'%');
            if (percent && !percent[1]) *percent=0;
            knee=gesture_number(value);
            gesture_require(!percent || (knee>0 && knee<=100),"invalid swipe knee percentage");
        } else if (swipe && eq(key,"haptic")) {
            gesture_require(eq(value,"outward") || eq(value,"both") || eq(value,"none"),"invalid haptic");
        } else if (swipe && eq(key,"cancel-press")) gesture_require(eq(value,"knee"),"expected knee");
        else if ((swipe && eq(key,"commit")) || (photo && (eq(key,"cx") || eq(key,"cy"))))
            gesture_number(value);
        else if ((drag && eq(key,"min")) || (photo && eq(key,"min-scale"))) min=gesture_number(value);
        else if ((drag && eq(key,"max")) || (photo && eq(key,"max-scale"))) max=gesture_number(value);
        else if (drag && eq(key,"detents")) {
            while (*value) {
                char *end=value+strcspn(value," \t\r\n\f\v");
                if (*end) *end++=0;
                gesture_anchor(&anchors,value);
                value=end+strspn(end," \t\r\n\f\v");
            }
        } else if (tap && eq(key,"taps")) taps=gesture_integer(value);
        else if (pan && eq(key,"pointers")) {
            char *range=strstr(value,"..");
            if (range) *range=0;
            lo=gesture_integer(value);
            hi=range ? gesture_integer(range+2) : lo;
        } else if ((pan && eq(key,"cross-slop")) || (tap && eq(key,"max-duration"))) {
            gesture_require(gesture_number(value)>0 && (!pan || axis),"expected a positive bound and axis");
        } else if (((tap || pan || hold) && eq(key,"slop")) || (tap && eq(key,"gap")) ||
                   (hold && eq(key,"duration")) || (rotate && eq(key,"min-deg")) ||
                   (pinch && eq(key,"min-delta"))) {
            gesture_require(gesture_number(value)>=0,"expected a nonnegative gesture parameter");
        } else fail("lower-gesture-spec: unknown %s parameter '%s'",name,key);
    }
    gesture_require(resistance>=0.001 && resistance<=1 && knee>=0,"invalid resistance or knee");
    gesture_require(min<=max && (photo ? min>0 : min>=0 && max<=FLT_MAX),"invalid gesture bounds");
    gesture_require(taps>=1 && taps<=255 && lo>=1 && hi>=lo && hi<=16,"invalid tap or pointer count");
    if (sheet || drag) {
        gesture_require(anchors.count,"expected at least one detent");
        return 1u<<(anchors.height ? EX_HEIGHT_RELEASE : EX_DETENT_RELEASE);
    }
    if (swipe) return directions;
    if (photo) return 1u<<EX_TRANSFORM_RELEASE;
    if (tap && taps>=2) return 1u<<EX_DOUBLE_CLICK;
    if (hold) return 1u<<EX_LONG_PRESS;
    if (pan) return 1u<<EX_PAN_RELEASE;
    return 0;
}

static void check_gesture_spec(const Node *n) {
    char spec[CAP];
    if (!decoded_bytes(style_value(n,"gesture"),spec)) {
        if (n->tap_event) fail("lower-gesture-handler: dblclick with a TapEvent needs a literal tap gesture");
        return;
    }
    unsigned supported=0;
    GestureGraph graph={0};
    for (char *at=spec;at;) {
        char *name=at, *args=NULL;
        at+=strcspn(at,"(,;");
        if (*at=='(') {
            *at++=0;
            args=at;
            at=strchr(args,')');
            gesture_require(at!=NULL,"unclosed gesture arguments");
            *at++=0;
            args=style_trim(args);
            if (!*args) args=NULL;
            while (isspace((unsigned char)*at)) ++at;
            gesture_require(!*at || *at==',' || *at==';',"expected a clause separator");
        }
        if (*at) *at++=0;
        else at=NULL;
        supported|=gesture_clause(style_trim(name),args,&graph);
    }
    gesture_require(graph.clauses && graph.clauses<=256,"expected 1 to 256 gesture clauses");
    if (graph.count) gesture_graph(&graph);
    if (n->mask&EX_PAN) {
        if (supported&(1u<<EX_DETENT_RELEASE))
            fail("lower-gesture-handler: pan cannot be combined with translate detents");
        supported|=1u<<EX_PAN_RELEASE;
    }
    if (n->release_mask&(1u<<EX_TRANSFORM_GEOMETRY)) supported|=1u<<EX_TRANSFORM_RELEASE;
    for (int k=EX_SWIPE_LEFT;k<=EX_DETENT_RELEASE;++k)
        if (n->release_mask & ~supported & (1u<<k))
            fail("lower-gesture-handler: handler does not match the gesture declaration");
}
