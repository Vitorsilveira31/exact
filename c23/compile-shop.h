// The store only names a fictitious endpoint. Bind its declared projections
// to the original example responses bundled at compile time.
static void shop_declarations(void) {
    while(indent>0 && strncmp(p,"provide:",8))skip_line();
    bind("home",(Expr){shop_type("Home"),"shop_home"},false);
    bind("coll",(Expr){shop_type("CollectionPage"),"shop_collection"},false);
    bind("found",(Expr){shop_type("SearchPage"),"shop_search"},false);
    const char *off[]={"homeFailed","collBusy","collSameRowCount","collTailFailed","collFailed",
        "searchBusy","searchEmptyPage","searchTailFailed","searchFailed","cartBusy",NULL};
    for(int i=0;off[i];++i)bind((char *)off[i],(Expr){BOOL,"0"},false);
    bind("collReady",(Expr){BOOL,"1"},false);
    bind("searchReady",(Expr){BOOL,"(shop_search!=NULL)"},false);
}
static bool shop_handler(const char *id,int level) {
    if(eq(id,"add") || eq(id,"setQuantity")) {
        emit(eq(id,"add")?"shop_add(a0);":"shop_quantity(a0,a1);");
        emit("nav_apply(route_table,&pending.nav,pending.tabs,NAV_SELECT,\"cart\");");
    } else if(eq(id,"moreCollection"))emit("shop_next(0);");
    else if(eq(id,"moreSearch"))emit("shop_next(1);");
    else if (eq(id, "enterCode")) {
        if (!item_normalizer) fail("missing item-code import");
        block(level);
        need("send");
        need("itemCode");
        need("=");
        need(item_normalizer);
        need("(");
        need("value");
        need("=");
        char *value = as(expression(0), STRING);
        need(")");
        emit(format("shop_normalize(pending.%s,%s);", lookup("query")->value.code + 6, value));
        next();
        return true;
    }
    else if(eq(id,"choose"))emit("shop_choose(a0,a1);");
    else if(eq(id,"addSelected")) {
        Binding *add=lookup("add");
        if(!add)fail("missing add action");
        ActionCall call=callback_call(add->value);
        if(call.count+1!=call.action->count || call.action->types[call.count]!=STRING)
            fail("expected an add action taking a string");
        emit(format("if(shop_selected)act%td(%s%sjson_text(json_member(shop_selected,\"id\")));",
                    call.action-actions,call.args,call.count?",":""));
    } else if(!eq(id,"retryHome") && !eq(id,"retryProduct") && !eq(id,"retryCollection") &&
        !eq(id,"retrySearch") && !eq(id,"applyItemCode") && !eq(id,"replaceCart") &&
        !eq(id,"afterCreate") && !eq(id,"afterAdd") && !eq(id,"afterUpdate") && !eq(id,"paged"))return false;
    block(level);
    while(indent>level)skip_line();
    return true;
}
static void emit_shop(void) {
    puts("static const char *const shop_data[]={");
    const char *sets[]={"home","collection-1","collection-2","collection-3","collection-4",
        "product-breakwater","product-hearthline","product-missing",NULL};
    const char *dir=strrchr(path,'/');
    for(int i=0;sets[i];++i) {
        char *file=format("%.*sdata/%s.json",dir?(int)(dir+1-path):0,path,sets[i]);
        FILE *f=fopen(file,"rb");
        if(!f)fail("cannot open shop data: %s",file);
        putchar('"');
        for(int c;(c=fgetc(f))!=EOF;) {
            if(c=='"' || c=='\\')putchar('\\');
            if(c<32 || c>126 || c=='?')printf("\\%03o",c);else putchar(c);
        }
        if(ferror(f))fail("invalid shop response");
        fclose(f);puts("\",");
    }
    puts("NULL};");
}
