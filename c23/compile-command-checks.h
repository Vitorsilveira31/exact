// Follow only the result arms of choices. Literals in the condition are
// ordinary strings, and a computed kind is checked by the host.
static void check_haptic(const char *code) {
    for (int i=mode_count-1;i>=0;--i) {
        const ModeChoice *choice=&mode_choices[i];
        if (code!=choice->result) continue;
        check_haptic(choice->yes);
        check_haptic(choice->no);
        return;
    }
    char kind[CAP];
    if (!decoded_bytes(code,kind)) return;
    const char *kinds[]={"selection","impact-light","impact-medium","impact-heavy",
                         "impact-soft","impact-rigid","success","warning","error",NULL};
    for (int i=0;kinds[i];++i) if (eq(kind,kinds[i])) return;
    fail("[type-haptic] unknown haptic kind '%s'",kind);
}
static char *haptic_field(void) {
    mode_count=0;
    checking_choices=reading_mode=true;
    char *kind=as(expression(0),STRING);
    checking_choices=reading_mode=false;
    check_haptic(kind);
    return format("{.key=\"kind\",.kind=J_STRING,.text=%s},",kind);
}

// contract_syntax::HOST_COMMANDS. Only a call statement is ambiguous.
// A handler may bind a local action that shares a host command's name.
static const char *const host_commands[]={
    "blur","copyText","deliveryActivate","deliveryCheck","fastSeek","focus","format",
    "haptic","motion","openURL","openWindow","showPane","hidePane","load","requestFullscreen",
    "exitFullscreen","requestPictureInPicture","exitPictureInPicture","reload","navigate",
    "traverseHistory","stopLoading","replyMessage","captureScreenshot","openDevTools",
    "openFind","relaunch","removeAllRanges","selectText","setSelectionRange","setRangeText",
    "setScheme","setLocale","setRootFontSize","setPageZoom","setMode","showPicker",
    "startTrace_EXPERIMENTAL","stopTrace_EXPERIMENTAL","showModal","showPopover",
    "hidePopover","togglePopover","share","saveFile","showOpenFilePicker",
    "showDirectoryPicker","showSaveFilePicker","requestPermission","scrollIntoView",
    "scrollBy","postMessage","sendGameMessage","preventDefault","stopPropagation",
    "observe","observeAttributes","observeError","close","setWindowOpacity","hideWindow",
    "playSound","playSounds","stopSounds","setSounds","requestMIDIAccess","sendMIDI",NULL
};
static struct HostUse { int scope; CallSite site; } host_uses[MAX_LINES];
static int host_use_count;
static void ambiguous_command(CallSite site) {
    line=site.line;
    path=site.file;
    fail("[syntax-call-ambiguous] '%s' names both an action and a host command",site.name);
}
static void check_host_call(void) {
    char *end=p;
    while (part(end)) ++end;
    char *after=end;
    while (*after==' ' || *after=='\t') ++after;
    if (*after!='(') return;
    for (int i=0;host_commands[i];++i) {
        const char *key=host_commands[i];
        if ((size_t)(end-p)!=strlen(key) || strncmp(p,key,end-p)) continue;
        CallSite site={path,format("%s",key),line,send_block};
        Binding *binding=lookup(site.name);
        if ((binding && binding->value.type==CALLBACK) || find_action(site.name))
            ambiguous_command(site);
        if (host_use_count==MAX_LINES) fail("too many host command calls");
        host_uses[host_use_count++]=(struct HostUse){first_action,site};
        return;
    }
}
static void check_host_declaration(const char *name) {
    for (int i=host_use_count-1;i>=0 && host_uses[i].scope==first_action;--i)
        if (eq(host_uses[i].site.name,name)) ambiguous_command(host_uses[i].site);
}
