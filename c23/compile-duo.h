// Local data and host facts consumed by the original Duo Lab views.
static void duo_resource(void) {
    char *binding=name();need("=");char *id=name();need("(");
    char *target=NULL;
    space();bool probe=!strncmp(p,"\"sa-geometry-",13);
    if(!take(")")){target=string();need(")");}
    need("as");need("shape");
    Type t=type();
    char *value="NULL";
    if(probe && target && eq(id,"exactGeometry"))value=format("duo_geometry(%s)",target);
    if(eq(id,"exactViewport")){viewport_used=true;value="duo_viewport(&model.viewport)";}
    else if(eq(id,"items") || eq(id,"imageRows") || eq(id,"document") || eq(id,"feed") || eq(id,"keyboardRows"))
        value=format("&duo_%s",id);
    else if(!eq(id,"exactGeometry") && !eq(id,"exactNativeChain"))fail("unsupported Duo Lab resource");
    bind(binding,(Expr){t,value},false);
    next();
}

// Name intermediate projections before expanding the inspector components.
// Each computed inset is evaluated once, even when displayed on four edges.
static Expr duo_value(Expr e) {
    if(!duo || in_repeat || e.type==CALLBACK || strlen(e.code)<24)return e;
    if(derives==MAX_LINES)fail("too many local projections");
    char *key=format("d%d",derives);
    derived_values[derives]=(Expr){e.type,key};
    derive[derives++]=format("%s=%s;",key,e.code);
    return (Expr){e.type,key};
}
static void duo_derive(void) {
    char *id=name();need("=");space();
    if(eq(id,"rows") && take("[")){
        int n=0;
        do {if(integer()!=++n)fail("expected consecutive row numbers");}while(take(","));
        need("]"); bind(id,(Expr){NUMBERS,format("%d",n)},false);
    } else if(eq(id,"guest") && take("[")) {
        next();
        char *html="";
        while(indent>2) {
            need("\x60");char *part=literal(96);need("\x60");
            html=format("%s%s\"\\n\"",html,part);
            take(","); next();
        }
        need("].join(\"\\n\")");
        bind(id,(Expr){STRING,html},false);
    } else {
        Expr value=expression(0);
        bind(id,duo_value(value),false);
    }
    next();
}
