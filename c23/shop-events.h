int ex_shop_more(int list) {
#ifdef EX_SHOP
    if(!ex_visible(list) || !window_at(list))return 0;
    const Json *result=equal(ex_id(list),"product-grid")?shop_collection:shop_search;
    if(!json_num(json_member(result,"hasNext")))return 0;
    return ex_event(list,EX_REACHEND,"");
#else
    (void)list;return 0;
#endif
}
int ex_shop_scroll(int node,double x,double width) {
#ifdef EX_SHOP
    if(!ex_visible(node) || !equal(ex_id(node),"product-carousel") || !(width>0 && x>=0 && x<=width*3))return 0;
    int page=(int)(x/width+.5);
    if(page==shop_page || page>=json_count(json_member(shop_product,"images")))return 0;
    shop_page=page;
    pending=model;
    return commit();
#else
    (void)node;(void)x;(void)width;return 0;
#endif
}
