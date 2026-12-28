// Gates, keys and computed delays are sampled at commits. They cannot
// observe a moving clock, even through a derive or function.
static Expr task_input(Task *t,bool delay) {
    int interval=0;
    int *reads=delay ? &interval : &t->reads;
    Expr value=look_expression(reads,true);
    if (reads_clock(*reads))
        fail("[%s] task '%s' reads performanceNow() in its %s",
             delay ? "analyze-task-delay-clock" : "analyze-task-gate-clock",
             t->name,delay ? "delay" : "gate or key");
    return value;
}

// One bit per task. The action graph propagates these writes to callers
// after resolving forward references and scoped callback bindings.
static void collect_change_inputs(void) {
    for (int i=0;i<task_count;++i) if (tasks[i].change) {
        for (int k=0;k<task_write_count;++k) {
            struct TaskWrite w=task_writes[k];
            if (reads_name(tasks[i].reads,w.name)) changes[w.owner]|=1ULL<<i;
        }
    }
}

static void check_change_cycles(void) {
    unsigned long long edges[64]={0};
    for (int i=0;i<task_count;++i) {
        Task *t=&tasks[i];
        if (!t->change) continue;
        Action *action=t->action ? &actions[t->action-1] : forwards[t->forward].callee;
        edges[i]=changes[action-actions];
    }
    // Compute transitive closure. A task on its own row retriggers itself.
    for (int k=0;k<task_count;++k)
        for (int i=0;i<task_count;++i)
            if (edges[i] & (1ULL<<k)) edges[i]|=edges[k];
    for (int i=0;i<task_count;++i) if (edges[i] & (1ULL<<i)) {
        line=tasks[i].line;
        path=tasks[i].file;
        fail("[analyze-change-cycle] change task '%s' can update its own gate or key",tasks[i].name);
    }
}
