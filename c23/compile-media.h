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
static bool has_images, has_svg_assets;
// Android's compact button keeps only a symbol name. An image with
// dimensions, fit or other properties needs its own node beside the title.
static bool button_image_child(void) {
    if (strncmp(p, "image", 5) || (p[5] != ' ' && p[5] != '\t')) return false;
    if (!target || !eq(target, "android"))
        return p[5] == ' ' && (album_used || (web_target && (strstr(p, " width=") || strstr(p, " height="))));
    if (album_used) return true;
    char *start = p;
    need("image");
    space();
    bool compact = false;
    if (!strncmp(p, "\"symbol:", 8)) {
        string();
        compact = end() || (take("aria-hidden") && take("=") && take("true") && end());
    }
    p = start;
    return !compact;
}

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
    if (svg) has_svg_assets = true;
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
    if (has_svg_assets) puts("#define EX_SVG_ASSETS 1");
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

// A task reads its delay only when its gate opens or its key changes.
typedef struct {
    char *name, *when, *call, *key, *delay;
    int reads, action, forward, line;
    const char *file;
    bool once, change, frame, tolerant;
    enum { NO_WAIT, WAIT_FRAME, WAIT_UPDATE, WAIT_SCROLL, WAIT_IDLE } wait;
} Task;
static Task tasks[64];
static int task_count;
#include "compile-task-checks.h"

static unsigned timer_literal(bool zero_allowed) {
    space();
    if (!digit(*p)) fail("expected whole milliseconds");
    double value = strtod(number_literal(), NULL);
    if (value < !zero_allowed || value > 4294967295.0 || value != (unsigned)value)
        fail("timer needs whole milliseconds in range %d..4294967295", !zero_allowed);
    return (unsigned)value;
}

static void task_options(Task *t) {
    bool maximum = false, tolerance = false;
    while (take(",")) {
        if (take("wait") && !t->wait) {
            need("=");
            if (take("frame")) t->wait = WAIT_FRAME;
            else if (take("update")) t->wait = WAIT_UPDATE;
            else if (take("scrollend")) t->wait = WAIT_SCROLL;
            else if (take("idle")) t->wait = WAIT_IDLE;
            else fail("unknown timer wait");
        } else if (take("max") && !maximum) {
            need("=");
            timer_literal(false);
            maximum = true;
        } else if (take("tolerance") && !tolerance) {
            need("=");
            t->tolerant = timer_literal(true) > 0;
            tolerance = true;
        } else fail("unknown or repeated timer option");
    }
    if ((maximum && t->wait != WAIT_SCROLL && t->wait != WAIT_IDLE) ||
        (t->frame && t->wait) || (t->tolerant && (t->frame || t->wait)))
        fail("invalid timer options");
}
static void task_decl(int level) {
    if (task_count == 64) fail("too many timers");
    Task *t = &tasks[task_count];
    t->name = name();
    t->line=line;
    t->file=path;
    for (int i = 0; i < task_count; ++i)
        if (eq(tasks[i].name, t->name)) fail("duplicate task");
    ++task_count;
    bool mount = take("mount"), gated = !mount && take("when");
    t->when = gated ? as(task_input(t,false), BOOL) : "1";
    if (take("key")) {
        if (!modern && !live_list) fail("unsupported keyed timer");
        need("=");
        Expr key = task_input(t,false);
        if (key.type == NUMBER) t->key = format("decimal(%s,slot_number(%s))", buffer(), key.code);
        else if (key.type == BOOL) t->key = format("((%s)?\"true\":\"false\")", key.code);
        else t->key = as(key, STRING);
    } else if (!mount && !gated) fail("expected task mount, when or key");
    block(level);
    if (take("change")) {
        if (!t->key) fail("change requires a key");
        t->change = t->once = true;
        t->delay = "1";
        need("(");
        t->forward=forward_count;
        t->call = handler(PRESS);
        t->action=press_action;
        need(")");
        next();
        return;
    }
    t->once = take("after");
    if (!t->once) need("every");
    need("(");
    if (!t->once && take("frame")) {
        t->frame = true;
        t->delay = "16";
    } else {
        space();
        char *start = p;
        if (digit(*p)) {
            number_literal();
            space();
            if (*p == ',') {
                p = start;
                t->delay = format("%uu", timer_literal(false));
            }
        }
        if (!t->delay) {
            p = start;
            t->delay = format("timer_period(%s,%d)", as(task_input(t,true), NUMBER), t->once);
        }
    }
    need(",");
    t->call = handler(PRESS);
    task_options(t);
    need(")");
    next();
}
static void emit_timer_actions(void) {
    if (!task_count) return;
    check_change_cycles();
    // Let the Web host select the scheduler per task, including when
    // a single document has both frame callbacks and ordinary delays.
    if (web_target) {
        bool frame = false;
        for (int j = 0; j < task_count; ++j) {
            if (!tasks[j].frame) continue;
            if (!frame) puts("EX_API(ex_timer_frame) int ex_timer_frame(int i) { return 0");
            printf(" || i == %d\n", j);
            frame = true;
        }
        if (frame) puts("; }");
    }
    puts("#ifdef EX_TEST\nstatic const struct { bool once,change,frame,wait_frame,idle; } test_tasks[EX_TIMERS]={");
    for (int j = 0; j < task_count; ++j) {
        Task t = tasks[j];
        printf("{%d,%d,%d,%d,%d},\n", t.once, t.change, t.frame, t.wait == WAIT_FRAME, t.wait == WAIT_IDLE);
    }
    puts("};\n#endif");
    for (int j = 0; j < task_count; ++j)
        if (tasks[j].wait || tasks[j].tolerant) {
            puts("#ifndef EX_TEST\n#error timer wait and tolerance options require a virtual clock\n#endif");
            break;
        }
    puts("static void fire_timer(int j) { switch(j) {");
    // Consume a one-shot before the action. A refusal rolls back its writes,
    // but the firing itself is never replayed.
    for (int j = 0; j < task_count; ++j)
        printf("case %d: model.timers[%d].done=pending.timers[%d].done=%d; %s break;\n",
               j, j, j, tasks[j].once, tasks[j].call);
    puts("} }");
}
static void emit_timer_conditions(void) {
    for (int j = 0; j < task_count; ++j) {
        Task t = tasks[j];
        printf("if (!!(%s)) { Timer *task=&model.timers[%d];\n", t.when, j);
        if (t.key) printf("task_key(task,%s);\n", t.key);
        printf("if (!task->delay) task->delay=%s;\n", t.delay);
        printf("} else model.timers[%d]=(Timer){0};\n", j);
    }
}
