static int word_count;
static bool effects_used, show_modal;
static char *word_buffer(void) {
    if (word_count >= 128) fail("too many split or concat expressions");
    return format("&words[%d]", word_count++);
}
// Mapping each item to its index produces an arithmetic sequence and
// requires no intermediate array, even for virtualized lists.
static Expr word_method(Expr x) {
    if (take("indexOf")) {
        need("(");char *v=as(expression(0),STRING);need(")");
        return (Expr){NUMBER,format("word_index(%s,%s)",x.code,v)};
    }
    if (take("filter")) {
        need("(");char *key=name();need("=>");need(key);need(".");need("toLowerCase");need("(");need(")");
        need(".");need("includes");need("(");char *query=as(expression(0),STRING);need(")");need(")");
        return (Expr){WORDS,format("filter_names(%s,%s,%s)",word_buffer(),x.code,query)};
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
    need("(");
    need("(");
    char *item = name();
    need(",");
    char *index = name();
    if (eq(item, index)) fail("duplicate index binding");
    need(")");
    need("=>");
    if (files_app && take(item)) {
        need(".");need("toLowerCase");need("(");need(")");need(".");need("includes");
        need("(");char *term=as(expression(0),STRING);need(")");need("?");need(index);need(":");need("-");need("1");need(")");
        need(".");need("filter");need("(");char *n=name();need("=>");need(n);need(">=");need("0");need(")");
        return (Expr){NUMBERS,format("matching_lines(%s,%s)",x.code,term)};
    }
    need(index);
    need(")");
    return (Expr){INDICES, format("&(%s)->indices", x.code)};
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
static char *timed_command(const char *kind) {
    bool play=eq(kind,"playSound"), midi=eq(kind,"sendMIDI");
    const char *keys[]={"at","gain","group","playbackRate","pan","loop"};
    Type types[]={NUMBER,NUMBER,STRING,NUMBER,NUMBER,BOOL};
    char *entries="", *args[6]={0};
    int count=0, first=play || midi ? 0 : 2, end=play ? 6 : midi ? 1 : 3;
    need("(");
    if (play || midi) {
        entries=field_init(midi?"output":"src",STRING);
        ++count;
        if (midi) {
            need(",");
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
static char *platform_action(void) {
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
    if (take("openWindow")) {
        effects_used=true;
        need("(");as(expression(0),STRING);need(",");need("reuse");need("=");need("false");need(")");
        return "emit_effect(&pending.effects,\"openWindow\",&(Json){.kind=J_OBJECT});";
    }
    if (take("fastSeek")) {
        effects_used=true;
        need("(");char *id=field_init("id",STRING);
        need(",");char *seconds=field_init("seconds",NUMBER);
        need(")");
        return format("emit_effect(&pending.effects,\"fastSeek\",%s);",object_call(format("%s%s",id,seconds),2));
    }
    if (take("scrollIntoView")) {
        effects_used=true;
        need("(");char *id=field_init("id",STRING);
        need(",");
        Expr k=expression(0);
        if (k.type!=NUMBER && k.type!=STRING)fail("expected a string or numeric key");
        char *key=k.type==NUMBER?format("{.key=\"key\",.kind=J_NUMBER,.number=%s},",k.code):
                                format("{.key=\"key\",.kind=J_STRING,.text=%s},",k.code);
        need(",");need("block");need("=");char *block=field_init("block",STRING);
        char *offset="";
        if(take(",")){need("offset");need("=");offset=field_init("offset",NUMBER);}
        need(")");
        char *args=object_call(format("%s%s%s%s",id,key,block,offset),*offset?4:3);
        return format("emit_effect(&pending.effects,\"scrollIntoView\",%s);",args);
    }
    if (take("saveFile")) {
        effects_used=true;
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
        effects_used=true;
        need("("); need(")");
        return format("emit_effect(&pending.effects,\"close\",%s);",object_call("",0));
    }
    if (take("postMessage")) {
        need("("); need("\"newest\""); need(","); need("\"terminal\""); need(")");
        terminal_surface=true;
        return "++pending.newest;";
    }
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
    else if (take("copyText"))
        kind = "copyText";
    else if (take("openURL"))
        kind = "openURL";
    else if (take("share"))
        kind = "share";
    else if (take("scrollIntoView")) {
        effects_used=true;
        need("(");
        const char *keys[]={"id","key","block","behavior"};
        char *fields="";
        for(int j=0;j<4;++j){
            if(j==3 && !take(",")) {
                fields=format("%s{.key=\"behavior\",.kind=J_STRING,.text=\"auto\"},",fields);
                break;
            }
            if(j && j!=3)need(",");
            if(j>=2){need(keys[j]);need("=");}
            fields=format("%s%s",fields,field_init(keys[j],STRING));
        }
        need(")");
        return format("emit_effect(&pending.effects,\"scrollIntoView\",%s);",object_call(fields,4));
    }
    else if (take("showModal")) {
        show_modal = true;
        need("(");
        char *id = as(expression(0), STRING);
        need(")");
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
    } else
        fields = field_init(eq(kind, "haptic") ? "kind" : eq(kind, "copyText") ? "text" : "url", STRING);
    need(")");
    return format("emit_effect(&pending.effects,\"%s\",%s);", kind, object_call(fields, count));
}
