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
        if (in_repeat) fail("nested repeated projection");
        int initial_buffers = buffers, initial_lists = lists;
        in_repeat = true;
        bind(item, (Expr){NUMBER, "row"}, false);
        view(parent, child, format("(%s&&row<json_count(%s))", visible, list));
        in_repeat = false;
        int size = count - start, rows = 64;
        if (lists != initial_lists || !size || size > (MAX_NODES - start) / rows)
            fail("invalid index row");
        for (int k = start; k < count; ++k)
            if (nodes[k].call || nodes[k].submit || nodes[k].mask || templates[k].sequence)
                fail("eager index rows must be noninteractive");
        repeats[start] = (Repeat){start, size, rows, buffers - initial_buffers};
        count = start + size * rows;
        buffers += (rows - 1) * (buffers - initial_buffers);
        if (buffers > 4096) fail("too many string operations");
        nodes[start].limit_check = list;
    }
    bound = before;
}
