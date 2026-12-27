// A keyed page may have a guard around its root. Do not turn an ordinary
// history with additional siblings into a single current visit.
static bool keyed_visit(void) {
    if (strstr(p,"navigationKey=")) return true;
    Position start=position();
    bool keyed=false;
    if (web_target && take("if")) {
        skip_line();
        if (indent>start.indent && strstr(p,"navigationKey=")) {
            int child=indent;
            do skip_line(); while (indent>child);
            keyed=indent<start.indent;
        }
    }
    restore(start);
    return keyed;
}

// Screen visibility and row membership differ for a covered tab. Evaluate
// the page's own guards when matching row keys, even while a different
// tab owns the visible nodes. Keep visibility unchanged for event delivery.
static char *membership[MAX_NODES];
static char *member_parent(int parent) {
    if (parent<0) return "1";
    return membership[parent] ? membership[parent] : format("nodes[%d].visible",parent);
}
static void tab_page(int parent,int level,char *visible,char *list) {
    int start=count, before=row_sets_used;
    view(parent,level,visible);
    for (int i=start;i<count;++i) {
        Node *n=&nodes[i];
        if (row_sets_used!=before && n->visible &&
            (n->parent==parent || (n->parent>=0 && membership[n->parent])))
            membership[i]=format("(%s&&(%s))",member_parent(n->parent),n->visible);
        if (n->parent==parent && n->visible)
            n->visible=format("(%s==%s&&(%s))",list,active_stack,n->visible);
    }
}

// Ordinary range and index rows share a render loop without adding
// a list wrapper. Rows still participate in normal layout and scrolling.
static void repeated_indices(int parent,int child,char *item,char *visible,int rows) {
    if (in_repeat) fail("nested repeated projection");
    int before=bound, start=count, initial_buffers=buffers, initial_lists=lists, initial_states=states;
    in_repeat=true;
    bind(item,(Expr){NUMBER,"((double)row)"},false);
    view(parent,child,visible);
    bound=before;
    in_repeat=false;
    int size=count-start, scratch=buffers-initial_buffers;
    if (lists!=initial_lists || states!=initial_states || !size || size>(MAX_NODES-start)/rows)
        fail("invalid index row");
    for (int k=start; k<count; ++k) {
        Node *n=&nodes[k];
        if (n->call || n->submit || n->mask || n->mount || n->release_mask ||
            repeats[k].rows || templates[k].sequence)
            fail("eager index rows must be noninteractive");
    }
    if (initial_buffers+scratch*rows>4096) fail("too many string operations");
    repeats[start]=(Repeat){start,size,rows,scratch};
    count=start+size*rows;
    buffers=initial_buffers+scratch*rows;
}

// A list projects one interactive row at a time. A simple scroll container
// renders a bounded sequence of read-only cells with one generated loop.
static void index_rows(int parent, int level, char *item, Expr sequence, char *visible) {
    need(item);
    int child = block(level), before = bound, start = count;
    char *list = sequence.code;
    if (parent >= 0 && nodes[parent].tag && eq(nodes[parent].tag, "list")) {
        if (parent + 1 != count || templates[parent].sequence) fail("expected a single index template");
        int slot = template_count++;
        bind(item, (Expr){NUMBER, format("windows[%d].row", slot)}, false);
        view(parent, child, format("(%s&&windows[%d].row>=0)", visible, slot));
        if (start == count) fail("empty list template");
        for (int k = start + 1; k < count; ++k)
            if (nodes[k].parent == parent) fail("expected a single list child");
        templates[parent] = (Template){list, count, 512, slot};
    } else {
        repeated_indices(parent,child,item,format("(%s&&row<json_count(%s))",visible,list),64);
        nodes[start].limit_check = list;
    }
    bound = before;
}

// Projected nodes implement press, but full listeners such as pointerdown
// need the ordinary Web host. Unknown properties keep that original path.
static bool projected_attributes(const char *line) {
    static const char *allowed[]={
        "press","testId","id","role","aria-label","aria-pressed","disabled",
        "width","height","min-width","min-height","flex","flex-shrink","padding",
        "font","font-size","font-weight","color","background-color","appearance"
    };
    for (const char *at=line; *at; ++at) {
        if (*at=='/' && at[1]=='/') break;
        if (*at=='"' || *at=='`') {
            char quote=*at;
            while (*++at && *at!=quote) if (*at=='\\' && at[1]) ++at;
            if (!*at) return false;
            continue;
        }
        if (*at!='=' || at[1]=='=' || (at>line && strchr("!<>=",at[-1]))) continue;
        const char *end=at;
        while (end>line && isspace((unsigned char)end[-1])) --end;
        const char *key=end;
        while (key>line && part(key-1)) --key;
        size_t length=(size_t)(end-key);
        bool found=false;
        for (size_t j=0;j<sizeof allowed/sizeof *allowed;++j)
            if (strlen(allowed[j])==length && !strncmp(key,allowed[j],length)) found=true;
        if (!found) return false;
    }
    return true;
}

// A dynamic range can share a parent with ordinary controls. Project only
// primitive rows whose bindings can be evaluated independently on demand.
// Composite and stateful rows keep their existing expansion.
static bool simple_range_row(int level,char *item) {
    Position start=position();
    need(item);
    int child=block(level);
    bool simple=(take("text") || take("box") || take("button")) && projected_attributes(p);
    skip_line();
    if (indent>child && take("text")) {
        simple=simple && projected_attributes(p);
        skip_line();
    }
    simple=simple && indent<child;
    restore(start);
    return simple;
}
static int number_windows, projected_extent;
static bool project_range(int parent,int level,char *item,char *list,char *visible,bool direct,bool numbers) {
    if (parent+1!=count || (direct && !nodes[parent].list_rows)) {
        if (!direct) return false;
        // Ordinary literal ranges use the compact C loop if the node table
        // can hold them. Beyond that, use one bounded projection instead.
        if (digit(*list)) {
            long rows=strtol(list,NULL,10);
            if (rows<=MAX_NODES-count || rows>65536) return false;
        }
        if (!simple_range_row(level,item)) return false;
        if (count==MAX_NODES) fail("too many range templates");
        nodes[count]=(Node){.kind=EX_COLUMN,.parent=parent,.tag="range",.visible=visible};
        parent=count++;
    }
    int slot=template_count++, saved=bound, root=count, before=states;
    in_repeat=true;
    int values=numbers ? number_windows++ : -1;
    char *value=numbers ? format("(windows[%d].row<0 ? 0 : number_rows[%d].items[windows[%d].row])",slot,values,slot)
                        : format("((double)windows[%d].row)",slot);
    bind(item,(Expr){NUMBER,value},false);
    Expr key=look_expression(&nodes[parent].key_reads,true);
    char *text=key.type==NUMBER ? format("decimal(%s,slot_number(%s))",buffer(),key.code)
                                : as(key,STRING);
    view(parent,block(level),format("(%s&&windows[%d].item!=NULL)",visible,slot));
    bound=saved;
    in_repeat=false;
    if (root==count || before!=states) fail("expected a stateless range template");
    for (int j=root+1;j<count;++j)
        if (nodes[j].parent==parent) fail("expected a single range row");
    nodes[root].row_key=format("(windows[%d].item?%s:NULL)",slot,text);
    nodes[root].row_key_type=key.type;
    projected_rows[parent]=true;
    // The row position is in the filtered list. Only the bound value
    // carries the original number, used for both identity and content.
    if (numbers) list=format("(number_rows[%d]=%s).count",values,list);
    templates[parent]=(Template){format("window_indices(&windows[%d],%s)",slot,list),count,-6,slot};
    return true;
}
