// contract/lower/src/tools.rs
#include "lower.h"

static const struct slice SKIPPED_1[] = {
    TEXT("focus"),    TEXT("blur"), TEXT("scrollIntoView"), TEXT("selectText"), TEXT("setSelectionRange"),
    TEXT("fastSeek"), TEXT("load"), TEXT("haptic"),
};
const struct slice_list SKIPPED = {(void *)SKIPPED_1, 8, 0};
static const struct slice RUN_1[] = {
    TEXT("postMessage"), TEXT("sendGameMessage"), TEXT("motion"),          TEXT("stopSounds"),
    TEXT("setSounds"),   TEXT("preventDefault"),  TEXT("stopPropagation"),
};
static const struct slice_list RUN = {(void *)RUN_1, 7, 0};

// The index of the root action named `name`.
static bool tools_action(const struct ast_component *root, struct slice name, size_t *out) {
    for (size_t i = 0; i < root->actions.count; i++)
        if (slice_equal(root->actions.at[i].name, name)) {
            *out = i;
            return true;
        }
    return false;
}

// The index of the root's derive that holds clause `clause` of tool `tool`, if the tool has one.
static struct size_option tools_derive(const struct ast_component *root, struct slice tool,
                                       struct slice clause) {
    struct slice name = tool_derive(tool, clause);
    for (uint32_t i = 0; i < root->derives.count; i++)
        if (slice_equal(root->derives.at[i].name, name))
            return (struct size_option){true, i};
    return (struct size_option){};
}

// The plan's id of a derive found by `tools_derive`.
static struct u32_option tools_plan_derive(const struct lower_lowerer *self, struct size_option derive) {
    return derive.some ? (struct u32_option){true, self->derives.at[derive.value]} : (struct u32_option){};
}

// tools.rs:45-142
bool lower_lowerer_tools(struct lower_lowerer *self, const struct ast_file *file,
                         struct lower_error_list *error) {
    for (uint32_t i = 1; i < file->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        if (c->tools.count) {
            const struct tool *t = &c->tools.at[0];
            *error = error_err_one(
                TEXT("tool-root"),
                format("`tool {}` is in component `{}`: a tool names a root action, so only the root "
                       "component declares one",
                       t->name, c->name),
                t->span);
            return false;
        }
    }
    const struct ast_component *root = self->root;
    for (uint32_t k = 0; k < root->tools.count; k++) {
        const struct tool *t = &root->tools.at[k];
        bool repeated = false;
        for (uint32_t j = 0; j < k && !repeated; j++)
            repeated = slice_equal(root->tools.at[j].name, t->name);
        if (repeated) {
            *error = error_err_one(TEXT("tool-duplicate"), format("`tool {}` is declared twice", t->name),
                                   t->span);
            return false;
        }
        size_t a;
        if (!tools_action(root, t->action.first, &a)) {
            struct slice_list names = {};
            for (uint32_t i = 0; i < root->actions.count; i++)
                if (ast_action_is_authored(&root->actions.at[i]))
                    PUSH(&names, root->actions.at[i].name);
            *error =
                error_err_one(TEXT("tool-action"),
                              format("`tool {}` runs `{}`, which is not an action of the root component; its "
                                     "actions: {}",
                                     t->name, t->action.first, slice_join(names, TEXT(", "))),
                              t->action.second);
            return false;
        }
        const struct slice conditions[] = {TEXT("fails"), TEXT("available")};
        for (size_t c = 0; c < sizeof conditions / sizeof conditions[0]; c++) {
            struct size_option i = tools_derive(root, t->name, conditions[c]);
            if (!i.some)
                continue;
            const struct types_ty *ty = &self->types->components.at[0].derives.at[i.value];
            if (ty->kind != TYPES_TY_BOOL) {
                *error = error_err_one(TEXT("tool-condition-type"),
                                       format("`{} when` of `tool {}` is a condition, a bool; this is `{}`",
                                              conditions[c], t->name, types_ty_text(ty)),
                                       t->span);
                return false;
            }
        }
        struct bool_list seen = {};
        for (uint32_t i = 0; i < root->actions.count; i++)
            PUSH(&seen, false);
        struct slice_syntax_span_pair_list commands = {};
        tools_reach(root, a, &seen, &commands);
        EACH (command, commands) {
            if (slice_list_has(SKIPPED, command->first) || slice_list_has(RUN, command->first)) {
                bool pure = slice_in(command->first, "preventDefault", "stopPropagation");
                if (t->consequence == CONSEQUENCE_READS && slice_list_has(RUN, command->first) && !pure) {
                    *error = error_err_one(
                        TEXT("tool-reads-command"),
                        format("`tool {}` says it `reads`, and its action reaches `{}`, which acts: "
                               "say `writes`",
                               t->name, command->first),
                        command->second);
                    return false;
                }
                continue;
            }
            *error = error_err_one(
                TEXT("tool-command"),
                format("`tool {}` reaches `{}`, which acts in the person's name, waits for them or "
                       "reaches outside the app, and a caller is not the person: write the tool's "
                       "own action without it",
                       t->name, command->first),
                command->second);
            return false;
        }
        struct u32_option returns = tools_plan_derive(self, tools_derive(root, t->name, TEXT("returns")));
        struct u32_option fails = tools_plan_derive(self, tools_derive(root, t->name, TEXT("fails")));
        struct u32_option available = tools_plan_derive(self, tools_derive(root, t->name, TEXT("available")));
        plan_builder_tool(&self->b, t->name, consequence_word(t->consequence),
                          (struct bool_x3){{t->additive, t->idempotent, t->closed}}, t->description,
                          self->actions.at[a], (struct u32_option_x3){{returns, fails, available}});
    }
    return true;
}

// tools.rs:146-155
void tools_reach(const struct ast_component *root, size_t a, struct bool_list *seen,
                 struct slice_syntax_span_pair_list *out) {
    if (seen->at[a])
        return;
    seen->at[a] = true;
    struct size_list next = {};
    tools_walk(root, root->actions.at[a].body, &next, out);
    EACH (b, next)
        tools_reach(root, *b, seen, out);
}

// The mutation named `name`, if the root declares it.
static const struct mutation_decl *tools_mutation(const struct ast_component *root, struct slice name) {
    EACH (m, root->mutations)
        if (slice_equal(m->name, name))
            return m;
    return nullptr;
}

// tools.rs:157-195
void tools_walk(const struct ast_component *root, struct stmt_list body, struct size_list *next,
                struct slice_syntax_span_pair_list *out) {
    EACH (s, body) {
        switch (s->kind) {
        case STMT_COMMAND:
            PUSH(out, ((struct slice_syntax_span_pair){s->command.name, s->command.span}));
            break;
        case STMT_SEND: {
            const struct mutation_decl *m = tools_mutation(root, s->send.target);
            if (m) {
                struct slice_syntax_span_pair_ref_list continuations = mutation_decl_continuations(m);
                EACH (continuation, continuations) {
                    size_t index;
                    if (tools_action(root, (*continuation)->first, &index))
                        PUSH(next, index);
                }
            }
            break;
        }
        case STMT_IF:
            tools_walk(root, s->if_.then, next, out);
            tools_walk(root, s->if_.otherwise, next, out);
            break;
        case STMT_MATCH:
            tools_walk(root, s->match.some.second, next, out);
            tools_walk(root, s->match.none, next, out);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, s->match_arms.arms)
                tools_walk(root, arm->body, next, out);
            break;
        case STMT_CALL: {
            size_t index;
            if (tools_action(root, s->call.action, &index))
                PUSH(next, index);
            tools_walk(root, s->call.body, next, out);
            break;
        }
        case STMT_LET:
        case STMT_ASSIGN:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}
