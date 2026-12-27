// Deterministic local fixtures matching the Duo Lab data provider.
// There are no photo rows in the public sample.
#ifdef EX_DUO
static const char *const duo_words[]={
    "fold", "hinge", "panel", "segment", "posture", "viewport", "inset", "band", "margin", "layout", "continuous", "folded",
    "open", "book", "half", "closed", "cover", "inner", "display", "scale", "raster", "text", "cache", "reflow", "column", "pane",
    "list", "detail", "sheet", "keyboard", "route", "push", "back", "tab", "scroll", "offset", "frame", "commit", "settle", "clock",
    "web", "kernel", "runner", "host", "agent", "plan", "bake", "contract", "style", "length", "width", "height", "left", "right",
    "top", "bottom", "row", "gap", "padding", "border", "radius", "shadow", "image", "caption", "feed", "note", "draft",
};
static const char *const duo_titles[]={
    "The division region", "Two postures, no more", "Segments count from the left", "The band belongs to nobody",
    "A closed Duo is continuous", "Width is the only cover fact", "Occlusions are insets", "The hinge relayouts",
    "One ABI entry", "The web resolves env() itself", "Chromium is the oracle", "prefer segments 2x1",
    "Index past the grid", "No fallback argument", "The bake answers continuous", "A fold mid-reading",
    "Keyboard across a fold", "Sheet across a fold", "Push across a fold", "Scroll across a fold",
    "Both sessions follow", "Rotation is not here", "Split View is not here", "The margins are UIKit's",
};
static const char *const duo_handles[]={
    "ada", "bram", "cleo", "dev", "esme", "finn", "greta", "hollis", "ines", "jude",
};

static Json duo_items,duo_document,duo_feed,duo_keyboardRows,duo_imageRows;
static Json duo_boxes[4],duo_frames[4],duo_coords[4][4];
static int duo_across,duo_down;
static unsigned duo_seed;
static unsigned duo_draw(unsigned n) {
    duo_seed=duo_seed*1664525u+1013904223u;
    return (unsigned)(((unsigned long long)duo_seed*n)>>32);
}
static Json duo_scalar(const char *key,double n) {
    return (Json){.key=key,.number=n,.kind=J_NUMBER};
}
static Json duo_text(const char *key,const char *s) {
    return (Json){.key=key,.text=s,.kind=J_STRING};
}
static Json duo_array(const char *key,Json *rows,int n) {
    for(int i=0;i<n;++i)rows[i].next=i+1<n?rows+i+1:NULL;
    return (Json){.key=key,.first=rows,.kind=J_ARRAY,.count=n};
}
static const Json *duo_number(Json *out,double v) {
    *out=duo_scalar(NULL,v);
    return out;
}
// Maximum generated paragraph is 8 sentences of 17 words. All words
// are ASCII with at most 10 letters. Storage includes space for punctuation.
typedef struct {char data[1600];int used;} DuoText;
static void duo_append(DuoText *s,const char *text) {
    while(*text && s->used<(int)sizeof s->data-1)s->data[s->used++]=*text++;
    s->data[s->used]=0;
    if(*text)overflow=1;
}
static void duo_sentence(DuoText *s,int n) {
    int start=s->used;
    for(int i=0;i<n;++i) {
        if(i)duo_append(s," ");
        duo_append(s,duo_words[duo_draw(67)]);
    }
    if(s->used>start)s->data[start]-=32;
    duo_append(s,".");
}
static const char *duo_paragraph(DuoText *s,int n) {
    s->used=0;
    for(int i=0;i<n;++i) {
        if(i)duo_append(s," ");
        duo_sentence(s,8+duo_draw(10));
    }
    return s->data;
}
static const char *duo_section(DuoText *s,int section,int part) {
    s->used=0;
    char index[12];integer_text(index,section);
    if(part==0 || part==5) {
        if(!part) {duo_append(s,"## ");duo_append(s,index);duo_append(s,". ");}
        else duo_append(s,"### ");
        duo_sentence(s,part?2:3);
        s->data[--s->used]=0;
    } else if(part==6) {
        for(int i=0;i<5;++i) {
            duo_append(s,i?"\n- ":"- ");
            duo_sentence(s,6+duo_draw(8));
        }
    } else if(part==7) {
        duo_append(s,"\x60\x60\x60\nfn segment(x: u8, y: u8) -> Rect { grid[y * cols + x] } // ");
        duo_append(s,index);
        duo_append(s,"\nlet posture = if any_division_active { \"folded\" } else { \"continuous\" };\n\x60\x60\x60");
    } else if(part==10) {
        duo_append(s,"> ");
        duo_sentence(s,12);
    } else return duo_paragraph(s,(part<5?5:4)+duo_draw(4));
    return s->data;
}
static void duo_init(void) {
    static Json items[24],fields[24][4],body[24][3],posts[200],post[200][3],keys[40],key[40];
    static Json book,blocks[155],block[155][2];
    static DuoText articles[24][4],document[155],feed[200];
    for(int j=0;j<4;++j)duo_boxes[j]=(Json){0};
    duo_across=duo_down=1;
    duo_seed=1076;
    for(int j=0;j<24;++j) {
        Json *v=fields[j];
        v[0]=duo_scalar("id",j+1);
        v[1]=duo_text("title",duo_titles[j]);
        articles[j][0].used=0;
        duo_sentence(&articles[j][0],6+duo_draw(6));
        v[2]=duo_text("summary",articles[j][0].data);
        for(int i=0;i<3;++i)body[j][i]=duo_text(NULL,duo_paragraph(&articles[j][i+1],i==0?4:i==1?5:3));
        v[3]=duo_array("body",body[j],3);
        items[j]=provider_object(v,4);
    }
    duo_items=duo_array(NULL,items,24);
    duo_seed=951;
    for(int j=0;j<155;++j) {
        block[j][0]=duo_scalar("id",j);
        block[j][1]=duo_text("text",j?duo_section(&document[j],1+(j-1)/11,(j-1)%11):
           "A long document for the text caches: headings, paragraphs, lists and code, laid out at 951 points and again at 466.");
        blocks[j]=provider_object(block[j],2);
    }
    book=duo_array("blocks",blocks,155);
    duo_document=provider_object(&book,1);
    duo_seed=669;
    for(int j=0;j<200;++j) {
        post[j][0]=duo_scalar("id",j+1);
        post[j][1]=duo_text("who",duo_handles[j%10]);
        post[j][2]=duo_text("body",duo_paragraph(feed+j,1+duo_draw(3)));
        posts[j]=provider_object(post[j],3);
    }
    duo_feed=duo_array(NULL,posts,200);
    for(int j=0;j<40;++j) {
        key[j]=duo_scalar("id",j);
        keys[j]=provider_object(key+j,1);
    }
    duo_keyboardRows=duo_array(NULL,keys,40);
    duo_imageRows=duo_array(NULL,NULL,0);
}
static const Json *duo_viewport(const Viewport *v) {
    static Json data[6],obj;
    data[0]=duo_scalar("width",v->width);
    data[1]=duo_scalar("height",v->height);
    data[2]=duo_scalar("horizontalViewportSegments",duo_across);
    data[3]=duo_scalar("verticalViewportSegments",duo_down);
    data[4]=duo_text("devicePosture",duo_across>1 || duo_down>1?"folded":"continuous");
    data[5]=duo_scalar("keyboardHeight",0);
    obj=provider_object(data,6);
    return &obj;
}
static const char *duo_encode(char *out,const char *s) {
    int n=0;
    out[0]=0;
    for(;*s;++s) {
        unsigned char c=*s;
        bool safe=(c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9');
        for(const char *ok="-_.!~*'()";*ok;++ok)if(c==*ok)safe=true;
        n=safe?nav_write(out,n,c):nav_encode(out,n,c);
    }
    return out;
}
static void duo_go(RouteTable table,Navigation *nav,NavStack *tabs,const char *location) {
    Visit v={0};nav_url(&v,location);
    int i=nav_match(table,v.url);
    if(i>=0)nav_apply(table,nav,tabs,table.routes[i].tab==nav->selected?NAV_GO:NAV_OPEN,location);
}
static const char *const duo_names[]={"sa-geometry-route","sa-geometry-units","sa-geometry-caption","sa-geometry-scroll"};
static const Json *duo_geometry(const char *id) {
    for(int i=0;i<4;++i)if(equal(id,duo_names[i]) && duo_boxes[i].count)return &duo_boxes[i];
    return NULL;
}
static const Json *duo_frame(const char *id) {return json_member(duo_geometry(id),"frame");}
#endif
