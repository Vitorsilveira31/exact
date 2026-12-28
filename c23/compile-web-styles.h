// Web determines live state from reachable handlers (web/src/active.rs).
// Keep the identity of direct state reads. A condition that selects
// between literal alternatives has its own expression and is admissible.
typedef struct {
    Action *writer;
    const char *slot, *key, *path;
    int line;
} StyleWrite;
static StyleWrite style_writes[MAX_LINES];
static int style_write_count;
static bool check_style_writes;

static void style_write(const Binding *target) {
    if (!web_target || !current_action) return;
    if (target->value.type!=NUMBER && !string_type(target->value.type)) return;
    if (style_write_count==MAX_LINES) fail("too many state assignments");
    style_writes[style_write_count++]=(StyleWrite){.writer=current_action,.slot=target->value.code};
}

static void direct_style_slot(const char *key, const char *value) {
    for (int j=0;j<style_write_count;++j) {
        StyleWrite *w=&style_writes[j];
        if (w->slot!=value || w->key) continue;
        w->key=key;
        w->path=path;
        w->line=line;
        check_style_writes=true;
    }
}

// Template::whole_slots in web/src/expr_finite.rs permits a numeric
// hole followed by px, a percentage or a math delimiter. A standalone
// length such as `${size}vw` goes through a different printer.
static const char *font_math(const char *s) {
    if (*s++!='`') return NULL;
    return !strncmp(s,"calc(",5) || !strncmp(s,"min(",4) ||
           !strncmp(s,"max(",4) || !strncmp(s,"clamp(",6) ? s : NULL;
}
static void check_font_slot(const char *hole, Expr value) {
    if (value.type!=NUMBER) return;
    if (hole>web_font_template && (hole[-1]=='+' || hole[-1]=='-')) --hole;
    if ((hole==web_font_template || strchr("(, ]*/",hole[-1])) &&
        (!strncmp(p,"px",2) || strchr("% ),*/",*p))) return;
    direct_style_slot("font-size",value.code);
}

static void validate_live_styles(void) {
    for (int j=0;j<style_write_count;++j) {
        StyleWrite *w=&style_writes[j];
        if (!w->key || !w->writer->web_reachable) continue;
        path=w->path;
        line=w->line;
        if (eq(w->key,"font-size"))
            fail("[web.static-required] font-size needs numeric slots in a fixed template");
        fail("[web.static-required] %s needs finite constant alternatives",w->key);
    }
}
