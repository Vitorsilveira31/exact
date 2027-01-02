static bool authored_actor_admission(struct session_verify_src_authored_tests_fixture *fixture) {
    struct core_engine_core_engine *engine = nullptr;
    struct slice why = {};
    if (session_startup_create(&fixture->root, &engine, &why)) {
        core_engine_core_engine_drop(engine);
        return false;
    }
    struct json args = json_object();
    struct cli_outcome receipt = verify_lib_run_with_prepared(
        fixture->root, &args, nullptr, nullptr, &fixture->prepared);
    if (receipt.findings.count != 1)
        return false;
    struct json id = json_member(&receipt.findings.at[0], TEXT("id"));
    struct json message = json_member(&receipt.findings.at[0], TEXT("message"));
    return id.kind == JSON_STRING && slice_is(id.string, "session.no-app")
           && message.kind == JSON_STRING && slice_equal(message.string, why)
           && slice_contains(why, TEXT("dataActor")) && slice_contains(why, TEXT("Run `exact test`"));
}

static struct slice authored_actor_siblings(struct slice body, bool trio) {
    struct slice sender = trio ? TEXT("trio") : TEXT("pair");
    body = slice_replace(body, TEXT("{sender}"), sender);
    body = slice_replace(body, TEXT("{held}"),
                         trio ? TEXT("  defer fetch \"https://api.example.test/three\"\n") : TEXT(""));
    body = slice_replace(body, TEXT("{last}"),
                         trio ? TEXT("  release fetch \"https://api.example.test/three\"\n") : TEXT(""));
    return slice_replace(body, TEXT("a fault after the second reply"),
                         format("a fault after the second reply ({})", sender));
}

static bool authored_script_actor(void) {
    struct slice path = path_join(root_checkout(), TEXT("session/src/test_driver_tests/script_actor_tests.rs"));
    struct slice source, manifest, app, script, shared, cancellation, reset, common, concurrent;
    struct slice fault, siblings, rejection;
    struct file_error io = {};
    if (!file_read_text(path, &source, &io)
        || !authored_rust_fixture(source, TEXT("const MANIFEST:"), &manifest)
        || !authored_rust_fixture(source, TEXT("const APP:"), &app)
        || !authored_rust_fixture(source, TEXT("const SCRIPT:"), &script)
        || !authored_rust_fixture(source, TEXT("fn the_sources_of_an_actor_share_their_module("), &shared)
        || !authored_rust_fixture(source, TEXT("fn a_request_belongs_to_the_actor_and_not_to_its_caller("), &cancellation)
        || !authored_rust_fixture(source, TEXT("fn a_reset_of_navigation_ends_the_actor("), &reset)
        || !authored_rust_fixture(source, TEXT("fn another_function_keeps_the_actor_waiting("), &common)
        || !authored_rust_fixture(source, TEXT("fn an_actor_has_several_requests_out("), &concurrent)
        || !authored_rust_fixture(source, TEXT("fn a_refused_request_excuses_only_the_calls_it_settled("), &fault)
        || !authored_rust_fixture(source, TEXT("fn a_refused_request_excuses_no_call_that_waited_for_another("), &siblings)
        || !authored_rust_fixture(source, TEXT("fn a_missing_request_names_an_error_that_belongs_to_no_call("), &rejection))
        return false;
    struct slice tests = slice_join(TEXTS(shared, cancellation, reset, common, concurrent, fault,
                                         authored_actor_siblings(siblings, false),
                                         authored_actor_siblings(siblings, true), rejection), TEXT("\n"));
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!authored_script_manifest(&fixture, app, script, TEXT("net.fetch https://api.example.test"), tests, manifest)) {
        if (fixture.root.length)
            session_verify_src_authored_tests_remove(fixture.root);
        return false;
    }
    bool ok = fixture.file.tests.count == 25 && authored_actor_admission(&fixture);
    for (uint32_t i = 0; i < fixture.file.tests.count; i++) {
        struct contract_test_result row = {};
        bool ran = session_verify_src_authored_tests_run(&fixture, i, &row);
        uint32_t count = row.failures.count + row.assertions.count;
        struct slice message = row.failures.count ? row.failures.at[0].second
                               : row.assertions.count ? row.assertions.at[0].second : row.unknown;
        if (!ran || row.unknown.length || !row.inputs.count || count != (i >= 21)
            || (i >= 21 && !slice_contains(message, i == 24 ? TEXT("nobody waits") : TEXT("a fault of the app")))) {
            print_error(format("dataActor test {:?}: {} failures, {} assertions, {}\n",
                               fixture.file.tests.at[i].name, row.failures.count, row.assertions.count, message));
            ok = false;
        }
    }
    return session_verify_src_authored_tests_remove(fixture.root) && ok;
}
