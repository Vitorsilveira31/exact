// contract/types/src/posts.rs
#include "types.h"

// posts.rs:16-26
void posts_check_targets(const struct ast_file *file, struct syntax_span_set ambiguous,
                         struct sink_sink *sink) {
    struct posts_targets targets = {};
    EACH (c, file->components)
        posts_view(c->view, &targets);
    EACH (c, file->components) {
        EACH (a, c->actions)
            posts_stmts(a->body, &targets, ambiguous, sink);
    }
}

// posts.rs:27-51
void posts_view(struct ast_node_list nodes, struct posts_targets *out) {
    struct ast_node_ref_list refs = ast_node_walk(nodes);
    EACH (n, refs) {
        const struct ast_node *node = *n;
        if (node->kind != AST_NODE_ELEMENT)
            continue;
        struct slice tag = node->element.tag;
        struct ast_attr_list attrs = node->element.attrs;
        if (slice_is(tag, "iframe")) {
            out->has_frames = true;
            EACH (a, attrs) {
                if (!slice_is(a->name, "id"))
                    continue;
                if (a->value.kind == EXPR_STR)
                    slice_set_add(&out->frames, a->value.str.text);
                else
                    out->dynamic_frames = true;
            }
        }
        EACH (a, attrs) {
            if (!slice_is(a->name, "surface") || !slice_is(tag, "canvas"))
                continue;
            if (a->value.kind == EXPR_IDENT || a->value.kind == EXPR_CALL) {
                struct slice name = a->value.kind == EXPR_IDENT ? a->value.ident.name : a->value.call.name;
                slice_set_add(&out->canvases, name);
            }
        }
    }
}

// posts.rs:52-119
void posts_stmts(struct stmt_list body, const struct posts_targets *targets, struct syntax_span_set ambiguous,
                 struct sink_sink *sink) {
    EACH (s, body) {
        switch (s->kind) {
        case STMT_COMMAND:
            if (slice_is(s->command.name, "sendGameMessage")
                && !syntax_span_set_has(ambiguous, s->command.span)) {
                struct expr_list args = s->command.args;
                bool shaped = args.count >= 3 && args.count <= 4 && args.at[0].kind == EXPR_STR
                              && args.at[1].kind == EXPR_STR && args.at[1].str.text.length > 0;
                if (!shaped) {
                    sink_sink_push(sink, type_error_new(TEXT("type-game-message"),
                                                        TEXT("sendGameMessage needs a literal canvas name, a "
                                                             "literal nonempty topic and a payload, "
                                                             "with an optional string request ID"),
                                                        s->command.span));
                } else if (!slice_set_has(targets->canvases, args.at[0].str.text)) {
                    sink_sink_push(sink, type_error_new(TEXT("type-game-message"),
                                                        format("sendGameMessage names no canvas surface `{}`",
                                                               args.at[0].str.text),
                                                        args.at[0].str.span));
                }
            } else if (slice_is(s->command.name, "postMessage")
                       && !syntax_span_set_has(ambiguous, s->command.span)) {
                struct expr_list args = s->command.args;
                if (args.count < 2 || args.at[1].kind != EXPR_STR) {
                    if (!targets->has_frames)
                        sink_sink_push(sink, type_error_new(TEXT("type-post-message"),
                                                            TEXT("a canvas target is named literally; string "
                                                                 "expressions address iframe ids"),
                                                            s->command.span));
                } else {
                    struct slice target = args.at[1].str.text;
                    bool canvas = slice_set_has(targets->canvases, target);
                    bool frame = slice_set_has(targets->frames, target);
                    if (canvas && frame) {
                        sink_sink_push(sink, type_error_new(TEXT("type-post-message"),
                                                            format("postMessage target `{}` is ambiguous: "
                                                                   "both a canvas surface and an iframe id",
                                                                   target),
                                                            args.at[1].str.span));
                    } else if (!canvas && !frame && !targets->dynamic_frames) {
                        sink_sink_push(
                            sink,
                            type_error_new(
                                TEXT("type-post-message"),
                                format("`postMessage(message, \"{}\")` names no canvas surface or iframe id",
                                       target),
                                args.at[1].str.span));
                    }
                }
            }
            break;
        case STMT_IF:
            posts_stmts(s->if_.then, targets, ambiguous, sink);
            posts_stmts(s->if_.otherwise, targets, ambiguous, sink);
            break;
        case STMT_MATCH:
            posts_stmts(s->match.some.second, targets, ambiguous, sink);
            posts_stmts(s->match.none, targets, ambiguous, sink);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, s->match_arms.arms)
                posts_stmts(arm->body, targets, ambiguous, sink);
            break;
        case STMT_CALL:
            posts_stmts(s->call.body, targets, ambiguous, sink);
            break;
        default:
            break;
        }
    }
}
