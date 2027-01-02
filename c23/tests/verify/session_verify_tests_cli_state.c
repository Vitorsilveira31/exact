// session/verify/tests/cli.rs: routes, timers, termination, and state preservation.
#include "session_verify_tests_cli.h"
#include "session_verify_tests_cli_support.h"

static bool session_verify_tests_cli_state_drop(struct session_verify_tests_cli_app app,
                                                bool result) {
    return app.live && session_verify_tests_cli_remove(app.path) && result;
}

static bool session_verify_tests_cli_state_url_context_lost(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/url-context-lost"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    const struct json *claim = session_verify_tests_cli_claim(&receipt, TEXT("urls"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    struct json witness = claim ? json_member(claim, TEXT("counterexample")) : json_null();
    struct json inputs = json_member(&witness, TEXT("inputs"));
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("false"))
              && inputs.kind == JSON_ARRAY && inputs.array.count == 2
              && slice_is(inputs.array.at[1].string, "press show");
    return session_verify_tests_cli_state_drop(app, ok);
}

static bool session_verify_tests_cli_state_url_round_trip(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/url-round-trip"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 2);
    const struct json *claim = session_verify_tests_cli_claim(&receipt, TEXT("urls"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    struct json evidence = claim ? json_member(claim, TEXT("evidence")) : json_null();
    struct json kind = json_member(&evidence, TEXT("kind"));
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("held"))
              && session_verify_tests_cli_is(&kind, TEXT("tested"));
    return session_verify_tests_cli_state_drop(app, ok);
}

static bool session_verify_tests_cli_state_verify_does_not_move_routed_session(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../apps/web-fixture/routes"));
    if (!app.live)
        return false;
    struct slice_list open_args = {};
    PUSH(&open_args, TEXT("open"));
    PUSH(&open_args, TEXT("/items/1"));
    PUSH(&open_args, TEXT("--json"));
    struct cli_outcome opened = session_verify_tests_cli_command(app.path, open_args);
    struct json before = json_member(&opened.result, TEXT("checkpoint"));
    struct cli_outcome walked = session_verify_tests_cli_run(app.path, 2);
    struct slice_list checkpoint_args = {};
    PUSH(&checkpoint_args, TEXT("checkpoint"));
    PUSH(&checkpoint_args, TEXT("--json"));
    struct cli_outcome checkpoint = session_verify_tests_cli_command(app.path, checkpoint_args);
    struct json after = json_member(&checkpoint.result, TEXT("checkpoint"));
    struct slice_list close_args = {};
    PUSH(&close_args, TEXT("close"));
    PUSH(&close_args, TEXT("--json"));
    (void)session_verify_tests_cli_command(app.path, close_args);
    const struct json *runtime = session_verify_tests_cli_claim(&walked, TEXT("no-runtime-error"));
    bool ok = before.kind == JSON_STRING && json_equal(before, after)
              && runtime && json_equal(json_member(runtime, TEXT("verdict")), json_text(TEXT("held")));
    return session_verify_tests_cli_state_drop(app, ok);
}

static bool session_verify_tests_cli_state_termination_within_budget(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/termination-within-bound"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    const struct json *claim = session_verify_tests_cli_claim(&receipt, TEXT("termination"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    struct json evidence = claim ? json_member(claim, TEXT("evidence")) : json_null();
    struct json kind = json_member(&evidence, TEXT("kind"));
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("held"))
              && session_verify_tests_cli_is(&kind, TEXT("checked"));
    return session_verify_tests_cli_state_drop(app, ok);
}

static bool session_verify_tests_cli_state_termination_meter_names_limit(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/termination-over-bound"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    const struct json *claim =
        session_verify_tests_cli_claim(&receipt, TEXT("no-runtime-error"));
    struct json detail = claim ? json_member(claim, TEXT("detail")) : json_null();
    bool ok = session_verify_tests_cli_contains(&detail, TEXT("IterationLimit"))
              && session_verify_tests_cli_contains(&detail, TEXT("65,536 list steps"));
    return session_verify_tests_cli_state_drop(app, ok);
}

static bool session_verify_tests_cli_state_timers_keep_deadline_order(void) {
    struct session_verify_tests_cli_app named =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/timers-named"));
    struct session_verify_tests_cli_app unnamed =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/timers-unnamed"));
    if (!named.live || !unnamed.live) {
        if (named.live)
            session_verify_tests_cli_remove(named.path);
        if (unnamed.live)
            session_verify_tests_cli_remove(unnamed.path);
        return false;
    }
    struct cli_outcome good = session_verify_tests_cli_run(named.path, 2);
    struct cli_outcome bad = session_verify_tests_cli_run(unnamed.path, 2);
    const struct json *held = session_verify_tests_cli_claim(&good, TEXT("controls"));
    const struct json *false_claim = session_verify_tests_cli_claim(&bad, TEXT("controls"));
    struct json hv = held ? json_member(held, TEXT("verdict")) : json_null();
    struct json fv = false_claim ? json_member(false_claim, TEXT("verdict")) : json_null();
    struct json witness = false_claim ? json_member(false_claim, TEXT("counterexample")) : json_null();
    struct json inputs = json_member(&witness, TEXT("inputs"));
    bool ok = session_verify_tests_cli_is(&hv, TEXT("held"))
              && session_verify_tests_cli_is(&fv, TEXT("false"))
              && inputs.kind == JSON_ARRAY && inputs.array.count == 3
              && slice_is(inputs.array.at[1].string, "clock +10")
              && slice_is(inputs.array.at[2].string, "clock +10");
    ok = session_verify_tests_cli_state_drop(named, ok);
    return session_verify_tests_cli_state_drop(unnamed, ok);
}

static bool session_verify_tests_cli_state_image_routes_and_unread_scene(void) {
    struct session_verify_tests_cli_app routes =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/image-routes"));
    struct session_verify_tests_cli_app unread =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/unread-scene"));
    if (!routes.live || !unread.live) {
        if (routes.live)
            session_verify_tests_cli_remove(routes.path);
        if (unread.live)
            session_verify_tests_cli_remove(unread.path);
        return false;
    }
    struct slice_list open_args = {};
    PUSH(&open_args, TEXT("open"));
    PUSH(&open_args, TEXT("/"));
    PUSH(&open_args, TEXT("--json"));
    struct cli_outcome opened = session_verify_tests_cli_command(routes.path, open_args);
    struct json before = json_member(&opened.result, TEXT("checkpoint"));
    struct cli_outcome a = session_verify_tests_cli_run(routes.path, 1);
    struct cli_outcome b = session_verify_tests_cli_run(unread.path, 1);
    struct slice_list checkpoint_args = {};
    PUSH(&checkpoint_args, TEXT("checkpoint"));
    PUSH(&checkpoint_args, TEXT("--json"));
    struct cli_outcome checkpoint = session_verify_tests_cli_command(routes.path, checkpoint_args);
    struct json after = json_member(&checkpoint.result, TEXT("checkpoint"));
    bool ok = before.kind == JSON_STRING && json_equal(before, after);
    for (uint32_t i = 0; i < 3; i++) {
        static const char *facts[] = {"controls", "reachability", "requests"};
        const struct json *route_claim = session_verify_tests_cli_claim(&a, slice_of(facts[i]));
        const struct json *unread_claim = session_verify_tests_cli_claim(&b, slice_of(facts[i]));
        struct json route_verdict =
            route_claim ? json_member(route_claim, TEXT("verdict")) : json_null();
        struct json unread_verdict =
            unread_claim ? json_member(unread_claim, TEXT("verdict")) : json_null();
        ok = ok && session_verify_tests_cli_is(&route_verdict, TEXT("held"))
             && session_verify_tests_cli_is(&unread_verdict, TEXT("unknown"));
        if (ok) {
            struct json assumptions =
                unread_claim ? json_member(unread_claim, TEXT("assumes")) : json_null();
            bool found = false;
            for (uint32_t j = 0; assumptions.kind == JSON_ARRAY && j < assumptions.array.count; j++)
                found = found || (assumptions.array.at[j].kind == JSON_STRING
                                  && slice_contains(assumptions.array.at[j].string,
                                                    TEXT("unsupported colour for background-color")));
            ok = ok && found;
        }
    }
    ok = session_verify_tests_cli_state_drop(routes, ok);
    return session_verify_tests_cli_state_drop(unread, ok);
}

static bool session_verify_tests_cli_state_timer_and_sequence_unknown_locations(void) {
    static const char source[] =
        "component App\n"
        "  state items: number[] = [1]\n"
        "  state ticks = 0\n"
        "  action tick\n"
        "    ticks = ticks + 1\n"
        "  task poll when items.map(n => n).length > 0\n"
        "    every(1000, tick)\n"
        "  sequence tune when items.filter(n => n > 0).length > 0\n"
        "    play([], bpm=120)\n"
        "  view\n"
        "    text ticks.toString()\n";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/termination-over-bound"));
    if (!app.live)
        return false;
    bool wrote = session_verify_tests_cli_write_file(app.path, TEXT("app.contract"), slice_of(source));
    struct cli_outcome receipt =
        wrote ? session_verify_tests_cli_run(app.path, 0) : (struct cli_outcome){};
    const struct json *claim = session_verify_tests_cli_claim(&receipt, TEXT("termination"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    struct json obligation = claim ? json_member(claim, TEXT("obligation")) : json_null();
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("unknown"))
              && session_verify_tests_cli_contains(&obligation, TEXT("timer `poll`"))
              && session_verify_tests_cli_contains(&obligation, TEXT("sequence `tune`"));
    return session_verify_tests_cli_state_drop(app, ok);
}

static bool session_verify_tests_cli_state_stored_draft_round_trip(void) {
    static const char source[] =
        "component App:\n"
        "  state draft = \"\" persist\n"
        "  action edit(value: string):\n"
        "    draft = value\n"
        "  view:\n"
        "    input value=draft input=edit aria-label=\"Draft\" testId=\"note\"\n";
    static const char tests[] =
        "test \"edit a stored draft\"\n"
        "  stored draft \"tea\"\n"
        "  type \"note\" paste \"pot\"\n"
        "  expect no requests\n"
        "  reload\n"
        "  expect state draft == \"teapot\"\n";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(slice_of(source), slice_of(tests), (struct slice){});
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 0);
    const struct json *claim =
        session_verify_tests_cli_claim(&receipt, TEXT("edit a stored draft"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("held"));
    return session_verify_tests_cli_state_drop(app, ok);
}

static bool session_verify_tests_cli_state_notes_authored_facts_are_preserved(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../apps/notes"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 0);
    const struct json *props = json_get(&receipt.result, TEXT("properties"));
    bool ok = props && props->kind == JSON_ARRAY && props->array.count >= 3;
    if (ok) {
        struct json first = json_member(&props->array.at[0], TEXT("fact"));
        struct json second = json_member(&props->array.at[1], TEXT("fact"));
        ok = first.kind == JSON_STRING && second.kind == JSON_STRING
             && first.string.length && second.string.length
             && !slice_equal(first.string, second.string);
    }
    return session_verify_tests_cli_state_drop(app, ok);
}

static bool set_notes_save_guard(struct slice app, struct slice replacement) {
    struct slice guard = TEXT("isOpen && (hasDraft || loaded)");
    struct slice source = {};
    struct file_error io = {};
    if (!file_read_text(path_join(app, TEXT("app.contract")), &source, &io))
        return false;
    uint32_t at = slice_find(source, guard, 0);
    return at != NONE && slice_find(source, guard, at + guard.length) == NONE
           && session_verify_tests_cli_write_file(app, TEXT("app.contract"),
                                                   slice_replace(source, guard, replacement));
}

static bool session_verify_tests_cli_state_notes_authored_failure_replays(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../apps/notes"));
    if (!app.live)
        return false;
    bool wrote = set_notes_save_guard(app.path, TEXT("true"));
    struct cli_outcome receipt = wrote ? session_verify_tests_cli_run(app.path, 1)
                                       : (struct cli_outcome){};
    const struct json *claim =
        session_verify_tests_cli_claim(&receipt, TEXT("Save before loading or editing releases no rename"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    struct json witness = claim ? json_member(claim, TEXT("counterexample")) : json_null();
    struct json inputs = json_member(&witness, TEXT("inputs"));
    struct json detail = claim ? json_member(claim, TEXT("detail")) : json_null();
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("false"))
              && json_equal(inputs, json_texts(TEXTS(TEXT("open /notes/1"), TEXT("press save"))))
              && session_verify_tests_cli_contains(
                  &detail, TEXT("PATCH https://notes.example/notes/1 {\"id\":\"1\",\"title\":\"\"}"));
    return session_verify_tests_cli_state_drop(app, ok);
}

static bool session_verify_tests_cli_state_lost_clear_is_counterexample(void) {
    static const char changed[] = "isOpen && (hasDraft || loaded) && title != \"\"";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../apps/notes"));
    if (!app.live)
        return false;
    bool wrote = set_notes_save_guard(app.path, slice_of(changed));
    struct cli_outcome receipt = wrote ? session_verify_tests_cli_run(app.path, 3)
                                       : (struct cli_outcome){};
    const struct json *claim = session_verify_tests_cli_claim(
        &receipt, TEXT("Saving a deliberate clear sends an empty title"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    struct json detail = claim ? json_member(claim, TEXT("detail")) : json_null();
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("false"))
              && session_verify_tests_cli_contains(&detail, TEXT("title"));
    return session_verify_tests_cli_state_drop(app, ok);
}

static bool session_verify_tests_cli_state_enter_submits_save(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../apps/notes"));
    if (!app.live)
        return false;
    struct slice original = {};
    struct file_error io = {};
    struct slice guard = TEXT("input=edit");
    bool wrote_source = file_read_text(path_join(app.path, TEXT("app.contract")), &original, &io)
                        && slice_contains(original, guard)
                        && session_verify_tests_cli_write_file(
                            app.path, TEXT("app.contract"),
                            slice_replace(original, guard, TEXT("input=edit submit=save")));
    static const char source[] =
        "test \"send title\":\n"
        "  at \"/notes/1\"\n"
        "  before data\n"
        "  type \"title\" \"Tea\"\n"
        "  type \"title\" key \"Enter\"\n"
        "  expect request PATCH \"https://notes.example/notes/1\" {\"id\":\"1\",\"title\":\"Tea\"}\n"
        "test \"unexpected send\":\n"
        "  at \"/notes/1\"\n"
        "  before data\n"
        "  type \"title\" \"Tea\"\n"
        "  type \"title\" key \"Enter\"\n"
        "  expect no requests\n";
    bool wrote = wrote_source
                 && session_verify_tests_cli_write_file(app.path, TEXT("app.test.contract"),
                                                        slice_of(source));
    struct cli_outcome receipt = wrote ? session_verify_tests_cli_run(app.path, 2)
                                       : (struct cli_outcome){};
    const struct json *props = json_get(&receipt.result, TEXT("properties"));
    bool ok = props && props->kind == JSON_ARRAY && props->array.count >= 2;
    if (ok) {
        struct json held = json_member(&props->array.at[0], TEXT("verdict"));
        struct json false_case = json_member(&props->array.at[1], TEXT("verdict"));
        struct json witness = json_member(&props->array.at[1], TEXT("counterexample"));
        struct json inputs = json_member(&witness, TEXT("inputs"));
        ok = session_verify_tests_cli_is(&held, TEXT("held"))
             && session_verify_tests_cli_is(&false_case, TEXT("false"))
             && json_equal(inputs, json_texts(TEXTS(TEXT("open /notes/1"),
                                                    TEXT("type title \"Tea\""),
                                                    TEXT("enter title"))));
    }
    return session_verify_tests_cli_state_drop(app, ok);
}

static bool session_verify_tests_cli_state_request_failures_are_independent(void) {
    struct session_verify_tests_cli_app hidden =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/request-hidden"));
    struct session_verify_tests_cli_app outcomes =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/request-outcomes"));
    if (!hidden.live || !outcomes.live) {
        if (hidden.live)
            session_verify_tests_cli_remove(hidden.path);
        if (outcomes.live)
            session_verify_tests_cli_remove(outcomes.path);
        return false;
    }
    struct cli_outcome a = session_verify_tests_cli_run(hidden.path, 0);
    struct cli_outcome b = session_verify_tests_cli_run(outcomes.path, 0);
    const struct json *x = session_verify_tests_cli_claim(&a, TEXT("requests"));
    const struct json *y = session_verify_tests_cli_claim(&b, TEXT("requests"));
    struct json xv = x ? json_member(x, TEXT("verdict")) : json_null();
    struct json yv = y ? json_member(y, TEXT("verdict")) : json_null();
    bool ok = session_verify_tests_cli_is(&xv, TEXT("false"))
              && session_verify_tests_cli_is(&yv, TEXT("unknown"));
    ok = session_verify_tests_cli_state_drop(hidden, ok);
    return session_verify_tests_cli_state_drop(outcomes, ok);
}

static bool session_verify_tests_cli_state_termination_is_independent_of_state_count(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/url-round-trip"));
    if (!app.live)
        return false;
    struct cli_outcome low = session_verify_tests_cli_run_states(app.path, 3, 1);
    struct cli_outcome high = session_verify_tests_cli_run_states(app.path, 3, 8);
    const struct json *a = session_verify_tests_cli_claim(&low, TEXT("termination"));
    const struct json *b = session_verify_tests_cli_claim(&high, TEXT("termination"));
    struct slice at = a ? json_print(*a) : (struct slice){};
    struct slice bt = b ? json_print(*b) : (struct slice){};
    const struct json *walked = session_verify_tests_cli_claim(&low, TEXT("no-runtime-error"));
    struct json evidence = walked ? json_member(walked, TEXT("evidence")) : json_null();
    struct json walk = json_member(&evidence, TEXT("walk"));
    struct json reached = json_member(&walk, TEXT("states"));
    bool ok = at.length && slice_equal(at, bt) && reached.kind == JSON_UNSIGNED
              && reached.whole == 1;
    return session_verify_tests_cli_state_drop(app, ok);
}

static bool session_verify_tests_cli_state_unread_scene_keeps_unknown_assumptions(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/unread-scene"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    const struct json *claim = session_verify_tests_cli_claim(&receipt, TEXT("controls"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    struct json assumes = claim ? json_member(claim, TEXT("assumes")) : json_null();
    bool found = false;
    for (uint32_t i = 0; assumes.kind == JSON_ARRAY && i < assumes.array.count; i++)
        found = found || (assumes.array.at[i].kind == JSON_STRING
                          && slice_contains(assumes.array.at[i].string,
                                            TEXT("unsupported colour for background-color")));
    return session_verify_tests_cli_state_drop(
        app, session_verify_tests_cli_is(&verdict, TEXT("unknown")) && found);
}

static bool session_verify_tests_cli_state_no_runtime_error_is_checked(void) {
    static const char source[] =
        "component App:\n"
        "  state count = 0\n"
        "  action increment:\n"
        "    count = count + 1\n"
        "  view:\n"
        "    button \"Add\" press=increment testId=\"add\"\n";
    static const char tests[] =
        "test \"increment\"\n"
        "  tap \"add\"\n"
        "  expect state count == 1\n";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(slice_of(source), slice_of(tests), (struct slice){});
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 2);
    const struct json *claim =
        session_verify_tests_cli_claim(&receipt, TEXT("no-runtime-error"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    struct json evidence = claim ? json_member(claim, TEXT("evidence")) : json_null();
    struct json kind = json_member(&evidence, TEXT("kind"));
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("held"))
              && session_verify_tests_cli_is(&kind, TEXT("tested"));
    return session_verify_tests_cli_state_drop(app, ok);
}

bool verify_test_session_verify_tests_cli_state(void) {
    bool ok = VERIFY_CLI_CASE(state, url_context_lost);
    ok &= VERIFY_CLI_CASE(state, url_round_trip);
    ok &= VERIFY_CLI_CASE(state, verify_does_not_move_routed_session);
    ok &= VERIFY_CLI_CASE(state, termination_within_budget);
    ok &= VERIFY_CLI_CASE(state, termination_meter_names_limit);
    ok &= VERIFY_CLI_CASE(state, timers_keep_deadline_order);
    ok &= VERIFY_CLI_CASE(state, image_routes_and_unread_scene);
    ok &= VERIFY_CLI_CASE(state, timer_and_sequence_unknown_locations);
    ok &= VERIFY_CLI_CASE(state, stored_draft_round_trip);
    ok &= VERIFY_CLI_CASE(state, notes_authored_facts_are_preserved);
    ok &= VERIFY_CLI_CASE(state, notes_authored_failure_replays);
    ok &= VERIFY_CLI_CASE(state, lost_clear_is_counterexample);
    ok &= VERIFY_CLI_CASE(state, enter_submits_save);
    ok &= VERIFY_CLI_CASE(state, request_failures_are_independent);
    ok &= VERIFY_CLI_CASE(state, termination_is_independent_of_state_count);
    ok &= VERIFY_CLI_CASE(state, unread_scene_keeps_unknown_assumptions);
    ok &= VERIFY_CLI_CASE(state, no_runtime_error_is_checked);
    return ok;
}
