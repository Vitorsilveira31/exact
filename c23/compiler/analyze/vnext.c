// contract/analyze/src/vnext.rs
#include "analyze.h"

static const struct slice KNOWN_NAMED_CAPABILITIES_1[] = {
    TEXT("audio"), TEXT("camera"),   TEXT("clipboard"), TEXT("files"),    TEXT("haptics"),
    TEXT("midi"),  TEXT("open-url"), TEXT("share"),     TEXT("wakelock"), TEXT("window"),
};
static const struct slice_list KNOWN_NAMED_CAPABILITIES = {(void *)KNOWN_NAMED_CAPABILITIES_1, 10, 0};

static struct slice_option vnext_command_capability(struct slice name);
static struct slice_option vnext_matching_module(struct slice callee, struct slice_set module_names);
static void vnext_check_stmt_capabilities(
    struct stmt_list stmts, struct slice_set named_caps, struct slice_set module_names, struct slice app_root,
    void (*push_once)(void *context, struct slice, struct syntax_span, struct slice), void *context);

// vnext.rs:27-51
// Map a capability-bearing host command to its required named capability. Purely UI-local
// DOM/focus/dialog commands (`showModal`, `close`, `focus`, `blur`, `preventDefault`,
// `stopPropagation`, `scrollIntoView`, `scrollBy`, `showPopover`, `hidePopover`, `togglePopover`,
// etc.) return `None` (`LLP 1223.002` D4).
static struct slice_option vnext_command_capability(struct slice name) {
    if (slice_in(name, "playSound", "playSounds", "stopSounds", "setSounds"))
        return (struct slice_option){true, TEXT("audio")};
    if (slice_is(name, "copyText"))
        return (struct slice_option){true, TEXT("clipboard")};
    if (slice_in(name, "saveFile", "showOpenFilePicker", "showDirectoryPicker", "showSaveFilePicker",
                 "requestPermission", "showPicker"))
        return (struct slice_option){true, TEXT("files")};
    if (slice_is(name, "haptic"))
        return (struct slice_option){true, TEXT("haptics")};
    if (slice_in(name, "requestMIDIAccess", "sendMIDI"))
        return (struct slice_option){true, TEXT("midi")};
    if (slice_is(name, "openURL"))
        return (struct slice_option){true, TEXT("open-url")};
    if (slice_is(name, "share") || slice_equal(name, SHARE_SEND))
        return (struct slice_option){true, TEXT("share")};
    if (slice_in(name, "openWindow", "setWindowOpacity", "hideWindow", "requestFullscreen", "exitFullscreen",
                 "requestPictureInPicture", "exitPictureInPicture", "openDevTools"))
        return (struct slice_option){true, TEXT("window")};
    return (struct slice_option){};
}

// The closure of `check_capabilities` that records a rejection once per capability and span.
struct vnext_push {
    struct slice_syntax_span_pair_set seen;
    struct analyze_error_list *errors;
};

static void vnext_push_once(void *context, struct slice cap, struct syntax_span span, struct slice message) {
    struct vnext_push *push = context;
    if (slice_syntax_span_pair_set_add(&push->seen, (struct slice_syntax_span_pair){cap, span}))
        PUSH(push->errors, {TEXT("analyze-undeclared-capability"), message, span});
}

// vnext.rs:57-312
void vnext_check_capabilities(const struct ast_file *file, const struct ast_component *expanded_root,
                              struct analyze_error_list *errors) {
    const struct app_decl *app = ast_file_app_decl(file);
    if (!app)
        return;

    struct slice_set http_origins = {};
    struct slice_set named_caps = {};
    bool has_routes = false, has_timers = false, has_storage = false;

    struct slice_set module_names = {};
    EACH (m, file->modules)
        slice_set_add(&module_names, m->name);

    EACH (cap, app->capabilities) {
        switch (cap->kind) {
        case APP_CAPABILITY_HTTP: {
            struct slice norm, why;
            if (url_normalize_http_origin(cap->http.status, &norm, &why)) {
                slice_set_add(&http_origins, norm);
            } else {
                PUSH(errors, {TEXT("analyze-undeclared-capability"),
                              format("`http(\"{}\")` in `app {} uses [...]` is not a valid HTTP origin: {}",
                                     cap->http.status, app->root, why),
                              cap->http.span,
                              {}});
            }
            break;
        }
        case APP_CAPABILITY_ROUTES:
            has_routes = true;
            break;
        case APP_CAPABILITY_TIMERS:
            has_timers = true;
            break;
        case APP_CAPABILITY_STORAGE:
            has_storage = true;
            break;
        case APP_CAPABILITY_NAMED:
            if (!slice_list_has(KNOWN_NAMED_CAPABILITIES, cap->named.name)
                && !slice_set_has(module_names, cap->named.name)) {
                struct slice_list quoted = {};
                EACH (known, KNOWN_NAMED_CAPABILITIES)
                    PUSH(&quoted, format("`{}`", *known));
                PUSH(errors, {TEXT("analyze-unknown-capability"),
                              format("unknown capability `{}` in `app {} uses [...]`: known capabilities are "
                                     "`http(\"origin\")`, `routes`, `timers`, `storage`, {}, or a declared "
                                     "`module` name",
                                     cap->named.name, app->root, slice_join(quoted, TEXT(", "))),
                              cap->named.span,
                              {}});
            } else {
                slice_set_add(&named_caps, cap->named.name);
            }
            break;
        }
    }

    // 1. Check every `source` URL (`Bare` or `Quoted`) via canonical `normalize_http_origin`.
    EACH (source, file->sources) {
        EACH (line, source->lines) {
            if (!slice_is(line->key, "url"))
                continue;
            const struct source_word *first = FIRST(line->words);
            if (!first || (first->kind != SOURCE_WORD_QUOTED && first->kind != SOURCE_WORD_BARE))
                continue;
            struct slice url = first->kind == SOURCE_WORD_QUOTED ? first->quoted : first->bare;
            struct slice norm, why;
            if (url_normalize_http_origin(url, &norm, &why)) {
                if (!slice_set_has(http_origins, norm))
                    PUSH(errors,
                         {TEXT("analyze-undeclared-capability"),
                          format("`source {}` reaches `{}`, which is not permitted by `app {} uses [...]`: "
                                 "add `http(\"{}\")`",
                                 source->name, norm, app->root, norm),
                          line->span,
                          {}});
            } else {
                PUSH(errors,
                     {TEXT("analyze-undeclared-capability"),
                      format(
                          "`source {}` URL `{}` has no static HTTP origin permitted by `app {} uses [...]`: "
                          "{}",
                          source->name, url, app->root, why),
                      line->span,
                      {}});
            }
        }
    }

    // 2. Check `routes`.
    if (file->routes.some && !has_routes)
        PUSH(errors, {TEXT("analyze-undeclared-capability"),
                      format("`routes` requires `routes` in `app {} uses [...]`", app->root),
                      file->routes.value.span,
                      {}});

    // 3. Walk both `file.components` and `expanded_root` (deduplicating by span so lifted
    //    child/imported components are caught without double-reporting root items).
    struct vnext_push push = {.errors = errors};
    for (uint32_t i = 0; i <= file->components.count; i++) {
        const struct ast_component *comp =
            i < file->components.count ? &file->components.at[i] : expanded_root;
        EACH (task, comp->tasks) {
            if ((task->kind == TASK_KIND_EVERY || task->kind == TASK_KIND_AFTER
                 || task->kind == TASK_KIND_FRAME)
                && !has_timers)
                vnext_push_once(
                    &push, TEXT("timers"), task->span,
                    format("`task {}` uses a timer, which requires `timers` in `app {} uses [...]`",
                           task->name, app->root));
        }
        EACH (seq, comp->sequences) {
            if (!has_timers)
                vnext_push_once(
                    &push, TEXT("timers"), seq->span,
                    format("`sequence {}` uses a timer, which requires `timers` in `app {} uses [...]`",
                           seq->name, app->root));
        }
        EACH (p, comp->persist) {
            if (has_storage)
                continue;
            struct slice dial;
            struct slice message =
                slice_strip_prefix(p->name, DIAL_SLOT, &dial)
                    ? format("`persist` on the dial `{}` requires `storage` in `app {} uses [...]`", dial,
                             app->root)
                    : format("`state {} ... persist` requires `storage` in `app {} uses [...]`", p->name,
                             app->root);
            vnext_push_once(&push, TEXT("storage"), p->span, message);
        }
        EACH (r, comp->resources) {
            if (r->keep && !has_storage)
                vnext_push_once(&push, TEXT("storage"), r->span,
                                format("`resource {} ... keep` requires `storage` in `app {} uses [...]`",
                                       r->name, app->root));
            if (slice_is(r->source, "exactMIDI") && !slice_set_has(named_caps, TEXT("midi")))
                vnext_push_once(&push, TEXT("midi"), r->span,
                                format("`exactMIDI()` requires `midi` in `app {} uses [...]`", app->root));
            struct slice_option mod = vnext_matching_module(r->source, module_names);
            if (mod.some && !slice_set_has(named_caps, mod.value))
                vnext_push_once(
                    &push, mod.value, r->span,
                    format("`resource {}` calls module `{}`, which requires `{}` in `app {} uses [...]`",
                           r->name, mod.value, mod.value, app->root));
        }
        EACH (action, comp->actions)
            vnext_check_stmt_capabilities(action->body, named_caps, module_names, app->root, vnext_push_once,
                                          &push);
    }

    // 4. Check `midimessage` handlers in expanded view -> require `midi`.
    if (!slice_set_has(named_caps, TEXT("midi"))) {
        struct ast_node_ref_list nodes = ast_node_walk(expanded_root->view);
        EACH (node, nodes) {
            if ((*node)->kind != AST_NODE_ELEMENT)
                continue;
            EACH (a, (*node)->element.attrs) {
                if (slice_is(a->name, "midimessage"))
                    vnext_push_once(
                        &push, TEXT("midi"), a->span,
                        format("`midimessage=` requires `midi` in `app {} uses [...]`", app->root));
            }
        }
    }

    // 5. Check origin collections -> require `storage`.
    struct collection_decl_list collections = ast_file_collections(file);
    EACH (col, collections) {
        if (!has_storage)
            vnext_push_once(
                &push, TEXT("storage"), col->span,
                format("`collection {}` requires `storage` in `app {} uses [...]`", col->name, app->root));
    }
}

// vnext.rs:314-324
static struct slice_option vnext_matching_module(struct slice callee, struct slice_set module_names) {
    if (slice_set_has(module_names, callee))
        return (struct slice_option){true, callee};
    struct slice prefix;
    if (slice_split_once(callee, TEXT("."), &prefix, NULL) && slice_set_has(module_names, prefix))
        return (struct slice_option){true, prefix};
    return (struct slice_option){};
}

// vnext.rs:326-413
static void vnext_check_stmt_capabilities(
    struct stmt_list stmts, struct slice_set named_caps, struct slice_set module_names, struct slice app_root,
    void (*push_once)(void *context, struct slice, struct syntax_span, struct slice), void *context) {
    EACH (stmt, stmts) {
        switch (stmt->kind) {
        case STMT_COMMAND: {
            struct slice name = stmt->command.name;
            struct slice_option key = vnext_command_capability(name);
            if (!key.some)
                key = vnext_matching_module(name, module_names);
            if (key.some && !slice_set_has(named_caps, key.value))
                push_once(
                    context, key.value, stmt->command.span,
                    format("`{}(...)` requires `{}` in `app {} uses [...]`", name, key.value, app_root));
            break;
        }
        case STMT_SEND: {
            struct slice source = stmt->send.source;
            struct slice_option cap = vnext_command_capability(source);
            if (cap.some) {
                if (!slice_set_has(named_caps, cap.value))
                    push_once(context, cap.value, stmt->send.span,
                              format("`send ... = {}(...)` requires `{}` in `app {} uses [...]`",
                                     slice_trim_start_of(source, TEXT("@")), cap.value, app_root));
            } else {
                struct slice_option mod = vnext_matching_module(source, module_names);
                if (mod.some && !slice_set_has(named_caps, mod.value))
                    push_once(context, mod.value, stmt->send.span,
                              format("`send ... = {}(...)` requires `{}` in `app {} uses [...]`", source,
                                     mod.value, app_root));
            }
            break;
        }
        case STMT_IF:
            vnext_check_stmt_capabilities(stmt->if_.then, named_caps, module_names, app_root, push_once,
                                          context);
            vnext_check_stmt_capabilities(stmt->if_.otherwise, named_caps, module_names, app_root, push_once,
                                          context);
            break;
        case STMT_MATCH:
            vnext_check_stmt_capabilities(stmt->match.some.second, named_caps, module_names, app_root,
                                          push_once, context);
            vnext_check_stmt_capabilities(stmt->match.none, named_caps, module_names, app_root, push_once,
                                          context);
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, stmt->match_arms.arms)
                vnext_check_stmt_capabilities(arm->body, named_caps, module_names, app_root, push_once,
                                              context);
            break;
        case STMT_CALL:
            vnext_check_stmt_capabilities(stmt->call.body, named_caps, module_names, app_root, push_once,
                                          context);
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
