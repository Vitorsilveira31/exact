// Bind recognizer outputs to the typed actions declared by the component.
// The host supplies logical units and the gesture's final velocity.
static bool release_attr(Node *n, char *key) {
    static const char *names[]={"","swipeleft","swiperight","transformrelease","dblclick",
                                "longpress","panrelease","heightrelease","detentrelease","transformgeometry","pancancel"};
    if (eq(key,"reorderdrop")) {
        if (!n->list_rows || n->drop) fail("expected a list reorder action");
        need("=");
        Action *a=find_action(name());
        if (!a || a->count<2 || a->count>3 || a->types[0]!=STRING || a->types[1]!=(STRING|OPTIONAL) ||
            (a->count==3 && (!reorder_type || a->types[2]!=reorder_type)))
            fail("expected (string,string?,ReorderEvent?) reorder handler");
        n->drop=format("act%td(item,before%s);",a-actions,a->count==3?",event":"");
        return true;
    }
    for (int k=1;k<=EX_PAN_CANCEL;++k) {
        if (!eq(names[k],key)) continue;
        need("=");
        if (n->release_mask&(1<<k)) fail("duplicate %s",key);
        char *call;
        if (k==EX_TRANSFORM_RELEASE || (k>=EX_PAN_RELEASE && k<=EX_TRANSFORM_GEOMETRY)) {
            Action *a=find_action(name());
            int argc=k==EX_TRANSFORM_RELEASE ? 6 : k==EX_TRANSFORM_GEOMETRY ? 4 : 2;
            if (!a || a->count!=argc) fail("wrong parameter count for %s",key);
            for(int j=0;j<argc;++j)if (a->types[j]!=NUMBER) fail("expected numeric gesture arguments");
            char *args=argc==6 ? "x,y,scale,vx,vy,vs" : argc==4 ? "x,y,vx,vy" : k==EX_PAN_RELEASE ? "vx,vy" : "y,vy";
            call=format("act%td(%s);",a-actions,args);
        } else call=handler(PRESS);
        n->release=format("%scase %d:%sreturn 1;",n->release ? n->release : "",k,call);
        n->release_mask|=1<<k;
        return true;
    }
    return false;
}
static void emit_releases(void) {
    bool release=false,drop=false;
    for (int i=0;i<count;++i) {
        if(nodes[i].release) release=true;
        if(nodes[i].drop) drop=true;
    }
    if (release) {
        puts("#define EX_RELEASES 1\nstatic int released(int i,int kind,double x,double y,double scale,"
             "double vx,double vy,double vs){(void)x;(void)y;(void)scale;(void)vx;(void)vy;(void)vs;switch(i){");
        for (int i=0;i<count;++i)
            if(nodes[i].release)printf("case %d:switch(kind){%s}break;\n",i,nodes[i].release);
        puts("}return 0;}");
    }
    if (drop) {
        puts("#define EX_REORDER 1\nstatic int reorder(int i,const char *item,const Json *before,"
             "const Json *event){(void)event;switch(i){");
        for (int i=0;i<count;++i) if(nodes[i].drop) printf("case %d:%sreturn 1;\n",i,nodes[i].drop);
        puts("}return 0;}");
    }
}
