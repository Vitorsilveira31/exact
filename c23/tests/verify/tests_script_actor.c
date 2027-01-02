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
    struct slice reused = TEXT("test \"release the first live request after reset\":\n"
                               "  answer fetch \"https://api.example.test/session\" with 200 \"ok\"\n"
                               "  defer fetch \"https://api.example.test/session\"\n"
                               "  tap \"login\"\n"
                               "  tap \"signOut\"\n"
                               "  tap \"login\"\n"
                               "  release fetch \"https://api.example.test/session\" times 1\n"
                               "  expect state token == \"a200/1\"\n"
                               "test \"a rejection with no failed delivery\":\n"
                               "  tap \"spill\"\n"
                               "  expect state list == \"Salt\"\n"
                               "  expect no failures\n");
    struct slice tests = slice_join(TEXTS(shared, cancellation, reset, common, concurrent, reused, fault,
                                         authored_actor_siblings(siblings, false),
                                         authored_actor_siblings(siblings, true), rejection), TEXT("\n"));
    struct session_verify_src_authored_tests_fixture fixture = {};
    if (!authored_script_manifest(&fixture, app, script, TEXT("net.fetch https://api.example.test"), tests, manifest)) {
        if (fixture.root.length)
            session_verify_src_authored_tests_remove(fixture.root);
        return false;
    }
    bool ok = fixture.file.tests.count == 27 && authored_actor_admission(&fixture);
    uint32_t expected_failures = 0;
    for (uint32_t i = 0; i < fixture.file.tests.count; i++) {
        struct slice name = fixture.file.tests.at[i].name;
        struct slice expected = {};
        if (slice_is(name, "a rejection"))
            expected = TEXT("Error: nobody waits");
        else if (slice_in(name, "a fault beside it", "a fault after the second reply (pair)",
                          "a fault after the second reply (trio)"))
            expected = TEXT("a fault of the app");
        expected_failures += expected.length != 0;
        struct contract_test_result row = {};
        bool ran = session_verify_src_authored_tests_run(&fixture, i, &row);
        if (slice_is(name, "a cancelled caller")) {
            struct slice_list inputs = TEXTS(TEXT("open /"), TEXT("deliver 1 called"), TEXT("press login"),
                                            TEXT("press login"), TEXT("press join"), TEXT("deliver 4 called"),
                                            TEXT("deliver 3 called"));
            if (!slice_list_equal(row.inputs, inputs)) {
                print_error(format("cancelled caller: {}\n", slice_join(row.inputs, TEXT(", "))));
                ok = false;
            }
        }
        uint32_t count = row.failures.count + row.assertions.count;
        struct slice message = row.failures.count ? row.failures.at[0].second
                               : row.assertions.count ? row.assertions.at[0].second : row.unknown;
        if (!ran || row.unknown.length || !row.inputs.count || count != (expected.length != 0)
            || (expected.length && !slice_contains(message, expected))) {
            print_error(format("dataActor test {:?}: {} failures, {} assertions, {}\n",
                               name, row.failures.count, row.assertions.count, message));
            ok = false;
        }
    }
    bool removed = session_verify_src_authored_tests_remove(fixture.root);
    struct session_verify_src_authored_tests_fixture initial = {};
    struct slice module = format("Promise.reject(new Error('initialization failed'));\n{}", script);
    module = slice_replace(module, TEXT("Promise.reject(new Error(\"nobody waits\"))"),
                           TEXT("return new Promise(() => {})"));
    struct slice probe = TEXT("test \"module rejection\":\n"
                              "  tap \"add\"\n"
                              "  expect state list == \"Milk\"\n"
                              "  expect fetch \"https://api.example.test/\" times == 1\n"
                              "test \"no provider can settle the promise\":\n"
                              "  tap \"spill\"\n"
                              "  expect no failures\n");
    struct contract_test_result row = {}, pending = {};
    bool captured = authored_script_manifest(&initial, app, module, TEXT("net.fetch https://api.example.test"),
                                              probe, manifest)
                    && session_verify_src_authored_tests_run(&initial, 0, &row)
                    && !row.unknown.length && row.failures.count + row.assertions.count == 1
                    && slice_contains(row.failures.count ? row.failures.at[0].second : row.assertions.at[0].second,
                                      TEXT("Error: initialization failed"))
                    && session_verify_src_authored_tests_run(&initial, 1, &pending)
                    && !pending.unknown.length && !pending.failures.count && pending.assertions.count == 1
                    && slice_contains(pending.assertions.at[0].second, TEXT("[js:unsettled-microtask] addNote:"));
    if (initial.root.length)
        removed &= session_verify_src_authored_tests_remove(initial.root);
    return removed && ok && expected_failures == 4 && captured;
}
