// web/src/markup-row.rs. Inspect the authored reads before a provider can replace them with constants.
#include "markdown.h"
#include "drawing.h"
#include "editor.h"
#include "agent-manifest.h"
#include "streams.h"
#include "list-window.h"
#include "routes.h"

struct reader_check {
    struct web_projection *context;
    struct json_list *findings;
    struct slice *error;
    struct u32_set written, delivered;
    bool pages, live, editor;
    struct ast_file **files;
};

static bool row_error(struct reader_check *check, uint32_t site, struct slice reason) {
    *check->error = format("Row Markdown {}; read an ungated baked resource's list field directly or use constant Markdown",
                           reason);
    web_refusal(check->findings, TEXT("web.static-required"), TEXT("finding"), *check->error,
                TEXT("Read an ungated baked resource's list field directly or use constant Markdown"),
                web_node_range(check->context, site), false);
    return false;
}

static bool mutable_error(struct reader_check *check, uint32_t site) {
    *check->error = TEXT("`markup=\"markdown\"` on static web renders at build time from constant text or a static "
                         "`data`/baked resource field; it cannot read mutable state");
    web_refusal(check->findings, TEXT("web.static-required"), TEXT("finding"), *check->error,
                TEXT("Set `\"web_live_markdown\": true` in `app.json` to format text that changes, "
                     "or show it as plain `text` or typed text runs"), web_node_range(check->context, site), false);
    json_set(&check->findings->at[check->findings->count - 1], TEXT("doc"),
             json_text(TEXT("web/DATA.md#preview-a-selected-markdown-document")));
    return false;
}

static void writers(struct reader_check *check, struct u32_set actions) {
    const struct plan *plan = check->context->plan;
    EACH (handler, plan->handlers)
        u32_set_add(&actions, handler->action);
    EACH (use, plan->component_use_actions)
        u32_set_add(&actions, use->target);
    EACH (timer, plan->timers)
        u32_set_add(&actions, timer->action);
    EACH (mutation, plan->mutations) {
        u32_set_add(&check->delivered, mutation->slot);
        if (mutation->then.some)
            u32_set_add(&actions, mutation->then.value);
    }
    EACH (failure, plan->mutation_failures)
        u32_set_add(&actions, failure->action);
    EACH (result, plan_result_actions(plan))
        u32_set_add(&actions, *result);
    EACH (result, plan->route_results)
        if (result->receiver.some && u32_set_has(actions, result->action))
            u32_set_add(&actions, result->receiver.value);
    struct web_tool_list tools = {};
    struct slice ignored;
    if (web_agent_tools(plan, &tools, &ignored))
        EACH (tool, tools)
            u32_set_add(&actions, plan->tools.at[tool->index].action);
    EACH (id, actions) {
        struct writes_range writes = plan_action(plan, *id)->writes;
        for (uint32_t i = 0; i < writes.len; ++i)
            u32_set_add(&check->written, plan_write(plan, writes.start + i)->slot);
    }
    struct u32_option host[] = {plan->router, plan->locale, plan->format};
    for (size_t i = 0; i < sizeof host / sizeof *host; i++)
        if (host[i].some)
            u32_set_add(&check->delivered, host[i].value);
}

struct reader_inputs {
    bool changing, written, row, resource;
};

// A resource's gate or arguments can depend on mutable state through another query.
static struct reader_inputs inputs(const struct reader_check *check, struct plan_code code) {
    const struct plan *plan = check->context->plan;
    struct reader_inputs result = {};
    struct plan_code_list work = {};
    struct u64_set seen = {};
    PUSH(&work, code);
    while (work.count) {
        struct plan_code body = *POP(&work);
        if (!body.len || !u64_set_add(&seen, ((uint64_t)body.offset << 32) | body.len))
            continue;
        EACH (step, bytecode_instructions(plan_code(plan, body))) {
            if (!step->ok)
                continue;
            enum opcode op = step->value.op;
            uint32_t id = step->value.args.at[0];
            if (op == OPCODE_LOAD_SLOT) {
                const struct slots_row *slot = plan_slot(plan, id);
                result.written |= u32_set_has(check->written, id);
                result.changing |= result.written || slot->persist || u32_set_has(check->delivered, id)
                                   || (slot->owner.some && !unsettled_is_literal(plan, plan_code(plan, slot->init)));
            } else if (op == OPCODE_LOAD_DERIVE)
                PUSH(&work, plan_derive(plan, id)->body);
            else if (op == OPCODE_LOAD_ITEM || op == OPCODE_LOAD_INDEX || op == OPCODE_LOAD_BOUND)
                result.row = true;
            struct generated_operand_list operands = opcode_operands(op);
            if (operands.count != 1 || operands.at[0].kind != GENERATED_OPERAND_IDX
                || !slice_is(operands.at[0].idx, "resources"))
                continue;
            result.resource = true;
            const struct resources_row *r = plan_resource(plan, id);
            struct args_range ranges[] = {r->args, r->gate, r->each};
            for (size_t i = 0; i < sizeof ranges / sizeof *ranges; i++)
                for (uint32_t j = 0; j < ranges[i].len; j++)
                    PUSH(&work, plan_arg(plan, ranges[i].start + j)->expr);
            EACH (page, plan->resource_pages)
                if (page->resource == id) {
                    PUSH(&work, page->query_key_expr);
                    PUSH(&work, page->next_expr);
                }
        }
    }
    return result;
}

static bool path(const struct plan *plan, struct plan_code body, struct bytecode_instruction *base,
                 bool *fields) {
    struct bytecode_instruction_bytecode_decode_error_result_list ops = bytecode_instructions(plan_code(plan, body));
    if (ops.count < 2 || !ops.at[0].ok || !ops.at[ops.count - 1].ok
        || ops.at[ops.count - 1].value.op != OPCODE_RETURN)
        return false;
    for (uint32_t i = 1; i + 1 < ops.count; ++i)
        if (!ops.at[i].ok || ops.at[i].value.op != OPCODE_FIELD)
            return false;
    *base = ops.at[0].value;
    *fields = ops.count > 2;
    return true;
}

static bool list_path(const struct plan *plan, struct plan_code body, bool forward,
                      struct bytecode_instruction *base, bool *fields) {
    bool prefix;
    if (!path(plan, body, base, fields))
        return false;
    while (forward && base->op == OPCODE_LOAD_DERIVE) {
        const struct derives_row *derive = plan_derive(plan, base->args.at[0]);
        if (!slice_starts(plan_str(plan, derive->name), TEXT("@argument:")))
            break;
        if (!path(plan, derive->body, base, &prefix))
            return false;
        *fields |= prefix;
    }
    return true;
}

#define NOT_ROW TEXT("text is not a row field path")
#define NOT_KEY TEXT("key is not a row field path; use a field of the Markdown row as the key")
#define EXTRA_NODE TEXT("row has a second node; put it outside the Markdown loop")
#define NOT_DIRECT TEXT("list is not a direct resource field path")

static struct slice written_root(const struct expr *expr) {
    while (expr->kind == EXPR_MEMBER)
        expr = expr->member.base;
    return expr->kind == EXPR_IDENT ? expr->ident.name : (struct slice){};
}

static bool field_of(const struct expr *expr, struct slice name) {
    return expr->kind == EXPR_MEMBER && slice_equal(written_root(expr), name);
}

static bool plain_text(const struct ast_node *node, struct slice var) {
    if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "text")
        || node->element.attrs.count || node->element.children.count || node->element.positional.count != 1)
        return false;
    const struct expr *expr = node->element.positional.at;
    return !var.length || expr->kind == EXPR_STR || field_of(expr, var);
}

static bool plain_list(const struct ast_node *node, struct slice var) {
    if (node->kind != AST_NODE_EACH || !field_of(&node->each.list, var)
        || !field_of(&node->each.key, node->each.var) || !node->each.body.count)
        return false;
    EACH (line, node->each.body)
        if (!plain_text(line, node->each.var))
            return false;
    return true;
}

static bool row_action(const struct ast_node *node, struct slice var) {
    if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "button")
        || node->element.children.count != 1 || !plain_text(node->element.children.at, (struct slice){}))
        return false;
    bool press = false;
    EACH (attr, node->element.attrs) {
        if (slice_in(attr->name, "aria-expanded", "disabled"))
            continue;
        if (press || !slice_is(attr->name, "press") || attr->value.kind != EXPR_CALL
            || attr->value.call.args.count != 1 || !field_of(attr->value.call.args.at, var))
            return false;
        press = true;
    }
    return press;
}

static bool wrapper(const struct ast_node *node) {
    if (node->kind != AST_NODE_ELEMENT || !slice_in(node->element.tag, "column", "row"))
        return false;
    EACH (attr, node->element.attrs)
        if (!slice_in(attr->name, "gap", "padding") || attr->value.kind != EXPR_NUMBER)
            return false;
    return true;
}

// A live resource keeps the original item. It can supply these siblings while
// the reader owns the single marked text, even in mutually exclusive arms.
static const struct ast_node *live_row(struct ast_node_list body, struct slice var) {
    if (body.count == 1 && wrapper(body.at))
        body = body.at->element.children;
    const struct ast_node *text = nullptr;
    EACH (node, body) {
        struct ast_node_list branches[2] = {{node, 1, 1}, {}};
        if (node->kind == AST_NODE_WHEN) {
            branches[0] = node->when.then;
            branches[1] = node->when.otherwise;
        }
        for (unsigned i = 0; i < 2; ++i)
            EACH (child, branches[i]) {
                if (plain_text(child, var) || plain_list(child, var) || row_action(child, var))
                    continue;
                if (text)
                    return nullptr;
                text = child;
            }
    }
    return text;
}

static const struct ast_node *authored_loop(struct reader_check *check, struct syntax_span at,
                                            const struct ast_component **owner) {
    const struct sources_sources *sources = check->context->sources;
    if (!sources || at.source_id >= sources->texts.count)
        return nullptr;
    if (!check->files)
        check->files = allocate(sources->texts.count * sizeof *check->files);
    struct ast_file *file = check->files[at.source_id];
    if (!file) {
        struct syntax_error error;
        file = allocate(sizeof *file);
        if (!parser_parse_source(sources->texts.at[at.source_id], at.source_id, file, &error))
            return nullptr;
        check->files[at.source_id] = file;
    }
    for (uint32_t i = 0; i < file->components.count + file->members.some; ++i) {
        const struct ast_component *component =
            i < file->components.count ? &file->components.at[i] : &file->members.value;
        EACH (node, ast_node_walk(component->view)) {
            struct syntax_span span = ast_node_span(*node);
            if ((*node)->kind == AST_NODE_EACH && span.line == at.line && span.col == at.col) {
                *owner = component;
                return *node;
            }
        }
    }
    return nullptr;
}

// Lowering can inline a component property or a derive into a direct field
// read. The row restriction describes what the author wrote.
static struct slice authored(struct reader_check *check, struct web_markdown_row *row, bool resource) {
    const struct sites *sites = check->context->sites;
    if (!sites || row->site >= sites->nodes.count)
        return NOT_ROW;
    struct syntax_span span = sites->nodes.at[row->site].span;
    const struct ast_component *component;
    const struct ast_node *loop = row->region < sites->region_spans.count
        ? authored_loop(check, sites->region_spans.at[row->region].first, &component) : nullptr;
    if (!loop)
        return TEXT("list has no authored field path");
    struct slice root = written_root(&loop->each.list);
    bool prop = false;
    EACH (param, component->props)
        prop |= slice_equal(root, param->name);
    EACH (param, component->injects)
        prop |= slice_equal(root, param->name);
    if (prop && !check->live)
        return TEXT("list comes from a component property");
    EACH (derive, component->derives)
        if (slice_equal(root, derive->name))
            return format("list comes from derive {}", root);
    if (resource && !prop && (!root.length || loop->each.list.kind != EXPR_MEMBER))
        return NOT_DIRECT;
    if (!field_of(&loop->each.key, loop->each.var))
        return NOT_KEY;
    struct ast_node_list body = loop->each.body;
    const struct ast_node *text = body.count == 1 ? body.at : nullptr;
    if (check->live && span.source_id == loop->each.span.source_id
        && (!text || !syntax_span_equal(ast_node_span(text), span))) {
        text = live_row(body, loop->each.var);
        row->extended = true;
    }
    if (!text)
        return EXTRA_NODE;
    if (text->kind == AST_NODE_WHEN)
        return TEXT("row has a guard; put the guard outside the Markdown loop");
    if (text->kind == AST_NODE_MATCH)
        return TEXT("row has a match; put the match outside the Markdown loop");
    if (text->kind != AST_NODE_ELEMENT || text->element.children.count)
        return EXTRA_NODE;
    if (!slice_is(text->element.tag, "text") || !syntax_span_equal(text->element.span, span)
        || !text->element.positional.count || !field_of(text->element.positional.at, loop->each.var))
        return NOT_ROW;
    return (struct slice){};
}

static struct slice inspect_row(struct reader_check *check, uint32_t site, struct plan_code text,
                                struct web_markdown_row *row) {
    const struct plan *plan = check->context->plan;
    const struct nodes_row *node = &plan->nodes.at[site];
    struct bytecode_instruction base;
    bool fields;
    if (!path(plan, text, &base, &fields) || base.op != OPCODE_LOAD_ITEM || !fields)
        return NOT_ROW;
    struct u32_option arm = node->arm;
    for (uint32_t depth = 0; arm.some && depth < base.args.at[0]; ++depth)
        arm = plan_region(plan, plan_arm(plan, arm.value)->region)->arm;
    if (!arm.some)
        return NOT_ROW;
    row->region = plan_arm(plan, arm.value)->region;
    const struct regions_row *loop = plan_region(plan, row->region);
    if (loop->kind != REGION_KIND_EACH)
        return NOT_ROW;
    for (struct u32_option parent = node->arm; parent.some;) {
        uint32_t index = plan_arm(plan, parent.value)->region;
        const struct regions_row *region = plan_region(plan, index);
        if (region->kind == REGION_KIND_EACH) {
            if (web_window_region(plan, region).active)
                return TEXT("list is windowed");
            if (region != loop && !web_router_row(plan, region))
                return TEXT("list is nested in another loop");
        }
        parent = region->arm;
    }
    if (!list_path(plan, loop->subject, check->live, &base, &fields)) {
        EACH (step, bytecode_instructions(plan_code(plan, loop->subject)))
            if (step->ok && step->value.op == OPCODE_FILTER)
                return TEXT("list passes through a filter");
        return TEXT("list uses a call");
    }
    struct slice reason = authored(check, row, base.op == OPCODE_LOAD_RESOURCE);
    if (reason.length)
        return reason;
    if (sites_handles(plan, node, EVENT_KIND_ATOMPRESS) && !check->live)
        return TEXT("row has `atompress`, which needs `\"web_live_markdown\": true` in app.json");
    if (node->handlers.len)
        return TEXT("row has a handler; attach the handler outside the Markdown loop");
    EACH (binding, sites_node_bindings(plan, node)) {
        if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_TEXT))
            continue;
        struct reader_inputs reads = inputs(check, binding->expr);
        if (!reads.changing && !reads.resource && !reads.row)
            continue;
        if (check->live && bindings_row_is_prop(*binding, GENERATED_PROP_ID_TEST_ID))
            row->extended = true;
        else
            return TEXT("row has a bound property; give the Markdown text constant properties");
    }
    struct bytecode_instruction item;
    bool key;
    if (!path(plan, loop->key, &item, &key) || item.op != OPCODE_LOAD_ITEM || item.args.at[0] || !key)
        return NOT_KEY;
    uint32_t id = base.args.at[0];
    switch (base.op) {
    case OPCODE_LOAD_SLOT:
        return TEXT("list comes from state");
    case OPCODE_LOAD_DERIVE:
        return format("list comes from derive {}", plan_str(plan, plan_derive(plan, id)->name));
    case OPCODE_LOAD_BOUND:
        return TEXT("list comes from a match binding");
    case OPCODE_LOAD_RESOURCE: {
        const struct resources_row *resource = plan_resource(plan, id);
        if (resource->gate.len && !check->live)
            return TEXT("resource has a gate");
        if (!fields)
            return NOT_DIRECT;
        row->extended |= resource->gate.len != 0;
        row->resource = plan_str(plan, resource->name);
        return (struct slice){};
    }
    default:
        return NOT_DIRECT;
    }
}

static bool repeated(const struct plan *plan, struct u32_option arm) {
    while (arm.some) {
        const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
        if (region->kind == REGION_KIND_EACH)
            return true;
        arm = region->arm;
    }
    return false;
}

static bool pages(const struct plan *plan) {
    EACH (route, plan->routes)
        if (route->render == RENDER_POLICY_BUILD && slice_equal(plan_str(plan, route->pages), STATIC_PAGES))
            return true;
    return false;
}

static bool options(struct reader_check *check, struct u32_set *actions) {
    struct web_projection *context = check->context;
    TRY(web_reader_option(context, &check->live, check->error));
    const struct plan *plan = context->plan;
    EACH (node, plan->nodes) {
        struct slice_option kinds = sites_literal_text(plan, node, GENERATED_PROP_ID_ATOMS);
        if (!kinds.some)
            continue;
        uint32_t site = (uint32_t)(node - plan->nodes.at);
        if (!web_editor_site(plan, node) && web_markdown_preview(plan, site)) {
            *check->error = TEXT("A column with `data-markdown-source` needs the source of each paragraph as written. "
                                 "Remove `atoms` from the text in it.");
            return false;
        }
        TRY(web_atom_declarations(context, site, kinds.value, check->error));
    }
    bool styled;
    struct slice rows;
    TRY(web_editor_option(context, &styled, check->error));
    return web_stream_targets(context, actions, &rows, check->error);
}

bool web_markdown_inspect(struct web_projection *context, struct web_markdown_rows *rows,
                          struct json_list *findings, struct slice *error) {
    const struct plan *plan = context->plan;
    struct reader_check check = {.context = context, .error = error, .findings = findings};
    struct u32_set actions = {};
    if (!options(&check, &actions)) {
        web_refusal(findings, TEXT("web.input-invalid"), TEXT("finding"), *error,
                    TEXT("Check the event_streams and web_live_markdown declarations in app.json"), json_null(), false);
        return false;
    }
    if (!core_plan_binds_property(plan, GENERATED_PROP_ID_MARKUP))
        return true;
    check.pages = pages(plan);
    check.live &= !check.pages;
    check.editor = web_editor_enabled(plan);
    writers(&check, actions);
    EACH (node, plan->nodes) {
        struct slice_option markup = sites_literal_text(plan, node, GENERATED_PROP_ID_MARKUP);
        if (!markup.some || !slice_is(markup.value, "markdown") || web_editor_site(plan, node))
            continue;
        struct plan_code text = {}, faces = {};
        EACH (binding, sites_node_bindings(plan, node)) {
            if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_TEXT))
                text = binding->expr;
            if (bindings_row_is_prop(*binding, GENERATED_PROP_ID_ATOM_FACES))
                faces = binding->expr;
        }
        if (!text.len)
            continue;
        struct reader_inputs source = inputs(&check, text), labels = inputs(&check, faces);
        bool fixed_faces = !labels.changing && !labels.row && !labels.resource;
        if (fixed_faces && !source.changing && !source.row && !source.resource)
            continue;
        uint32_t site = (uint32_t)(node - plan->nodes.at);
        struct web_markdown_row row = {.site = site};
        struct slice reason = inspect_row(&check, site, text, &row);
        if (!reason.length) {
            PUSH(rows, row);
            continue;
        }
        bool independent = !(source.row || labels.row) || !repeated(plan, node->arm);
        if (check.live && (independent || check.editor || sites_literal_text(plan, node, GENERATED_PROP_ID_ATOMS).some))
            continue;
        // A settled build-time document supplies its own route values. State
        // written by an action still requires a live reader in that document.
        if (check.pages && !source.written && !labels.written)
            continue;
        if (independent && slice_equal(reason, NOT_ROW) && (!fixed_faces || source.changing))
            return mutable_error(&check, site);
        return row_error(&check, site, reason);
    }
    return true;
}

bool web_markdown_answers(struct web_projection *context, struct web_markdown_rows rows,
                          struct json_list *findings, struct slice *error) {
    if (!rows.count)
        return true;
    struct reader_check check = {.context = context, .error = error, .findings = findings};
    const struct plan *plan = context->plan;
    bool live;
    TRY(web_reader_option(context, &live, error));
    live &= !pages(plan);
    EACH (row, rows) {
        struct bytecode_instruction base;
        bool fields;
        bool baked = list_path(plan, plan_region(plan, row->region)->subject, true, &base, &fields)
                     && base.op == OPCODE_LOAD_DERIVE
                     && slice_equal(plan_str(plan, plan_derive(plan, base.args.at[0])->name), row->resource);
        if (baked && row->extended)
            return row_error(&check, row->site, TEXT("extended row needs a live resource"));
        if (!baked && !live)
            return row_error(&check, row->site, TEXT("resource answer is not baked"));
    }
    return true;
}
