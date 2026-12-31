static int word_count;
static bool effects_used, show_modal, named_close, clipboard_write, saves_file;
static bool window_commands,window_links;
static char *open_window_command(void);
static char *word_buffer(void) {
    if (word_count >= 128) fail("too many split or concat expressions");
    return format("&words[%d]", word_count++);
}
static Expr project_items(Expr source, bool filter);
// Mapping each item to its index produces an arithmetic sequence and
// requires no intermediate array, even for virtualized lists.
static bool word_indices(Expr *x) {
    if (!take("(") || !take("(") || !alpha(*p)) return false;
    char *item = name();
    if (!take(",")) return false;
    char *index = name();
    if (eq(item, index)) fail("duplicate index binding");
    need(")");
    need("=>");
    if (files_app && take(item)) {
        if (!take(".") || !take("toLowerCase") || !take("(") || !take(")") || !take(".") ||
            !take("includes") || !take("(")) return false;
        char *term=as(expression(0),STRING);
        if (!take(")") || !take("?") || !take(index) || !take(":") || !take("-") || !take("1") ||
            !take(")") || !take(".") || !take("filter") || !take("(") || !alpha(*p)) return false;
        char *n=name();
        if (!take("=>") || !take(n) || !take(">=") || !take("0") || !take(")")) return false;
        *x = (Expr){NUMBERS,format("matching_lines(%s,%s)",x->code,term)};
        return true;
    }
    if (!take(index) || !take(")")) return false;
    *x = (Expr){INDICES, format("&(%s)->indices", x->code)};
    return true;
}
static Expr word_method(Expr x) {
    if (take("filter")) return project_items(x,true);
    if (take("find")) {
        Expr matches=project_items(x,true);
        if (builder_count>=256) fail("too many word accesses");
        return (Expr){OPTIONAL|STRING,format("word_at(&objects[%d].root,%s,0)",builder_count++,matches.code)};
    }
    if (take("includes")) {
        need("(");char *v=as(expression(0),STRING);need(")");
        return (Expr){BOOL,format("(word_index(%s,%s)>=0)",x.code,v)};
    }
    if (take("isEmpty")) {
        need("(");need(")");
        return (Expr){BOOL,format("((%s)->count==0)",x.code)};
    }
    if (take("indexOf")) {
        need("(");char *v=as(expression(0),STRING);need(")");
        return (Expr){NUMBER,format("word_index(%s,%s)",x.code,v)};
    }
    if (take("at")) {
        need("(");char *index=as(expression(0),NUMBER);need(")");
        if (builder_count>=256) fail("too many word accesses");
        return (Expr){OPTIONAL|STRING,format("word_at(&objects[%d].root,%s,%s)",builder_count++,x.code,index)};
    }
    if (take("slice")) {
        need("("); char *a=as(expression(0),NUMBER); need(","); char *b=as(expression(0),NUMBER); need(")");
        return (Expr){WORDS,format("slice_words(%s,%s,%s,%s)",word_buffer(),x.code,a,b)};
    }
    if (take("join")) {
        need("(");char *sep=as(expression(0),STRING);need(")");
        return (Expr){STRING,format("join_words(%s,%s,%s)",buffer(),x.code,sep)};
    }
    if (take("concat")) {
        need("(");
        char *rhs = as(expression(0), WORDS);
        need(")");
        return (Expr){WORDS, format("concat_words(%s,%s,%s)", word_buffer(), x.code, rhs)};
    }
    if (take("length")) return (Expr){NUMBER, format("(%s)->count", x.code)};
    need("map");
    char *callback = p;
    if (word_indices(&x)) return x;
    p = callback;
    return project_items(x,false);
}
// These commands only publish data. Optional fields use null in the
// runner's order, so a missing deadline differs from an explicit zero.
static char *declared_sounds[64];
static int sound_count;
static bool observe_sounds, timed_commands;
static void sound_decl(void) {
    if (sound_count==64) fail("too many sound declarations");
    char *src=string();
    for (int i=0;i<sound_count;++i)
        if (eq(src,declared_sounds[i])) fail("duplicate sound");
    declared_sounds[sound_count++]=src;
    next();
}
#include "compile-command-args.h"
static char *timed_command(const char *kind) {
    bool play=eq(kind,"playSound"), midi=eq(kind,"sendMIDI");
    const char *keys[]={"at","gain","group","playbackRate","pan","loop"};
    Type types[]={NUMBER,NUMBER,STRING,NUMBER,NUMBER,BOOL};
    char *entries="", *args[6]={0};
    int count=0, first=play || midi ? 0 : 2, end=play ? 6 : midi ? 1 : 3;
    need("(");
    if (play || midi) {
        if (play) check_sound_source();
        entries=field_init(midi?"output":"src",STRING);
        ++count;
        if (midi) {
            need(",");
            char *start=p;
            check_midi_literal();
            p=start;
            entries=format("%s%s",entries,field_init("data",NUMBERS));
            ++count;
        }
    }
    bool comma=count>0;
    while (!take(")")) {
        if (comma) need(",");
        char *key=name();
        int i=first;
        while (i<end && !eq(key,keys[i])) ++i;
        if (i==end || args[i]) fail("unexpected or duplicate %s argument",kind);
        need("=");
        if (play) check_sound_range(key);
        args[i]=field_init(keys[i],types[i]);
        comma=true;
    }
    if (play && !args[5]) --end;
    for (int i=first;i<end;++i) {
        char *value=args[i] ? args[i] : format("{.key=\"%s\",.kind=J_NULL},",keys[i]);
        entries=format("%s%s",entries,value);
        ++count;
    }
    timed_commands=effects_used=true;
    return format("emit_effect(&pending.effects,\"%s\",%s);",kind,object_call(entries,count));
}
// One positional argument addresses an element. A second addresses a
// row, even when its key is false or zero. Keep absent options distinct.
static bool scroll_commands, scroll_rows;
typedef struct {char *id; int line; bool nested;} ScrollTarget;
static ScrollTarget scroll_targets[256];
static int scroll_count;
static char *data_string(const char *,int);
static char *scroll_command(void) {
    const char *keys[]={"key","block","inline","behavior","row","offset"};
    const char *allowed[]={"start","center","end","nearest","auto","instant","smooth"};
    char *fields[6]={0};
    need("(");
    space();
    bool literal_id=*p=='"', nested=false;
    char *id=as(expression(0),STRING);
    char *entries=format("{.key=\"id\",.kind=J_STRING,.text=%s},",id);
    int count=1;
    while (take(",")) {
        space();
        char *arg=p, *option=alpha(*p) ? name() : NULL;
        int i=0;
        space();
        if (option && *p=='=' && p[1]!='=') {
            ++p;
            for (i=1;i<6 && !eq(keys[i],option);++i) {}
            if (i==6 || fields[i]) fail("unexpected or duplicate scrollIntoView option '%s'",option);
        } else {
            if (count!=1) fail("expected a named scrollIntoView option");
            p=arg;
        }
        if (i==0 || i==4) {
            space();
            if (i==4) {
                char *start=p;
                nested=*p=='"' || *p=='`' || digit(*p) || take("true") || take("false");
                p=start;
            }
            Expr key=expression(0);
            if (string_type(key.type))
                fields[i]=format("{.key=\"%s\",.kind=J_STRING,.text=%s},",keys[i],key.code);
            else if (key.type==NUMBER || key.type==BOOL)
                fields[i]=format("{.key=\"%s\",.kind=%s,.number=%s},",keys[i],
                                 key.type==NUMBER?"J_NUMBER":"J_BOOL",key.code);
            else fail("expected a scalar row key");
        } else if (i==5) {
            fields[i]=field_init("offset",NUMBER);
        } else {
            char *value=string();
            int end=i==3 ? 7 : 4;
            int j=i==3 ? 4 : 0;
            while (j<end && !eq(value,data_string(allowed[j],(int)strlen(allowed[j])))) ++j;
            if (j==end) fail("invalid scrollIntoView %s",keys[i]);
            fields[i]=format("{.key=\"%s\",.kind=J_STRING,.text=%s},",keys[i],value);
        }
        ++count;
    }
    need(")");
    if (!fields[0] && (fields[4] || fields[5])) fail("scrollIntoView row and offset require a row key");
    if (fields[0]) scroll_rows=true;
    if (fields[0] && literal_id && *id=='"') {
        if (scroll_count==256) fail("too many scrollIntoView targets");
        scroll_targets[scroll_count++]=(ScrollTarget){id,line,nested};
    }
    for (int i=0;i<6;++i)
        if (fields[i]) entries=format("%s%s",entries,fields[i]);
    scroll_commands=effects_used=true;
    return format("emit_effect(&pending.effects,\"scrollIntoView\",%s);",object_call(entries,count));
}
typedef struct { const char *id; int action, line; } ModalCommand;
static ModalCommand modal_commands[MAX_LINES];
static int modal_count;
// The terminal renderer has one shared "newest" counter. A target name alone
// does not select that renderer, and a manifest entry alone does not mount it.
static struct {
    const char *file, *name, *canvas;
    int line;
} terminal_post;
static bool terminal_renderer(const Json *item) {
    return item && item->kind==J_STRING && eq(item->text,"terminal_view::Terminal");
}
static bool declares_terminal(void) {
    const Json *surfaces=json_member(manifest,"surfaces");
    if (!surfaces || surfaces->kind!=J_OBJECT) return false;
    for (const Json *item=surfaces->first;item;item=item->next)
        if (terminal_renderer(item)) return true;
    return false;
}
static char *post_message(void) {
    need("(");
    if (take(")")) fail("[type-post-message] expected a string message and a surface name");
    Expr message=expression(0);
    if (!string_type(message.type) || !take(","))
        fail("[type-post-message] expected a string message and a surface name");
    space();
    char id[CAP];
    if (*p!='"' || !decoded_bytes(string(),id) || !take(")"))
        fail("[type-post-message] name the canvas surface with a string literal");
    const Json *renderer=json_member(json_member(manifest,"surfaces"),id);
    if (!renderer) fail("[type-post-message] no registered canvas surface '%s'",id);
    if (!terminal_renderer(renderer))
        fail("[contract-module-target-unsupported] this renderer does not support postMessage on C23");
    if (terminal_post.name && !eq(terminal_post.name,id))
        fail("the terminal renderer supports one postMessage target");
    terminal_post.file=path;
    terminal_post.line=line;
    terminal_post.name=renderer->key;
    if (eq(message.code,data_string("newest",6))) return "++pending.newest;";
    return format("if(equal(%s,\"newest\")) ++pending.newest;",message.code);
}
static void check_terminal_post(void) {
    if (!terminal_post.name || (terminal_post.canvas && eq(terminal_post.name,terminal_post.canvas))) return;
    path=terminal_post.file;
    line=terminal_post.line;
    fail("[type-post-message] postMessage names no canvas surface '%s'",terminal_post.name);
}
static char *platform_action(int action) {
    if (take("playSound")) return timed_command("playSound");
    if (take("stopSounds")) return timed_command("stopSounds");
    if (take("sendMIDI")) return timed_command("sendMIDI");
    if (take("requestMIDIAccess")) {
        need("(");need(")");
        timed_commands=effects_used=true;
        return "emit_effect(&pending.effects,\"requestMIDIAccess\",&(Json){.kind=J_OBJECT});";
    }
    const char *kind;
    if (sheet_app && take("setRangeText")) {
        effects_used=true;
        need("(");
        char *entries="";
        const char *keys[]={"id","text","start","end","selectionMode"};
        for(int k=0;k<5;++k) {
            if(k)need(",");
            entries=format("%s%s",entries,field_init(keys[k],k==2 || k==3 ? NUMBER:STRING));
        }
        need(")");
        return format("emit_effect(&pending.effects,\"setRangeText\",%s);",object_call(entries,5));
    }
    if (take("openWindow")) return open_window_command();
    if (take("fastSeek")) {
        effects_used=true;
        need("(");char *id=field_init("id",STRING);
        need(",");char *seconds=field_init("seconds",NUMBER);
        need(")");
        return format("emit_effect(&pending.effects,\"fastSeek\",%s);",object_call(format("%s%s",id,seconds),2));
    }
    if (take("scrollIntoView")) return scroll_command();
    if (take("saveFile")) {
        effects_used=saves_file=true;
        need("(");
        char *key=field_init("key",STRING);
        need(","); need("text"); need("=");
        char *text=field_init("text",STRING);
        need(","); need("suggestedName"); need("=");
        char *file=field_init("suggestedName",STRING);
        need(")");
        return format("emit_effect(&pending.effects,\"saveFile\",%s);",object_call(format("%s%s%s",key,text,file),3));
    }
    if (take("close")) {
        if (fieldbook) {
            need("(");as(expression(0),STRING);need(")");
            return "pending.dialog=0;";
        }
        need("(");
        if (web_target && !take(")")) {
            char *id=as(expression(0),STRING);
            need(")");
            named_close=show_modal=true;
            return format("if(pending.dialog && pending.dialog==dialog_target(%s)) pending.dialog=0;",id);
        }
        if (!web_target) need(")");
        effects_used=true;
        return format("emit_effect(&pending.effects,\"close\",%s);",object_call("",0));
    }
    if (take("postMessage")) return post_message();
    if ((check_page && take("check-page")) || (article_pane && take("article-pane"))) {
        effects_used=true;
        return page_command();
    }
    if (frame_module && take("camera-preview")) {
        need(".");
        char *command=name();
        bool shutter=eq(command,"shutter");
        if (!shutter && !eq(command,"retake") && !eq(command,"settings")) fail("unknown camera command");
        effects_used=true;
        need("(");need("target");need("=");
        char *fields=field_init("target",STRING);
        if(shutter){
            need(",");need("delay");need("=");
            fields=format("%s%s",fields,field_init("delay",BOOL));
        }
        need(")");
        return format("emit_effect(&pending.effects,\"%s\",%s);",command,object_call(fields,1+shutter));
    }
    if (take("haptic"))
        kind = "haptic";
    else if (take("copyText")) {
        clipboard_write=true;
        kind = "copyText";
    } else if (take("openURL"))
        kind = "openURL";
    else if (take("share"))
        kind = "share";
    else if (take("showModal")) {
        show_modal = true;
        need("(");
        char *id = as(expression(0), STRING);
        need(")");
        if (web_target && action>=0) {
            if (modal_count==MAX_LINES) fail("too many dialog commands");
            modal_commands[modal_count++]=(ModalCommand){id,action,line};
        }
        return format("pending.dialog=dialog_target(%s);", id);
    } else
        return NULL;
    effects_used = true;
    need("(");
    char *fields = "";
    int count = 1;
    if (eq(kind, "share")) {
        const char *keys[] = {"title", "text", "url"};
        count = 3;
        for (int j = 0; j < count; ++j) {
            if (j) need(",");
            need(keys[j]);
            need("=");
            fields = format("%s%s", fields, field_init(keys[j], STRING));
        }
    } else if (eq(kind,"haptic")) fields=haptic_field();
    else fields = field_init(eq(kind,"copyText") ? "text" : "url", STRING);
    need(")");
    return format("emit_effect(&pending.effects,\"%s\",%s);", kind, object_call(fields, count));
}
