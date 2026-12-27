int ex_gesture_mask(int i) { return valid(i) ? nodes[i].release_mask : 0; }

int ex_gesture(int i,int kind,double x,double y,double scale,double vx,double vy,double vs) {
#ifdef EX_RELEASES
    if (!ex_visible(i) || ex_disabled(i) || kind<1 || kind>EX_DETENT_RELEASE ||
        !(ex_gesture_mask(i)&(1<<kind))) return 0;
#ifdef EX_PRESENTATION
    if (!active_node(i)) return 0;
#endif
    const double args[]={x,y,scale,vx,vy,vs};
    for (int k=0;k<6;++k) if (!(args[k]>=-1e6 && args[k]<=1e6)) return 0;
    if (kind==EX_TRANSFORM_RELEASE && !(scale>0)) return 0;
    pending=model;
    return released(i,kind,x,y,scale,vx,vy,vs) && commit();
#else
    (void)i;(void)kind;(void)x;(void)y;(void)scale;(void)vx;(void)vy;(void)vs;
    return 0;
#endif
}

#ifdef EX_BOX_COUNT
static int box_row(int i) {
    for (;valid(i);i=ex_parent(i)) if (nodes[i].row_key) return i;
    return -1;
}
#endif
const char *ex_row_key(int i) {
    if (!ex_visible(i)) return "";
    for (; valid(i);i=ex_parent(i)) if (nodes[i].row_key) return nodes[i].row_key;
    return "";
}
#ifdef EX_SCROLL_KEYS
EX_API(ex_row_key_type) int ex_row_key_type(int i) {
    if (!ex_visible(i)) return EX_KEY_NONE;
    for (; valid(i);i=ex_parent(i)) if (nodes[i].row_key) return nodes[i].row_key_type;
    return EX_KEY_NONE;
}
#endif

#ifdef EX_REORDER
static const char *row_in(int list,const char *key) {
    if (!key || !*key) return NULL;
#ifdef EX_PLAYER
    for(int i=0;i<ex_list_count(list);++i) if(equal(ex_list_key(list,i),key)) return ex_list_key(list,i);
#endif
    for (int j=list+1;j<ex_count();++j)
        if (ex_parent(j)==list && ex_visible(j) && nodes[j].row_key && equal(key,nodes[j].row_key))
            return nodes[j].row_key;
    return NULL;
}
#endif
int ex_reorder(int target,const char *item,const char *before,const char *from) {
#ifdef EX_REORDER
    if (!ex_visible(target) || ex_disabled(target) || !from || !before || !equal(ex_tag(target),"list")) return 0;
    int src=0;
    while(src<ex_count() && !(ex_visible(src) && equal(ex_tag(src),"list") && equal(ex_dom_id(src),from))) ++src;
    if(src==ex_count() || ex_disabled(src)) return 0;
#ifdef EX_PRESENTATION
    if (!active_node(src) || !active_node(target)) return 0;
#endif
    if (src!=target) {
        const char *g=property(src,"reorderGroup");
        if (!*g || !equal(g,property(target,"reorderGroup"))) return 0;
    }
    const char *key=row_in(src,item), *next=row_in(target,before);
    if (!key || (*before && (!next || equal(next,key)))) return 0;
    Json position={.kind=J_STRING,.text=next};
    Json fields[]={{.kind=J_STRING,.key="from",.text=ex_dom_id(src)},
                   {.kind=J_STRING,.key="to",.text=ex_dom_id(target)}};
    Json event=provider_object(fields,2);
    pending=model;
    return reorder(target,key,next?&position:NULL,&event) && commit();
#else
    (void)target;(void)item;(void)before;(void)from;
    return 0;
#endif
}
