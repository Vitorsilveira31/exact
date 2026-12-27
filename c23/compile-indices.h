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
