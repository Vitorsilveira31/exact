// Compile one entry through the same session and target admission as contract/cli.
#include "driver/driver.h"
#include "selection/queries.h"
#include "selection/assets.h"
#include "selection/module-install.h"
#include "selection/check.h"
#include "selection/contract-test.h"
#include "driver/scrolling.h"
#include "driver/fixed-answers.h"
#include "web/cli.h"
#include "selection/cli-builtin.h"
#include "selection/session-serve.h"
#if EXACT_MACOS_STAGE
#include "macos/macos.h"
#endif
#include <stdio.h>

// contract/cli/src/manifest/auth.rs
static struct slice account_refusal(struct slice target, const struct plan *plan,
                                    const struct source_map *map) {
    struct json manifest = map->sources && map->sources->manifest.some
                               ? map->sources->manifest.value.json
                               : json_object();
    struct json auth = json_member(&manifest, TEXT("auth"));
    struct json kind = json_member(&auth, TEXT("kind"));
    bool password = kind.kind == JSON_STRING && slice_is(kind.string, "password");
    bool browser = kind.kind == JSON_STRING && slice_is(kind.string, "oauth2-pkce");
    struct slice why = {};
    if (password)
        why = format("app.json auth.kind `password` is not yet supported on `{}`. It signs in on Linux. "
                     "Here, sign in through the browser with `oauth2-pkce` where the target supports it", target);
    if (!slice_is(target, "web"))
        return why;
    struct web_auth_option web = {};
    struct slice error = {};
    if (auth_web_auth(&manifest, &web, &error)) {
        if (web.some)
            return (struct slice){};
    } else if (password || browser)
        return format("{}. Give `auth.web` paths on the account origin, such as `/auth/session`", error);
    if (!password) {
        struct slice_option call = plan_account_call(plan);
        if (!browser && !call.some)
            return (struct slice){};
        why = format("`{}`: account sign-in is not yet supported on the web target",
                     browser ? TEXT("auth") : call.value);
    }
    return format("{}. Add `auth.web` with kind `cookie-session` and same-origin `session`, `signIn` and "
                  "`signOut` paths, remove the account declaration, or build for a native host", why);
}

// A standalone Contract build has no host to open an origin collection.
static bool standalone(void *context, struct compile_cx *cx, struct port_compiled *out,
                       struct compile_error_list *error) {
    const struct slice *path = context;
    TRY(collection_compile_in(cx, *path, (struct capture_sites){.kind = CAPTURE_SITES_ADMISSION},
                              false, cx->page_target, out, error));
    if (out->kind != PORT_COMPILED_ORDINARY || !cx->page_target.some)
        return true;
    const struct plan *plan = &out->ordinary.first;
    const struct source_map *map = &out->ordinary.second;
    for (;;) {
        struct slice why = account_refusal(cx->page_target.value, plan, map);
        if (why.length) {
            PUSH(error, {.pass = TEXT("target"), .id = TEXT("target-account-unsupported"),
                         .message = why, .file = {true, *path}});
            return false;
        }
        const struct plan_source_map_pair *entry = source_map_unpruned(map);
        if (!entry)
            break;
        plan = &entry->first;
        map = &entry->second;
    }
    return true;
}

static bool write_plan(struct slice target, struct slice path, struct slice output, bool host) {
    struct compile_session session = compile_session_for_target((struct slice_option){true, target});
    struct port_compiled compiled = {};
    struct compile_error_list errors = {};
    bool ok = host ? compile_session_compile_path_ported_for_target(&session, path, target, &compiled, &errors)
                   : compile_session_with_cx_port_compiled_compile_error_list_result(
                         &session, standalone, &path, &compiled, &errors);
    if (!ok) {
        EACH (e, errors) {
            struct slice file = e->file.some ? e->file.value : path;
            print_error(format("{}:{}:{} [{}] {}\n", file, e->span.line, e->span.col, e->id, e->message));
        }
        return false;
    }
    if (compiled.kind == PORT_COMPILED_ORDINARY) {
        struct slice problem = {};
        if (host && !select_fixed_answers(target, &compiled.ordinary.first, &compiled.ordinary.second, &problem)) {
            print_error(format("{}: {}\n", path, problem));
            return false;
        }
        select_native_scroll_views(target, &compiled.ordinary.first, &compiled.ordinary.second, host);
    }
    struct u8_list bytes = compiled.kind == PORT_COMPILED_COLLECTION ? compiled.collection.envelope
                                                                     : plan_encode(&compiled.ordinary.first);
    struct file_error error = {};
    if (!file_write(output, bytes, &error)) {
        print_error(format("{}: {}\n", output, error.text));
        return false;
    }
    return true;
}

int main(int argc, char **argv) {
    if (argc >= 2 && slice_is(slice_of(argv[1]), "--session")) {
        if (argc < 4) {
            print(TEXT("usage: exact --session <app> <dir>\n"));
            return 2;
        }
        if (argc >= 5 && slice_is(slice_of(argv[4]), "verify-replay"))
            return session_serve_replay(slice_of(argv[2]), slice_of(argv[3]));
        bool deferred = argc >= 5
                        && (slice_is(slice_of(argv[4]), "web")
                            || slice_is(slice_of(argv[4]), "verify")
                            || slice_is(slice_of(argv[4]), "ios"));
        return session_serve_main(slice_of(argv[2]), slice_of(argv[3]), deferred);
    }
    if (cli_builtin_wants(argc, argv))
        return cli_builtin_run(argc, argv);
    bool game = argc >= 4 && slice_is(slice_of(argv[1]), "site-game");
    bool site = game || (argc >= 4 && slice_is(slice_of(argv[1]), "site"));
    bool record = false, report = false, development = false;
    for (int i = 2; site && i < argc - 2; i++) {
        if (!record && slice_is(slice_of(argv[i]), "--record"))
            record = true;
        else if (!report && slice_is(slice_of(argv[i]), "--json"))
            report = true;
        else if (game && !development && slice_is(slice_of(argv[i]), "--dev"))
            development = true;
        else
            site = false;
    }
    bool plan = argc == 5 && slice_is(slice_of(argv[1]), "plan")
                && slice_in(slice_of(argv[2]), "ios", "macos", "android", "linux", "windows", "web");
#if EXACT_MACOS_STAGE
    if (argc == 4 && slice_is(slice_of(argv[1]), "macos-stage")) {
        struct arena *arena = arena_begin();
        struct slice name = {}, error = {};
        bool ok = macos_compile_stage(slice_of(argv[2]), slice_of(argv[3]), &name, &error);
        if (ok)
            print(format("{}\n", name));
        else
            print_error(format("{}\n", error));
        arena_end(arena);
        return ok ? 0 : 1;
    }
#endif
    bool build = argc == 7 && slice_is(slice_of(argv[1]), "build") && slice_is(slice_of(argv[3]), "--target")
                 && slice_in(slice_of(argv[4]), "ios", "android", "web") && slice_is(slice_of(argv[5]), "-o");
    bool select = argc >= 4 && slice_is(slice_of(argv[1]), "select");
    bool mobile = argc >= 4 && slice_is(slice_of(argv[1]), "mobile");
    if (argc >= 2 && slice_is(slice_of(argv[1]), "test")) {
        struct arena *arena = arena_begin();
        int status = contract_test_cli(argc - 2, argv + 2);
        arena_end(arena);
        return status;
    }
#ifndef _WIN32
    if (argc >= 3 && slice_is(slice_of(argv[1]), "module") && slice_is(slice_of(argv[2]), "install")) {
        struct arena *arena = arena_begin();
        int status = module_install(argc - 3, argv + 3);
        arena_end(arena);
        return status;
    }
#endif
    bool static_web = argc >= 2 && slice_is(slice_of(argv[1]), "--static-web");
    bool check = argc >= 2 && slice_is(slice_of(argv[1]), "check");
    if (!static_web && !site && !plan && !build && !select && !mobile && !check) {
        fputs("usage: exact-c plan <ios|macos|android|linux|windows|web> <app.contract> <output>\n"
              "       exact-c build <app.contract> --target <ios|android|web> -o <output>\n"
              "       exact-c select <query>... <app.plan> | --font-stacks <app.plan> <output>\n"
              "       exact-c mobile <operation> <input> [arguments...]\n"
#ifndef _WIN32
              "       exact-c module install <provider> [--app <directory>] [--json]\n"
#endif
              "       exact-c check [host] [app.contract] [--stdin [--stdin-as path]] [--strict] [--json]\n"
              "       exact-c test [--target <platform>] [app-directory|file.test.contract]... [--json]\n"
              "       exact-c --static-web build <app-directory> --out <directory> [--json] [--dev]\n"
              "       exact-c site [--record] [--json] <app.contract> <directory>\n"
              "       exact-c site-game [--dev] [--record] [--json] <app.contract> <directory>\n"
#if EXACT_MACOS_STAGE
              "       exact-c macos-stage <app.contract> <new-Contents-directory>\n"
#endif
              ,
              stderr);
        return 2;
    }
    struct arena *arena = arena_begin();
    int status;
    if (static_web)
        status = web_cli(argc - 2, argv + 2);
    else if (check)
        status = check_contract(argc - 2, argv + 2);
    else if (mobile)
        status = assets_run(argc - 2, argv + 2);
    else if (select)
        status = selection_run(argc - 2, argv + 2);
    else if (site)
        status = web_cli_site(slice_of(argv[argc - 2]), slice_of(argv[argc - 1]), record, report, game, development);
    else if (build)
        status = write_plan(slice_of(argv[4]), slice_of(argv[2]), slice_of(argv[6]), false) ? 0 : 1;
    else
        status = write_plan(slice_of(argv[2]), slice_of(argv[3]), slice_of(argv[4]), true) ? 0 : 1;
    arena_end(arena);
    return status;
}
