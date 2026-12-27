// Window-space coordinates are converted to logical offsets by each host.
static bool gestures;
static bool pointer_attr(Node *n, const char *key) {
    if (eq(key, "pan")) {
        if (n->mask & EX_PAN) fail("duplicate pan");
        need("=");
        Action *a = find_action(name());
        if (!a || (a->count != 2 && a->count != 3) || a->types[0] != NUMBER ||
            a->types[1] != NUMBER || (a->count==3 && a->types[2] != NUMBER))
            fail("expected pan(dx,dy) or pan(which,dx,dy)");
        char *prefix = "";
        if (a->count==3) {
            need("(");
            prefix = format("%s,",as(expression(0), NUMBER));
            need(")");
        }
        n->gesture = format("%scase %d:act%td(%se->offsetX,e->offsetY);return 1;",
                            n->gesture ? n->gesture : "", EX_PAN, a - actions, prefix);
        n->mask |= EX_PAN;
        gestures = true;
        return true;
    }
    int bit = eq(key, "pointerdown")     ? EX_DOWN
              : eq(key, "pointermove")   ? EX_MOVE
              : eq(key, "pointerup")     ? EX_UP
              : eq(key, "pointercancel") ? EX_CANCEL
              : eq(key, "key")           ? EX_KEY
                                         : 0;
    if (!bit) return false;
    if (n->mask & bit) fail("duplicate event '%s'", key);
    need("=");
    if (web_target && bit!=EX_KEY) {
        int j=0;
        while ((1<<j)!=bit) ++j;
        n->pointer[j]=handler(POINTER_INPUT);
        n->mask|=bit;
        pointer_events=presentation=true;
        return true;
    }
    char *id = name();
    Action *a = find_action(id);
    bool keyboard = bit == EX_KEY;
    if (!a || (keyboard ? a->count != 2 || a->types[0] != STRING || a->types[1] != KEYBOARD
                        : a->count != 1 || a->types[0] != POINTER))
        fail("incorrect handler for %s", key);
    n->gesture = format("%scase %d:act%td(%se);return 1;", n->gesture ? n->gesture : "", bit,
                        a - actions, keyboard ? "key," : "");
    n->mask |= bit;
    gestures = true;
    return true;
}
static void emit_gestures(void) {
    if (!gestures) return;
    puts(
        "#define EX_GESTURES 1\nstatic int gesture(int i,int kind,const char *key,const DeviceEvent *e){"
        "(void)key;switch(i){");
    for (int i = 0; i < count; ++i)
        if (nodes[i].gesture) printf("case %d:switch(kind){%s}break;\n", i, nodes[i].gesture);
    puts("}return 0;}");
}
