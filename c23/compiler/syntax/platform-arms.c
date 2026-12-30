// contract/syntax/src/platform_arms.rs
#include "syntax.h"

static bool platform_compares_in(const struct platform *self, struct stmt_list body);
static bool platform_select_files(const struct platform *self, struct ast_file_list *files,
                                  struct slice_list started);
static bool platform_select_component(const struct platform *self, struct ast_component *component,
                                      struct slice_fact_map facts, struct slice_list outside);

// platform_arms.rs:42-55
struct ast_file_option platform_arms_select_platform(const struct ast_file *file, struct slice platform,
                                                     struct slice_list known, struct slice_list started) {
    struct ast_file_ref_list files = {};
    PUSH(&files, file);
    if (!platform_arms_compares_platform(files, platform, known))
        return (struct ast_file_option){};
    struct ast_file_list selected = {};
    PUSH(&selected, ast_file_clone(file));
    if (!platform_arms_select_platform_files(&selected, platform, known, started))
        return (struct ast_file_option){};
    return (struct ast_file_option){true, selected.at[0]};
}

// platform_arms.rs:59-65
bool platform_arms_compares_platform(struct ast_file_ref_list files, struct slice platform,
                                     struct slice_list known) {
    if (!slice_list_has(known, platform))
        return false;
    EACH (file, files)
        if (platform_arms_answered(*file))
            return false;
    struct platform target = {platform, known};
    return platform_compared(&target, files);
}

// platform_arms.rs:69-83
bool platform_arms_select_platform_files(struct ast_file_list *files, struct slice platform,
                                         struct slice_list known, struct slice_list started) {
    struct platform target = {platform, known};
    struct syntax_error error = {};
    EACH (file, *files)
        if (!normalize_vnext_expand_local_fragments(file, &error))
            return false;
    return platform_select_files(&target, files, started);
}

// platform_arms.rs:86-100
struct ast_node_list platform_arms_platform_view(const struct ast_file *file,
                                                 const struct ast_component *root, struct slice platform,
                                                 struct slice_list known) {
    struct platform target = {platform, known};
    struct ast_node_list view = ast_node_list_clone(root->view);
    if (slice_list_has(known, platform) && !platform_arms_answered(file)) {
        struct ast_file_ref_ast_component_ref_pair_list components = {};
        EACH (component, file->components)
            PUSH(&components, {file, component});
        struct slice_fact_map facts =
            platform_known_to(&target, (struct ast_file_ref_ast_component_ref_pair){file, root}, components,
                              (struct slice_fact_map){});
        platform_select(&target, &view, facts);
    }
    return view;
}

// platform_arms.rs:103-120
bool platform_arms_platform_closes(const struct ast_file *file, const struct ast_component *root,
                                   const struct expr *gate, struct slice platform, struct slice_list known) {
    if (!slice_list_has(known, platform) || platform_arms_answered(file))
        return false;
    struct platform target = {platform, known};
    struct ast_file_ref_ast_component_ref_pair_list components = {};
    EACH (component, file->components)
        PUSH(&components, {file, component});
    struct slice_fact_map facts =
        platform_known_to(&target, (struct ast_file_ref_ast_component_ref_pair){file, root}, components,
                          (struct slice_fact_map){});
    struct bool_option settled = platform_settles(&target, gate, facts);
    return settled.some && !settled.value;
}

// platform_arms.rs:123-128
bool platform_arms_answered(const struct ast_file *file) {
    EACH (line, file->uses)
        EACH (name, line->names)
            if (slice_equal(use_name_local(name), PAGE))
                return true;
    EACH (module, file->modules)
        if (slice_equal(module->name, PAGE))
            return true;
    EACH (source, file->sources)
        if (slice_equal(source->name, PAGE))
            return true;
    return false;
}

// platform_arms.rs:131-137
struct slice_fact_map platform_arms_visible(struct slice_fact_map outer, struct binds bound) {
    struct slice_fact_map facts = outer;
    bool shadows = false;
    EACH (name, binds_iter(bound))
        if (slice_fact_map_has(outer, *name)) {
            shadows = true;
            break;
        }
    if (shadows) {
        facts = slice_fact_map_clone(outer);
        RETAIN(entry, &facts, !binds_contains(bound, entry->key));
    }
    return facts;
}

// platform_arms.rs:140-147
const struct ast_component *platform_arms_root(struct ast_file_ref_ast_component_ref_pair_list all) {
    const struct ast_file_ref_ast_component_ref_pair *first = FIRST(all);
    if (!first)
        return nullptr;
    const struct ast_file *file = first->first;
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    if (!vnext || !vnext->app.some)
        return first->second;
    EACH (component, file->components)
        if (slice_equal(component->name, vnext->app.value.root))
            return component;
    return nullptr;
}

// platform_arms.rs:150-155
void platform_arms_named(struct expr_ref_list exprs, struct slice_list *names) {
    EACH (expr, exprs) {
        EACH (walked, expr_walk(*expr)) {
            const struct expr *e = *walked;
            if (e->kind == EXPR_IDENT)
                PUSH(names, e->ident.name);
            else if (e->kind == EXPR_CALL)
                PUSH(names, e->call.name);
        }
    }
}

// The names that the statements of `body` read, call or send, and the actions that a send starts.
static void platform_arms_run_started(struct stmt_list body, const struct ast_component *component,
                                      struct slice_list *names) {
    EACH (stmt, body) {
        if (stmt->kind == STMT_COMMAND)
            PUSH(names, stmt->command.name);
        if (stmt->kind == STMT_SEND) {
            EACH (mutation, component->mutations) {
                if (!slice_equal(mutation->name, stmt->send.target))
                    continue;
                EACH (continuation, mutation_decl_continuations(mutation))
                    PUSH(names, (*continuation)->first);
            }
        }
        platform_arms_named(stmt_exprs(stmt), names);
        EACH (block, stmt_blocks(stmt))
            platform_arms_run_started(*block, component, names);
    }
}

// platform_arms.rs:160-197
struct slice_set platform_arms_started(const struct ast_component *component, struct slice_list outside) {
    struct slice_list names = {};
    EXTEND(&names, outside);
    EACH (node, ast_node_walk(component->view))
        platform_arms_named(ast_node_exprs(*node), &names);
    struct expr_ref_list binding_exprs = {};
    EACH (binding, ast_component_bindings(component))
        PUSH(&binding_exprs, &(*binding)->expr);
    platform_arms_named(binding_exprs, &names);
    EACH (task, component->tasks)
        PUSH(&names, task->timer.second);
    EACH (sequence, component->sequences) {
        if (sequence->ended.some)
            PUSH(&names, sequence->ended.value.first);
    }
    EACH (tool, component->tools)
        PUSH(&names, tool->action.first);
    struct slice_set started = {};
    struct slice *popped;
    while ((popped = POP(&names))) {
        struct slice name = *popped;
        EACH (action, component->actions)
            if (slice_equal(action->name, name) && slice_set_add(&started, action->name))
                platform_arms_run_started(action->body, component, &names);
    }
    return started;
}

// Whether a node of a view or a fragment matches one of the platform's names or compares it.
static bool platform_arms_node_compares(const struct platform *self, const struct ast_node *node) {
    if (node->kind == AST_NODE_MATCH_ARMS) {
        EACH (arm, node->match_arms.arms)
            if (platform_matched(self, &arm->pattern))
                return true;
    }
    EACH (expr, ast_node_exprs(node))
        if (platform_compares(self, *expr))
            return true;
    return false;
}

// platform_arms.rs:201-226
bool platform_compared(const struct platform *self, struct ast_file_ref_list files) {
    struct ast_file_ref_ast_component_ref_pair_list components = {};
    EACH (file, files) {
        EACH (component, (*file)->components)
            PUSH(&components, {*file, component});
        if ((*file)->members.some)
            PUSH(&components, {*file, &(*file)->members.value});
    }
    bool sourced = false;
    EACH (pair, components)
        EACH (resource, pair->second->resources)
            if (slice_equal(resource->source, PAGE))
                sourced = true;
    if (!sourced)
        return false;
    EACH (pair, components)
        EACH (node, ast_node_walk(pair->second->view))
            if (platform_arms_node_compares(self, *node))
                return true;
    EACH (file, files) {
        const struct v_next_syntax *vnext = ast_file_vnext(*file);
        if (!vnext)
            continue;
        EACH (fragment, vnext->fragments)
            EACH (node, ast_node_walk(fragment->value.body))
                if (platform_arms_node_compares(self, *node))
                    return true;
    }
    EACH (pair, components)
        EACH (binding, ast_component_bindings(pair->second))
            if (platform_compares(self, &(*binding)->expr))
                return true;
    EACH (pair, components)
        EACH (action, pair->second->actions)
            if (platform_compares_in(self, action->body))
                return true;
    return false;
}

// platform_arms.rs:228-237
bool platform_compares(const struct platform *self, const struct expr *expr) {
    EACH (walked, expr_walk(expr)) {
        const struct expr *e = *walked;
        if (e->kind != EXPR_BINARY || (e->binary.op != BIN_OP_EQ && e->binary.op != BIN_OP_NE))
            continue;
        const struct expr *sides[] = {e->binary.left, e->binary.right};
        for (uint32_t i = 0; i < 2; i++)
            if (sides[i]->kind == EXPR_STR && platform_names(self, sides[i]->str.text))
                return true;
    }
    return false;
}

// platform_arms.rs:239-249
static bool platform_compares_in(const struct platform *self, struct stmt_list body) {
    EACH (stmt, body) {
        if (stmt->kind == STMT_MATCH_ARMS) {
            EACH (arm, stmt->match_arms.arms)
                if (platform_matched(self, &arm->pattern))
                    return true;
        }
        EACH (expr, stmt_exprs(stmt))
            if (platform_compares(self, *expr))
                return true;
        EACH (block, stmt_blocks(stmt))
            if (platform_compares_in(self, *block))
                return true;
    }
    return false;
}

// platform_arms.rs:251-253
bool platform_matched(const struct platform *self, const struct match_pattern *pattern) {
    if (pattern->kind != MATCH_PATTERN_STR_LITS)
        return false;
    EACH (name, pattern->str_lits)
        if (platform_names(self, *name))
            return true;
    return false;
}

// platform_arms.rs:256-280
// Whether `platform` leaves out something of the program that `files` hold.
static bool platform_select_files(const struct platform *self, struct ast_file_list *files,
                                  struct slice_list started) {
    struct ast_file_ref_ast_component_ref_pair_list components = {};
    EACH (file, *files)
        EACH (component, file->components)
            PUSH(&components, {file, component});
    struct slice_fact_map_list all_facts = platform_facts(self, components);
    struct slice_list all_started = {};
    EXTEND(&all_started, started);
    EACH (file, *files) {
        const struct v_next_syntax *vnext = ast_file_vnext(file);
        if (!vnext)
            continue;
        EACH (scenario, vnext->assert_scenarios)
            EACH (step, scenario->steps)
                if (step->kind == ASSERT_STEP_DO)
                    PUSH(&all_started, step->do_.action);
    }
    bool changed = false;
    uint32_t index = 0;
    EACH (file, *files)
        EACH (component, file->components) {
            struct slice_fact_map facts =
                index < all_facts.count ? all_facts.at[index] : (struct slice_fact_map){};
            index++;
            changed |= facts.count != 0 && platform_select_component(self, component, facts, all_started);
        }
    return changed;
}

// platform_arms.rs:284-309
// Leave out of `component` what the platform never shows or runs. An action that nothing starts
// in the whole component either stays.
static bool platform_select_component(const struct platform *self, struct ast_component *component,
                                      struct slice_fact_map facts, struct slice_list outside) {
    struct slice_set whole = platform_arms_started(component, outside);
    bool changed = false;
    EACH (binding, component->derives)
        changed |= platform_choose(self, &binding->expr, facts, false);
    EACH (binding, component->provides)
        changed |= platform_choose(self, &binding->expr, facts, false);
    EACH (binding, component->exposes)
        changed |= platform_choose(self, &binding->expr, facts, false);
    changed |= platform_select(self, &component->view, facts);
    EACH (action, component->actions) {
        struct slice_fact_map action_facts = slice_fact_map_clone(facts);
        EACH (param, action->params)
            slice_fact_map_remove(&action_facts, param->name, nullptr);
        changed |= platform_run(self, &action->body, action_facts);
    }
    if (changed) {
        struct slice_set left = platform_arms_started(component, outside);
        RETAIN(action, &component->actions,
               slice_set_has(left, action->name) || !slice_set_has(whole, action->name));
    }
    return changed;
}

// platform_arms.rs:311-313
bool platform_names(const struct platform *self, struct slice name) {
    return slice_list_has(self->known, name);
}

// platform_arms.rs:317-339
struct slice_fact_map_list platform_facts(const struct platform *self,
                                          struct ast_file_ref_ast_component_ref_pair_list all) {
    struct slice_fact_map injected = {};
    for (;;) {
        struct slice_fact_map_list facts = {};
        for (uint32_t i = 0; i < all.count; i++)
            PUSH(&facts, platform_known_to(self, all.at[i], all, injected));
        // A name keeps its fact only while every provider that binds it gives that same fact;
        // `seen` records the names that have a provider, `next` the ones that keep one.
        struct slice_set seen = {};
        struct slice_fact_map next = {};
        for (uint32_t i = 0; i < all.count; i++) {
            EACH (binding, ast_component_provider_bindings(all.at[i].second)) {
                struct fact_option fact = platform_fact(self, &(*binding)->expr, facts.at[i]);
                struct slice name = (*binding)->name;
                if (slice_set_add(&seen, name)) {
                    if (fact.some)
                        slice_fact_map_put(&next, name, fact.value);
                } else {
                    struct fact *current = slice_fact_map_get(next, name);
                    if (!(current && fact.some && fact_equal(*current, fact.value)))
                        slice_fact_map_remove(&next, name, nullptr);
                }
            }
        }
        if (slice_fact_map_equal(next, injected))
            return facts;
        injected = next;
    }
}
