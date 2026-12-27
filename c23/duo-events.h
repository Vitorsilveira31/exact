int ex_duo_take_blur(void) {
#ifdef EX_DUO
    int blur=model.duo_blur;
    model.duo_blur=0;
    return blur;
#else
    return 0;
#endif
}
int ex_duo_segments(int columns,int rows) {
#ifdef EX_DUO
    if(columns<1 || rows<1 || columns>2 || rows>2 || columns*rows>2)return 0;
    if(columns==duo_across && rows==duo_down)return 1;
    duo_across=columns;duo_down=rows;
    pending=model;return commit();
#else
    (void)columns;(void)rows;return 0;
#endif
}
int ex_duo_focus(int node,int on) {
#ifdef EX_DUO
    if(!ex_visible(node) || ex_kind(node)!=EX_INPUT)return 0;
    pending=model;
    if(!duo_focus(node,on,ex_text(node)))return 0;
    return commit();
#else
    (void)node;(void)on;return 0;
#endif
}
void ex_duo_frame(int node,double x,double y,double width,double height) {
#ifdef EX_DUO
    if(!ex_visible(node) || !(x>=-65536 && x<=65536 && y>=-65536 && y<=65536 &&
        width>=0 && width<=65536 && height>=0 && height<=65536))return;
    for(int j=0;j<4;++j)if(equal(ex_dom_id(node),duo_names[j])) {
        Json *v=duo_coords[j];
        v[0]=duo_scalar("x",x);
        v[1]=duo_scalar("y",y);
        v[2]=duo_scalar("width",width);
        v[3]=duo_scalar("height",height);
        duo_frames[j]=provider_object(v,4);
        duo_frames[j].key="frame";
        duo_boxes[j]=provider_object(duo_frames+j,1);
    }
#else
    (void)node;(void)x;(void)y;(void)width;(void)height;
#endif
}
