// contract/cli/src/modules.rs
#include "driver.h"

static struct slice known_repair_name(const struct known *self, struct syntax_span span,
                                      const struct module_decl *module);

// modules.rs:34-44
// A repair needs a call the author can write in this file. If several aliases name one
// declaration, pick a stable spelling from the scope.
static struct slice known_repair_name(const struct known *self, struct syntax_span span,
                                      const struct module_decl *module) {
    struct slice best = {};
    bool found = false;
    if (span.source_id < self->scopes.count) {
        EACH (e, self->scopes.at[span.source_id].names) {
            if (e->key.first == SCOPE_KIND_CALL && slice_equal(e->value, module->name)) {
                if (!found || slice_compare(e->key.second, best) < 0) {
                    best = e->key.second;
                    found = true;
                }
            }
        }
    }
    return found ? best : module->declared;
}

// modules.rs:50-187
bool modules_desugar(struct ast_file *file, struct syntax_scope_scope_list scopes, bool provider,
                     struct compile_error_list *error) {
    if (!file->modules.count)
        return true;
    struct slice_module_decl_map modules = {};
    EACH (m, file->modules)
        slice_module_decl_map_put(&modules, m->name, module_decl_clone(m));
    struct compile_error_list errors = {};
    shader_name_surfaces(file, &errors);
    modules_declare(file, modules, &errors);
    struct slice_set text_only = {};
    EACH (m, file->modules) {
        bool writes = slice_equal(m->package, CLIPBOARD_PACKAGE_ID) && slice_equal(m->declared, WRITE_TEXT);
        if (writes) {
            bool passed = false;
            EACH (option, CLIPBOARD_OPTIONS)
                if (local_passes(m->substitute, *option)) {
                    passed = true;
                    break;
                }
            if (!provider || !passed) {
                // Keep the host command's one-field record. When the author supplied an option,
                // type-check the full input before projecting its text, even on hosts that ignore it.
                if (passed) {
                    PUSH(&file->shapes, ((struct ast_shape_decl){
                                            .name = modules_clipboard_input(m),
                                            .fields = ast_field_list_clone(m->options),
                                            .span = m->span,
                                        }));
                    slice_set_add(&text_only, m->name);
                }
                RETAIN(f, &m->options, !slice_list_has(CLIPBOARD_OPTIONS, f->name));
                m->substitute = local_without_clipboard_options(m->substitute);
                if (!passed)
                    slice_module_decl_map_put(&modules, m->name, module_decl_clone(m));
            }
        }
        struct ast_shape_decl_list records = modules_records(m);
        EXTEND(&file->shapes, records);
    }
    struct slice_ast_shape_decl_map shapes = {};
    EACH (s, file->shapes)
        slice_ast_shape_decl_map_put(&shapes, s->name, ast_shape_decl_clone(s));
    struct slice_slice_pair_field_default_map field_defaults = {};
    const struct v_next_syntax *vnext = name_spans_vnext(&file->names);
    if (vnext)
        field_defaults = slice_slice_pair_field_default_map_clone(vnext->field_defaults);
    struct known surfaces = {
        .scopes = scopes,
        .surfaces = modules_surfaces(file),
        .shapes = shapes,
        .field_defaults = field_defaults,
        .text_only = text_only,
    };
    shape_schema_tool_inputs(file, surfaces.shapes, surfaces.field_defaults);
    EACH (c, file->components) {
        EACH (r, c->resources) {
            if (r->placeholder.some && slice_module_decl_map_has(modules, r->placeholder.value.source))
                PUSH(&errors,
                     modules_error(
                         TEXT("contract-module-placeholder"),
                         format("`{}` is answered on the device, never at build: write `else empty()`",
                                r->placeholder.value.source),
                         r->placeholder.value.span));
            struct module_decl *m = slice_module_decl_map_get(modules, r->source);
            if (!m)
                continue;
            if (m->kind == MODULE_DECL_MODULE_KIND_EVENT || m->kind == MODULE_DECL_MODULE_KIND_SURFACE) {
                PUSH(&errors, modules_event_kind(m, r->span));
                continue;
            }
            if (m->kind == MODULE_DECL_MODULE_KIND_SEND) {
                PUSH(&errors,
                     modules_error(TEXT("contract-module-kind"),
                                   format("`{}` is a send of `{}`: a mutation sends it, `send m = {}(…)`",
                                          m->declared, m->package, known_repair_name(&surfaces, r->span, m)),
                                   r->span));
                continue;
            }
            // Every schema stream: a native target renames its package to `local/…` after this pass.
            if (m->live && slice_starts(m->request, TEXT("schema:")) && (r->pages.some || r->each.some)) {
                PUSH(&errors, modules_error(TEXT("contract-module-kind"),
                                            format("`{}` is a stream. Use a `read` for `pages` or `for`, or "
                                                   "subscribe once without either clause.",
                                                   known_repair_name(&surfaces, r->span, m)),
                                            r->span));
                continue;
            }
            modules_check_answers(m, r->args, &r->shape, r->name, r->span, &errors);
            if (r->identity.some)
                PUSH(&errors, modules_error(TEXT("contract-module-with"),
                                            format("`{}` takes no `with` context", m->declared), r->span));
            struct compile_error_list refused = {};
            struct expr_list rewritten = {};
            if (modules_call(m, TAKE(&r->args), r->span, &surfaces, &rewritten, &refused))
                r->args = rewritten;
            else
                EXTEND(&errors, refused);
        }
        struct slice_type_expr_map shapes_of = {};
        EACH (mu, c->mutations)
            slice_type_expr_map_put(&shapes_of, mu->name, type_expr_clone(&mu->shape));
        EACH (a, c->actions)
            modules_stmts(&a->body, modules, shapes_of, &surfaces, &errors);
    }
    module_events_bind(file, scopes, &errors);
    modules_agent_states(file, &errors);
    if (errors.count) {
        *error = errors;
        return false;
    }
    return true;
}

// modules.rs:189-294
void modules_stmts(struct stmt_list *body, struct slice_module_decl_map modules,
                   struct slice_type_expr_map shapes, const struct known *surfaces,
                   struct compile_error_list *errors) {
    EACH (stmt, *body) {
        switch (stmt->kind) {
        case STMT_SEND: {
            struct module_decl *m = slice_module_decl_map_get(modules, stmt->send.source);
            if (!m)
                continue;
            if (m->kind == MODULE_DECL_MODULE_KIND_EVENT || m->kind == MODULE_DECL_MODULE_KIND_SURFACE) {
                PUSH(errors, modules_event_kind(m, stmt->send.span));
                continue;
            }
            if (m->kind == MODULE_DECL_MODULE_KIND_SEND && !m->answers.some) {
                PUSH(errors,
                     modules_error(TEXT("contract-module-answers"),
                                   format("`{}` answers nothing: call it as a statement, `{}(…)`",
                                          m->declared, known_repair_name(surfaces, stmt->send.span, m)),
                                   stmt->send.span));
                continue;
            }
            if (m->kind == MODULE_DECL_MODULE_KIND_SOURCE) {
                PUSH(errors,
                     modules_error(
                         TEXT("contract-module-kind"),
                         format(
                             "`{}` is a source of `{}`: a resource reads it, `resource r = {}(…) as shape …`",
                             m->declared, m->package, known_repair_name(surfaces, stmt->send.span, m)),
                         stmt->send.span));
                continue;
            }
            struct type_expr *shape = slice_type_expr_map_get(shapes, stmt->send.target);
            if (shape)
                modules_check_answers(m, stmt->send.args, shape, stmt->send.target, stmt->send.span, errors);
            struct compile_error_list refused = {};
            struct expr_list rewritten = {};
            if (modules_call(m, TAKE(&stmt->send.args), stmt->send.span, surfaces, &rewritten, &refused))
                stmt->send.args = rewritten;
            else
                EXTEND(errors, refused);
            break;
        }
        case STMT_COMMAND: {
            struct module_decl *m = slice_module_decl_map_get(modules, stmt->command.name);
            if (!m)
                continue;
            struct slice_option refusal = {};
            switch (m->kind) {
            case MODULE_DECL_MODULE_KIND_SEND:
                if (m->answers.some)
                    refusal = (struct slice_option){
                        true, format("`{}` answers: a mutation sends it, `send m = {}(…)`", m->declared,
                                     known_repair_name(surfaces, stmt->command.span, m))};
                break;
            case MODULE_DECL_MODULE_KIND_SOURCE:
                refusal = (struct slice_option){
                    true,
                    format("`{}` is a source of `{}`: a resource reads it, `resource r = {}(…) as shape …`",
                           m->declared, m->package, known_repair_name(surfaces, stmt->command.span, m))};
                break;
            case MODULE_DECL_MODULE_KIND_EVENT:
            case MODULE_DECL_MODULE_KIND_SURFACE:
                PUSH(errors, modules_event_kind(m, stmt->command.span));
                continue;
            }
            if (refusal.some) {
                PUSH(errors, modules_error(TEXT("contract-module-kind"), refusal.value, stmt->command.span));
                continue;
            }
            struct compile_error_list refused = {};
            struct expr_list rewritten = {};
            if (modules_call(m, TAKE(&stmt->command.args), stmt->command.span, surfaces, &rewritten,
                             &refused))
                stmt->command.args = rewritten;
            else
                EXTEND(errors, refused);
            break;
        }
        case STMT_IF:
            modules_stmts(&stmt->if_.then, modules, shapes, surfaces, errors);
            modules_stmts(&stmt->if_.otherwise, modules, shapes, surfaces, errors);
            break;
        case STMT_MATCH:
            modules_stmts(&stmt->match.some.second, modules, shapes, surfaces, errors);
            modules_stmts(&stmt->match.none, modules, shapes, surfaces, errors);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                modules_stmts(&arm->body, modules, shapes, surfaces, errors);
            break;
        case STMT_CALL:
            modules_stmts(&stmt->call.body, modules, shapes, surfaces, errors);
            break;
        case STMT_LET:
        case STMT_ASSIGN:
        case STMT_REFRESH:
        case STMT_MORE:
        case STMT_RETRY:
            break;
        }
    }
}

// modules.rs:298-330
struct ast_shape_decl_list modules_records(const struct module_decl *m) {
    struct ast_shape_decl_list out = {};
    if (modules_takes_nothing(m) || m->kind == MODULE_DECL_MODULE_KIND_EVENT)
        return out;
    struct ast_field_list fields = ast_field_list_clone(m->options);
    EACH (w, m->words) {
        struct slice shape = modules_words_record(m, w->platform);
        struct type_expr *named = BOX(((struct type_expr){TYPE_EXPR_NAMED, .named = {shape, m->span}}));
        PUSH(&fields, ((struct ast_field){
                          .name = w->platform,
                          .ty = {TYPE_EXPR_OPTION, .option = {named, m->span}},
                          .span = m->span,
                      }));
        struct ast_field_list words = {};
        EACH (f, w->words)
            PUSH(&words, ((struct ast_field){
                             .name = f->name,
                             .ty = {TYPE_EXPR_OPTION, .option = {BOX(type_expr_clone(&f->ty)), f->span}},
                             .span = f->span,
                         }));
        PUSH(&out, ((struct ast_shape_decl){.name = shape, .fields = words, .span = m->span}));
    }
    PUSH(&out, ((struct ast_shape_decl){
                   .name = modules_options_record(m),
                   .fields = fields,
                   .span = m->span,
               }));
    return out;
}

// modules.rs:332-334
bool modules_takes_nothing(const struct module_decl *m) {
    return m->options.count == 0 && m->words.count == 0;
}

// modules.rs:336-338
struct slice modules_clipboard_input(const struct module_decl *m) {
    return format("{}__input", m->name);
}

// modules.rs:340-342
struct slice modules_options_record(const struct module_decl *m) {
    return format("{}__options", m->name);
}

// modules.rs:344-346
struct slice modules_words_record(const struct module_decl *m, struct slice platform) {
    return format("{}__{}", m->name, platform);
}
