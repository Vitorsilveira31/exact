// Lower Contract's delete= to a horizontal scroll holding the authored
// row followed by a destructive button. Regions do not add a parent node.
static bool style_literal(const char *code,const char *value) {
    return code && *code=='"' && (eq(code,format("\"%s\"",value)) ||
           eq(code,data_string(value,(int)strlen(value))));
}
static bool swipe_tag(const Node *n,const char *tag) {
    return n->tag && eq(n->tag,tag);
}
static bool grouped_section(const Node *n) {
    if (!swipe_tag(n,"section") || n->parent<0) return false;
    Node *list=&nodes[n->parent];
    if (!swipe_tag(list,"list")) return false;
    char *style=style_value(list,"listStyle");
    return style_literal(style,"plain") || style_literal(style,"grouped") ||
           style_literal(style,"inset-grouped");
}
static bool grouped_layout(const Node *n) {
    if (n->parent<0) return false;
    const Node *parent=&nodes[n->parent];
    if (grouped_section(parent)) return !swipe_tag(n,"header") && !swipe_tag(n,"footer");
    // Authored swipe content inherits the same grouped row sheet.
    const char *id=style_value(parent,"swipeContent");
    return id && n->dom_id && eq(id,n->dom_id) && parent->parent>=0 &&
           grouped_section(&nodes[parent->parent]);
}
static bool horizontal_overflow(const Node *n) {
    const char *x=style_value(n,"overflow-x"), *y=style_value(n,"overflow-y");
    return (style_literal(x,"scroll") || style_literal(x,"auto")) &&
           (style_literal(y,"hidden") || style_literal(y,"clip"));
}
static bool runs_down(const Node *n) {
    if (style_value(n,"estimated-item-width") || horizontal_overflow(n)) return false;
    bool grouped=grouped_layout(n);
    const char *display=style_value(n,"display"), *direction=style_value(n,"flex-direction");
    bool column=direction ? style_literal(direction,"column") :
                           !grouped && !n->tag && n->kind==EX_COLUMN;
    if (!display) return (!grouped && n->tag) || column;
    return style_literal(display,"block") || (style_literal(display,"flex") && column);
}
static bool delete_row(const Node *n) {
    if (n->parent<0) return false;
    const Node *parent=&nodes[n->parent];
    if (grouped_section(parent)) {
        // A hand-written grouped swipe owns its trailing actions.
        if (swipe_tag(n,"scroll") && style_value(n,"swipeContent") && !n->padding &&
            !n->class_name && !n->class_choice && !style_value(n,"padding-left") && !style_value(n,"padding-inline"))
            return false;
        return !swipe_tag(n,"header") && !swipe_tag(n,"footer");
    }
    if (!runs_down(parent)) return false;
    if (swipe_tag(parent,"list")) {
        char *style=style_value(parent,"listStyle");
        if (!style) return !swipe_tag(n,"section");
        if (!style_literal(style,"none")) return false;
    } else if (!parent->tag) {
        if (parent->kind!=EX_COLUMN && parent->kind!=EX_ROW) return false;
    } else {
        static const char *boxes[]={"view","box","header","nav","section","footer","article",
                                   "aside","main","scroll","form",NULL};
        int i=0;
        while (boxes[i] && !swipe_tag(parent,boxes[i])) ++i;
        if (!boxes[i]) return false;
    }
    // A list outside another list is not a deletable card.
    return !swipe_tag(n,"list");
}
static int begin_swipe(int wrapper) {
    if (target && (web_target || eq(target,"linux") || eq(target,"windows")))
        fail("delete requires a host that supports SwipeContent");
    if (count==MAX_NODES) fail("too many nodes");
    int index=count++;
    Node *scroll=&nodes[wrapper], *row=&nodes[index];
    *row=*scroll;
    *scroll=(Node){.kind=EX_ROW,.tag="scroll",.parent=row->parent,.visible=row->visible};
    row->parent=wrapper;
    row->visible="1";
    if (!row->dom_id) row->dom_id="\"exact-swipe-row\"";
    if (!row->width && !row->dimensions[0]) row->full_width=1;
    if (!style_value(row,"flex-shrink")) put_style(row,"flex-shrink","\"0\"");
    if (!style_value(row,"scroll-snap-align")) put_style(row,"scroll-snap-align","\"start\"");
    if (!style_value(row,"box-sizing")) put_style(row,"box-sizing","\"border-box\"");
    put_style(scroll,"display","\"flex\"");
    put_style(scroll,"flex-direction","\"row\"");
    put_style(scroll,"overflow-x","\"scroll\"");
    put_style(scroll,"overflow-y","\"hidden\"");
    put_style(scroll,"scroll-snap-type","\"x mandatory\"");
    put_style(scroll,"scrollbar-width","\"none\"");
    put_style(scroll,"swipeContent",row->dom_id);
    put_style(scroll,"swipeTrailing","\"exact-swipe-delete\"");
    return index;
}
static void finish_swipe(int wrapper) {
    if (wrapper<0) return;
    if (count==MAX_NODES) fail("too many nodes");
    Node *row=&nodes[wrapper+1], *button=&nodes[count++];
    *button=(Node){.kind=EX_BUTTON,.parent=wrapper,.visible="1",.event=PRESS,
        .text="\"Delete\"",.label="\"Delete\"",.dom_id="\"exact-swipe-delete\"",
        .call=row->delete_call,.disabled=row->disabled,.color="\"white\"",.padding_x=21};
    if (row->id) button->id=concat(row->id,"\"-delete\"");
    row->disabled=NULL;
    put_style(button,"destructive","\"true\"");
    put_style(button,"flex-shrink","\"0\"");
    put_style(button,"scroll-snap-align","\"start\"");
    put_style(button,"display","\"flex\"");
    put_style(button,"align-items","\"center\"");
    put_style(button,"background-color","\"-exact-system-red\"");
}
