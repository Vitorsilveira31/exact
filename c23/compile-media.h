// Pack each referenced local image once. Restrict image inputs to literal,
// relative names so changing application state cannot read host files.
enum { MAX_ASSETS = 128, MAX_MEDIA = 4 << 20 };
typedef struct {
    char *key;
    int start, size;
} AssetDecl;
static AssetDecl assets[MAX_ASSETS];
static unsigned char media[MAX_MEDIA];
static int asset_count, media_size;
static bool has_images;
static int asset_decl(int kind) {
    space();
    char *q = p;
    need("\"assets/");
    char *base = p;
    while (alpha(*p) || digit(*p) || *p == '-' || *p == '.')
        ++p;
    if (p == base || *p != '"' || *base == '.') fail("invalid local asset name");
    char *key = format("%.*s", (int)(p - q - 1), q + 1);
    p = q;
    for (int i = 0; i < asset_count; ++i)
        if (eq(key, assets[i].key)) return i + 1;
    if (asset_count == MAX_ASSETS) fail("too many images");
    const char *last = strrchr(path, '/');
    char *filename = format("%.*s%s", last ? (int)(last - path + 1) : 0, path, key);
    FILE *input = fopen(filename, "rb");
    if (!input) fail("cannot read image '%s'", filename);
    unsigned char *data = media + media_size;
    size_t size = fread(data, 1, MAX_MEDIA - media_size, input);
    if (ferror(input) || !feof(input)) fail("image collection is too large");
    fclose(input);
    bool gif = size >= 6 && (!memcmp(data, "GIF89a", 6) || !memcmp(data, "GIF87a", 6));
    bool webp = size >= 12 && !memcmp(data, "RIFF", 4) && !memcmp(data + 8, "WEBP", 4);
    bool jpeg=size>=4 && data[0]==0xff && data[1]==0xd8 && data[2]==0xff;
    bool png = size >= 8 && !memcmp(data,"\211PNG\r\n\032\n",8);
    bool sfnt = size >= 12 && (!memcmp(data,"\000\001\000\000",4) || !memcmp(data,"OTTO",4));
    bool mp4 = size>=12 && !memcmp(data+4,"ftyp",4);
    bool svg=size>=5 && !memcmp(data,"<svg ",5);
    if(kind==2 ? !mp4 : kind==1 ? !sfnt : (!gif && !webp && !png && !jpeg && !svg)) fail("unexpected asset format");
    if (gif || webp || png || jpeg || svg) has_images = true;
    assets[asset_count++] = (AssetDecl){key, media_size, (int)size};
    media_size += (int)size;
    return asset_count;
}
static void collect_video_literal(void) {
    space();
    if (strncmp(p,"\"assets/",8)) return;
    const char *stop=strchr(p+1,'"');
    if(stop && stop-p>8 && !strncmp(stop-4,".mp4",4)) asset_decl(2);
}
static void attach_video_assets(int i) {
    for(int j=0;j<asset_count;++j) {
        AssetDecl *a=&assets[j];
        if(!strstr(a->key,".mp4")) continue;
        printf("if(equal(nodes[%d].text,\"%s\")) {nodes[%d].asset=image%d;"
               "nodes[%d].asset_size=sizeof image%d;}\n",i,a->key,i,j+1,i,j+1);
    }
}
static void attach_image_assets(int i) {
    for(int j=0;j<asset_count;++j) {
        AssetDecl *a=&assets[j];
        if(!strstr(a->key,".jpg"))continue;
        printf("if(equal(nodes[%d].text,\"%s\")){nodes[%d].asset=image%d;nodes[%d].asset_size=sizeof image%d;}\n",
            i,a->key,i,j+1,i,j+1);
    }
}
static int face_count;
static struct { char *family; int index, weight, italic; } font_faces[MAX_ASSETS];
static bool tour_used;
static void face_decl(char *family,int weight,int italic){
    if(face_count==MAX_ASSETS)fail("too many font faces");
    need("=");
    int asset=asset_decl(true);
    font_faces[face_count++]=(typeof(font_faces[0])){family,asset,weight,italic};
    string();next();
}
static void font_decl(void) {
    char *family=string();
    if(!end()) {face_decl(family,0,0);return;}
    int level=block(0);
    while(indent==level){
        int weight=integer();
        if(weight<1 || weight>1000)fail("invalid font weight");
        face_decl(family,weight,take("italic"));
    }
}
static void emit_faces(void) {
    if (!face_count) return;
    if(tour_used)puts("#define EX_TYPE_TOUR 1");
    printf("#define EX_FACES %d\nstatic const Face faces[EX_FACES]={\n",face_count);
    for(int j=0;j<face_count;++j) {
        int i=font_faces[j].index;
        printf("{%s,image%d,sizeof image%d,%d,%d},\n",font_faces[j].family,i,i,font_faces[j].weight,font_faces[j].italic);
    }
    puts("};");
}
static void emit_assets(void) {
    if(album_used) {
        const char *names[]={"north-shore","ochre-dunes","alpine-water","winter-ridge","glasshouse","last-light"};
        char *saved=p;
        for(int j=0;j<6;++j) {p=format("\"assets/%s.jpg\"",names[j]);asset_decl(0);}
        p=saved;
    }
    if (!asset_count) return;
    if (has_images && !canvas_used) puts("#define EX_IMAGES 1");
    printf("#define EX_ASSETS %d\n", asset_count);
    for (int i = 0; i < asset_count; ++i) {
        const AssetDecl *a = &assets[i];
        if(duo && a->size>=65536) {
            // Avoid millions of integer initializer expressions for large PNGs.
            printf("static const unsigned char image%d[%d]=\n",i+1,a->size);
            for(int j=0;j<a->size;++j) {
                if(!(j%4096))putchar('"');
                printf("\\%03o",(unsigned)media[a->start+j]);
                if(j%4096==4095 || j+1==a->size)puts("\"");
            }
            puts(";");continue;
        }
        printf("static const unsigned char image%d[]={\n", i + 1);
        for (int j = 0; j < a->size; ++j) {
            printf("%u,", (unsigned)media[a->start + j]);
            if (j % 32 == 31) putchar('\n');
        }
        puts("};");
    }
}

// Hosts schedule only active timers. Conditions are reevaluated by the
// same render that commits state and resets one-shot tasks when unmounted.
typedef struct {
    char *name, *when, *call,*key;
    int delay;
    bool once;
} Task;
static Task tasks[64];
static int task_count;
static void task_decl(int level) {
    if (task_count == 64) fail("too many timers");
    Task *t = &tasks[task_count];
    t->name = name();
    for (int i = 0; i < task_count; ++i)
        if (eq(tasks[i].name, t->name)) fail("duplicate task");
    ++task_count;
    if (take("mount"))
        t->when = "1";
    else {
        need("when");
        t->when = as(expression(0), BOOL);
    }
    if(take("key")){
        if(!modern && !live_list) fail("unsupported keyed timer");
        need("=");
        Expr key=expression(0);
        t->key=key.type==NUMBER?format("decimal(%s,%s)",buffer(),key.code):as(key,STRING);
    }
    block(level);
    if(take("change")) {
        t->once=true;t->delay=1;
        need("(");t->call=handler(PRESS);need(")");next();return;
    }
    t->once = take("after");
    if (!t->once) need("every");
    need("(");
    t->delay = take("frame") ? 16 : integer();
    if (!t->delay) fail("timer delay must be positive");
    need(",");
    t->call = handler(PRESS);
    need(")");
    next();
}
static void emit_timer_actions(void) {
    if (!task_count) return;
    puts("static void fire_timer(int j) { switch(j) {");
    for (int j = 0; j < task_count; ++j)
        printf("case %d: pending.timers[%d].done=%d; %s break;\n", j, j, tasks[j].once, tasks[j].call);
    puts("} }");
}
static void emit_timer_conditions(void) {
    for (int j = 0; j < task_count; ++j) {
        if(tasks[j].key)
            printf("if (%s) task_key(&model.timers[%d],%s);\n",tasks[j].when,j,tasks[j].key);
        printf("if (!!(%s)) model.timers[%d].delay=model.timers[%d].done?-1:%d;\n", tasks[j].when, j, j,
               tasks[j].delay);
        printf("else model.timers[%d]=(Timer){.delay=-1};\n", j);
    }
}
