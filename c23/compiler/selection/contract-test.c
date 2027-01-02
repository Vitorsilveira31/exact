// session/src/cli/test_files.rs
#include "contract-test.h"
#include "contract-test-calls.h"
#include "assets.h"
#include "check-diagnostics.h"
#include "../base/file.h"
#include "../driver/forma-params.h"

MAP(test_builds, struct slice, struct port_compiled *, slice_order);

enum test_finding { TEST_ERROR, TEST_COMPILE, TEST_WARNING, TEST_HOST_WARNING };

struct suite {
    struct test_builds builds;
    struct slice_set seen, explained;
    struct slice platform, file, text;
    struct slice_list lines;
    struct json_list rows, findings, next;
    uint32_t tests, failed, unknown, unread;
    bool json, strict, errors;
};

static struct json test_range(const struct suite *suite, struct slice name, struct syntax_span span) {
    if (!span.line)
        return json_null();
    struct slice text = suite->text;
    struct file_error read;
    if (!slice_equal(name, suite->file) && !file_read_text(name, &text, &read))
        return json_null();
    struct size_size_pair_option bytes = edits_span_byte_range(text, span);
    if (!bytes.some)
        return json_null();
    size_t start = bytes.value.first;
    uint32_t column = 1;
    for (size_t i = start; i && text.at[i - 1] != '\n'; i--)
        column += slice_is_boundary(text, i - 1);
    return OBJECT({TEXT("file"), json_text(name)}, {TEXT("start"), json_u64(start)},
                  {TEXT("end"), json_u64(bytes.value.second)}, {TEXT("line"), json_u64(span.line)},
                  {TEXT("column"), json_u64(column)});
}

static struct slice test_trace(const struct contract_test_result *result) {
    struct slice_list inputs = result->inputs;
    struct slice_list runs = {};
    for (uint32_t i = 0; i < inputs.count;) {
        uint32_t j = i + 1;
        while (j < inputs.count && slice_equal(inputs.at[i], inputs.at[j]))
            j++;
        PUSH(&runs, j == i + 1 ? inputs.at[i] : format("{} ({} times)", inputs.at[i], j - i));
        i = j;
    }
    return format("{} -> checkpoint {}", slice_join(runs, TEXT("; ")), result->checkpoint);
}

static void report_finding(struct suite *suite, struct slice name, struct syntax_span span,
                           struct slice id, struct slice why, enum test_finding kind,
                           const struct contract_test_result *result, bool first) {
    bool warning = kind == TEST_WARNING || kind == TEST_HOST_WARNING;
    suite->errors |= !warning || suite->strict;
    if (suite->platform.length)
        why = format("{}: {}", suite->platform, why);
    if (!suite->json) {
        if (span.line)
            print_error(format("{}:{}:{} [{}] {}\n", name, span.line, span.col, id, why));
        else
            print_error(format("{} [{}] {}\n", name, id, why));
        return;
    }
    bool check = kind == TEST_COMPILE;
    struct json argv = check ? json_texts(TEXTS(TEXT("exact"), TEXT("check")))
                             : json_texts(TEXTS(TEXT("exact"), TEXT("explain"), id));
    struct slice reason = check ? TEXT("Check the app") : format("Read the rule for {}", id);
    struct json title = json_text(reason);
    struct json action = OBJECT({TEXT("kind"), json_text(TEXT("command"))}, {TEXT("argv"), argv});
    struct json fix = OBJECT({TEXT("title"), title}, {TEXT("applicability"), json_text(TEXT("none"))},
                             {TEXT("action"), action});
    if (slice_set_add(&suite->explained, reason))
        PUSH(&suite->next, OBJECT({TEXT("argv"), argv}, {TEXT("why"), title},
                                  {TEXT("applicability"), json_text(TEXT("none"))}));
    struct slice lost = TEXT("Nothing ran.");
    struct json actual = json_null();
    if (result && result->inputs.count && result->checkpoint.length) {
        lost = slice_is(id, "verify.false") ? TEXT("The test failed.") : TEXT("The test did not finish.");
        if (first)
            actual = json_text(test_trace(result));
    }
    struct json empty = json_array((struct json_list){});
    PUSH(&suite->findings, OBJECT({TEXT("id"), json_text(id)}, {TEXT("class"), json_text(TEXT("finding"))},
                                  {TEXT("severity"), json_text(warning ? TEXT("warning") : TEXT("error"))},
                                  {TEXT("range"), test_range(suite, name, span)}, {TEXT("message"), json_text(why)},
                                  {TEXT("lost"), kind == TEST_HOST_WARNING ? json_null() : json_text(lost)}, {TEXT("actual"), actual},
                                  {TEXT("related"), empty}, {TEXT("expected"), json_null()},
                                  {TEXT("host_fact"), json_null()}, {TEXT("fixes"), JSON_LIST(fix)},
                                  {TEXT("doc"), json_text(format("diag/REFERENCE.md#{}", id))},
                                  {TEXT("consequences"), empty}));
}

static void finding(struct suite *suite, struct slice name, struct syntax_span span,
                    struct slice id, struct slice why) {
    report_finding(suite, name, span, id, why, TEST_ERROR, nullptr, false);
}

static bool below(struct slice directory, struct slice_set *files, struct file_error *error) {
    struct directory_entry_list entries;
    TRY(directory_entries(directory, &entries, error));
    EACH (entry, entries) {
        if (slice_starts(entry->name, TEXT(".")) || slice_is(entry->name, "node_modules"))
            continue;
        if (entry->kind == FILE_DIRECTORY)
            TRY(below(entry->path, files, error));
        else if (slice_ends(entry->name, TEXT(".test.contract")))
            slice_set_add(files, entry->path);
    }
    return true;
}

static bool entry_for(struct slice path, const struct ast_file *file, struct slice *entry, struct slice *error) {
    if (file->components.count) {
        if (ast_file_prop_names(file, file->components.at).count) {
            *error = TEXT("The root component under test cannot take props");
            return false;
        }
        *entry = path;
        return true;
    }
    struct slice_list ancestors = path_ancestors(path);
    EACH (folder, ancestors) {
        *entry = path_join(*folder, TEXT("app.contract"));
        if (path_is_file(*entry))
            return true;
    }
    *entry = TEXT("app.contract");
    if (path_is_file(*entry))
        return true;
    *error = TEXT("no app.contract here or above the file");
    return false;
}

static struct slice *address(struct test_steps_step *step) {
    switch (step->kind) {
    case TEST_STEPS_STEP_ANSWER_FETCH:
        return &step->answer_fetch.prefix;
    case TEST_STEPS_STEP_FAIL_FETCH:
        return &step->fail_fetch.prefix;
    case TEST_STEPS_STEP_PASS_FETCH:
        return &step->pass_fetch.prefix;
    case TEST_STEPS_STEP_DEFER_FETCH:
        return &step->defer_fetch.prefix;
    case TEST_STEPS_STEP_RELEASE_FETCH:
        return &step->release_fetch.prefix;
    case TEST_STEPS_STEP_EXPECT_FETCH:
        return &step->expect_fetch.assertion.prefix;
    case TEST_STEPS_STEP_EXPECT_REQUEST:
        return &step->expect_request.url;
    default:
        return nullptr;
    }
}

static bool resolve_addresses(struct test_steps_step_list steps, const struct sources_sources *sources,
                              struct syntax_span *span, struct slice *error) {
    EACH (step, steps) {
        struct slice *url = address(step);
        if (!url || !slice_contains(*url, TEXT("{env:")))
            continue;
        struct slice rest, key, path;
        if (!slice_strip_prefix(*url, TEXT("{env:"), &rest)
            || !slice_split_once(rest, TEXT("}"), &key, &path)
            || slice_contains(key, TEXT("{")) || slice_contains(path, TEXT("{env:"))) {
            *span = test_steps_step_span(step);
            *error = TEXT("Start the address with {env:NAME} and write its path after it");
            return false;
        }
        const struct slice *base = sources ? slice_slice_map_get(sources->api_bases, key) : nullptr;
        if (!base) {
            *span = test_steps_step_span(step);
            *error = format("The app did not resolve API base {:?}", key);
            return false;
        }
        *url = source_word_api_url(*base, (struct slice_option){path.length != 0, path});
    }
    return true;
}

static bool authored(void *context, struct compile_cx *cx, struct port_compiled *out,
                     struct compile_error_list *errors) {
    struct slice entry = *(const struct slice *)context;
    struct slice root;
    TRY(driver_app_root(entry, &root, errors));
    struct entry_source source;
    struct compile_error read;
    if (!entry_file_read_entry_source(cx, root, entry, &source, &read)) {
        PUSH(errors, read);
        return false;
    }
    if (!lowered_compile_mapped_in(cx, entry, source.text, false, out, errors)) {
        if (errors->count && slice_is(errors->at[0].id, "lower-collection-port")) {
            errors->count = 0;
            return collection_ported_in(cx, entry, (struct capture_sites){.kind = CAPTURE_SITES_WITH_OMISSIONS},
                                        cx->page_target, out, errors);
        }
        return false;
    }
    return !cx->page_target.some || source_map_check_host_support(&out->ordinary.second, cx->page_target.value,
                                                                 &out->ordinary.first, errors);
}

static void declared_host(struct suite *suite, struct slice entry) {
    struct slice root;
    struct compile_error_list errors = {};
    if (!suite->platform.length || !driver_app_root(entry, &root, &errors))
        return;
    struct manifest manifest = manifest_inspect(root).first;
    struct slice_list hosts = preflight_selected_targets(&manifest.json, (struct slice_option){});
    if (!hosts.count || slice_list_has(hosts, suite->platform))
        return;
    struct slice why = format("`host` in app.json names {}, not {}. If the app ships there, add "
                              "\"{}\": {{}} to `host`", slice_join(hosts, TEXT(", ")), suite->platform, suite->platform);
    report_finding(suite, entry, (struct syntax_span){}, TEXT("session.refused"), why,
                   TEST_HOST_WARNING, nullptr, false);
}

static struct port_compiled *build(struct suite *suite, struct slice entry) {
    struct port_compiled *const *saved = test_builds_get(suite->builds, entry);
    if (saved)
        return *saved;
    declared_host(suite, entry);
    struct slice_option target = {suite->platform.length != 0, suite->platform};
    struct compile_session session = compile_session_for_target(target);
    session.authored_test = true;
    session.hostless = true;
    struct compile_error_list errors = {};
    struct port_compiled *compiled = NEW(struct port_compiled);
    if (!compile_session_with_cx_port_compiled_compile_error_list_result(
            &session, authored, &entry, compiled, &errors)) {
        compiled = nullptr;
        if (errors.count) {
            const struct compile_error *e = errors.at;
            struct slice path = check_display_path(e->file.some ? e->file.value : entry);
            report_finding(suite, path, e->span, TEXT("session.refused"), format("[{}] {}", e->id, e->message),
                           TEST_COMPILE, nullptr, false);
        } else {
            finding(suite, entry, (struct syntax_span){}, TEXT("session.refused"), TEXT("The app did not compile."));
        }
    }
    test_builds_put(&suite->builds, entry, compiled);
    return compiled;
}

static bool run_file(struct suite *suite, struct slice name, struct slice path, struct syntax_span *span,
                     struct slice *error) {
    struct slice text;
    struct file_error read;
    if (!file_read_text(path, &text, &read)) {
        *error = read.text;
        return false;
    }
    suite->text = text;
    suite->file = name;
    struct ast_file file;
    struct syntax_error syntax;
    if (!parser_parse(text, &file, &syntax)) {
        *span = syntax.span;
        *error = format("[{}] {}", syntax.id, syntax.message);
        return false;
    }
    struct lower_error lower;
    if (!collection_check_collection_port(&file, &lower)) {
        *span = lower.span;
        *error = lower.message;
        return false;
    }
    if (!file.tests.count) {
        *error = TEXT("declare at least one test");
        return false;
    }
    struct slice entry;
    TRY(entry_for(path, &file, &entry, error));
    bool needs_engine = false;
    EACH (test, file.tests)
        needs_engine |= !contract_test_host_requirement(test, span).length;
    struct port_compiled *compiled = needs_engine ? build(suite, entry) : nullptr;
    struct compiled_collection *collection = compiled && compiled->kind == PORT_COMPILED_COLLECTION
        ? &compiled->collection : nullptr;
    struct plan *plan = !compiled ? nullptr : collection ? &collection->plan.plan : &compiled->ordinary.first;
    struct source_map *map = !compiled ? nullptr : collection ? &collection->map : &compiled->ordinary.second;
    struct slice streams = {};
    if (compiled) {
        *span = (struct syntax_span){};
        TRY(contract_test_check_calls(plan, file.launch, error));
        EACH (test, file.tests)
            TRY(contract_test_check_calls(plan, test->steps, error));
        const struct sources_sources *sources = map->sources;
        if (sources && sources->manifest.some)
            TRY(selected_streams_for_build(&sources->manifest.value, plan, true,
                                           &streams, error));
        TRY(resolve_addresses(file.launch, sources, span, error));
        EACH (test, file.tests)
            TRY(resolve_addresses(test->steps, sources, span, error));
    }
    struct slice_set warned = {};
    EACH (test, file.tests) {
        struct slice why = {};
        struct contract_test_result result = {.report = suite->json};
        result.unknown = contract_test_host_requirement(test, span);
        bool unavailable = !result.unknown.length && !compiled;
        if (unavailable)
            result.unknown = TEXT("The app did not compile.");
        if (!result.unknown.length
            && !contract_test_run(plan, map, collection, streams,
                                  &file, test, &result, span, &why)) {
            if (!why.length)
                why = TEXT("The engine refused the test");
            PUSH(&result.failures, {*span, why});
        }
        EACH (assertion, result.assertions)
            PUSH(&result.failures, *assertion);
        suite->tests++;
        EACH (cause, result.unusable) {
            if (slice_set_add(&warned, *cause))
                report_finding(suite, name, (struct syntax_span){}, TEXT("session.refused"),
                               format("{}: the app could not use a reply: {}", test->name, *cause),
                               TEST_WARNING, nullptr, false);
        }
        struct json_list failures = {};
        EACH (failure, result.failures) {
            report_finding(suite, name, failure->first, TEXT("verify.false"),
                           format("{}: {}", test->name, failure->second), TEST_ERROR, &result, !failures.count);
            PUSH(&failures, json_text(failure->second));
        }
        struct json row = OBJECT({TEXT("file"), json_text(name)}, {TEXT("name"), json_text(test->name)},
                                 {TEXT("failures"), json_array(failures)}, {TEXT("inputs"), json_texts(result.inputs)},
                                 {TEXT("injected"), json_array(result.injected)},
                                 {TEXT("carrier_asks"), json_u64(result.carrier_asks)},
                                 {TEXT("checkpoint"), result.checkpoint.length ? json_text(result.checkpoint) : json_null()});
        if (result.held_sends.kind == JSON_OBJECT)
            json_set(&row, TEXT("held_sends"), result.held_sends);
        if (result.unknown.length) {
            suite->unknown++;
            if (!unavailable)
                report_finding(suite, name, *span, TEXT("verify.incomplete"),
                               format("{}: {}", test->name, result.unknown), TEST_ERROR, &result, !failures.count);
            json_set(&row, TEXT("unknown"), json_text(result.unknown));
        } else if (result.failures.count)
            suite->failed++;
        if (suite->platform.length)
            json_set(&row, TEXT("platform"), json_text(suite->platform));
        PUSH(&suite->rows, row);
    }
    return true;
}

static void unread(struct suite *suite, struct slice name, struct syntax_span span, struct slice why) {
    suite->unread++;
    finding(suite, name, span, TEXT("session.refused"), format("{}: {}", name, why));
    PUSH(&suite->lines, format("{}: did not run", name));
}

static struct slice test_summary(uint32_t tests, uint32_t failed, uint32_t unknown) {
    struct slice counts = format("{} tests, {} failed", tests, failed);
    return unknown ? format("{}, {} unknown", counts, unknown) : counts;
}

static void run_target(struct suite *suite, struct slice target) {
    struct slice_set files = {};
    struct file_error error = {};
    if (!path_is_directory(target))
        slice_set_add(&files, target);
    else if (!below(target, &files, &error))
        unread(suite, target, (struct syntax_span){}, error.text);
    else if (!files.count)
        unread(suite, target, (struct syntax_span){}, TEXT("no file in this folder ends in .test.contract"));
    EACH (name, files) {
        struct slice path;
        if (!path_canonical(*name, &path, &error))
            path = *name;
        if (!slice_set_add(&suite->seen, path))
            continue;
        uint32_t tests = suite->tests, failed = suite->failed, unknown = suite->unknown;
        struct syntax_span span = {};
        struct slice why = {};
        if (!run_file(suite, *name, path, &span, &why))
            unread(suite, *name, span, why);
        else
            PUSH(&suite->lines, format("{}: {}", *name, test_summary(suite->tests - tests, suite->failed - failed,
                                                               suite->unknown - unknown)));
    }
}

static void run_on(struct suite *suite, struct slice_list paths, struct slice platform) {
    suite->builds = (struct test_builds){};
    suite->seen = (struct slice_set){};
    suite->lines.count = suite->tests = suite->failed = suite->unknown = suite->unread = 0;
    suite->platform = platform;
    EACH (path, paths)
        run_target(suite, *path);
    if (suite->json)
        return;
    struct slice prefix = platform.length ? format("{}: ", platform) : (struct slice){};
    if (suite->lines.count == 1 && suite->unread) {
        print(format("{}did not run\n", prefix));
        return;
    }
    if (suite->lines.count > 1)
        EACH (line, suite->lines)
            print(format("{}{}\n", prefix, *line));
    print(format("{}{}", prefix, test_summary(suite->tests, suite->failed, suite->unknown)));
    if (suite->unread)
        print(format(", {} of {} files did not run", suite->unread, suite->lines.count));
    print(TEXT("\n"));
}

bool contract_test_verify_load(struct slice app, const struct plan *plan, const struct source_map *map,
                               struct ast_file *out, struct slice *streams, bool *present,
                               struct slice *error) {
    *present = false;
    *streams = TEXT("");
    *out = (struct ast_file){};
    struct slice path = path_join(app, TEXT("app.test.contract"));
    if (!path_is_file(path))
        return true;
    *present = true;
    struct slice text = {};
    struct file_error read = {};
    if (!file_read_text(path, &text, &read)) {
        *error = format("app.test.contract: {}", read.text);
        return false;
    }
    struct ast_file file = {};
    struct syntax_error syntax = {};
    if (!parser_parse(text, &file, &syntax)) {
        *error = format("app.test.contract: [{}] {}", syntax.id, syntax.message);
        return false;
    }
    struct lower_error lower = {};
    if (!collection_check_collection_port(&file, &lower)) {
        *error = format("app.test.contract: {}", lower.message);
        return false;
    }
    if (!file.tests.count) {
        *out = file;
        return true;
    }
    struct slice call_error = {};
    if (!contract_test_check_calls(plan, file.launch, &call_error)) {
        *error = format("app.test.contract: {}", call_error);
        return false;
    }
    EACH (test, file.tests)
        if (!contract_test_check_calls(plan, test->steps, &call_error)) {
            *error = format("app.test.contract: {}", call_error);
            return false;
        }
    const struct sources_sources *sources = map->sources;
    if (sources && sources->manifest.some
        && !selected_streams_for_build(&sources->manifest.value, plan, true, streams, error))
        return false;
    struct syntax_span span = {};
    if (!resolve_addresses(file.launch, sources, &span, error)) {
        *error = format("app.test.contract:{}:{}: {}", span.line, span.col, *error);
        return false;
    }
    EACH (test, file.tests)
        if (!resolve_addresses(test->steps, sources, &span, error)) {
            *error = format("app.test.contract:{}:{}: {}", span.line, span.col, *error);
            return false;
        }
    *out = file;
    return true;
}

static bool known_target(struct slice name) {
    EACH (target, MODULE_TARGETS)
        if (slice_equal(name, *target))
            return true;
    return false;
}

static struct json test_receipt(int argc, char **argv, int64_t started, bool strict,
                                struct slice_list paths, struct slice_list targets) {
    struct slice_list args = {};
    PUSH(&args, TEXT("exact"));
    PUSH(&args, TEXT("test"));
    for (int i = 0; i < argc; i++)
        PUSH(&args, slice_of(argv[i]));
    struct json flags = OBJECT({TEXT("help"), json_bool(false)}, {TEXT("json"), json_bool(true)},
                               {TEXT("strict"), json_bool(strict)});
    struct json options = json_object();
    if (targets.count)
        json_set(&options, TEXT("target"), json_texts(targets));
    struct json input = OBJECT({TEXT("args"), options}, {TEXT("flags"), flags}, {TEXT("host"), json_null()},
                               {TEXT("target"), paths.count ? json_text(paths.at[0]) : json_null()});
    if (paths.count > 1)
        json_set(&input, TEXT("more"), json_texts(SUBLIST(paths, 1, paths.count)));
    return OBJECT({TEXT("tool"), json_text(TEXT("exact"))}, {TEXT("version"), json_text(TEXT("0.1.0"))},
                  {TEXT("argv"), json_texts(args)}, {TEXT("input"), input},
                  {TEXT("elapsed_ms"), json_u64((clock_monotonic() - started) / 1000000)});
}

int contract_test_cli(int argc, char **argv) {
    int64_t started = clock_monotonic();
    struct suite suite = {};
    struct slice_list paths = {}, targets = {}, requested = {};
    struct slice_set seen = {};
    struct slice usage = {};
    for (int i = 0; i < argc; i++) {
        struct slice arg = slice_of(argv[i]);
        if (!suite.json && slice_is(arg, "--json"))
            suite.json = true;
        else if (!suite.strict && slice_is(arg, "--strict"))
            suite.strict = true;
        else if (slice_is(arg, "--target")) {
            struct slice target = i + 1 < argc ? slice_of(argv[++i]) : (struct slice){};
            PUSH(&requested, target);
            if (!known_target(target))
                usage = format("`--target` takes one of {}, not `{}`", slice_join(MODULE_TARGETS, TEXT(", ")), target);
            else if (slice_set_add(&seen, target))
                PUSH(&targets, target);
        } else if (slice_starts(arg, TEXT("-")))
            usage = format("Unsupported test argument {:?}", arg);
        else
            PUSH(&paths, arg);
    }
    struct slice_list entered = paths;
    if (!paths.count)
        PUSH(&paths, TEXT("app.test.contract"));
    if (known_target(paths.at[0]) && targets.count)
        usage = format("`exact test {}` runs the tests on {} itself: leave out `--target`, or leave out `{}` "
                       "to run them without a host", paths.at[0], paths.at[0], paths.at[0]);
    else if (known_target(paths.at[0]))
        usage = format("The C23 test runner cannot launch the {} host", paths.at[0]);
    if (usage.length)
        finding(&suite, TEXT("test"), (struct syntax_span){}, TEXT("cli.argument-malformed"), usage);
    else if (!targets.count)
        run_on(&suite, paths, (struct slice){});
    else
        EACH (target, targets)
            run_on(&suite, paths, *target);
    int status = usage.length ? 2 : suite.errors;
    if (suite.json) {
        if (suite.lines.count > 1 || targets.count > 1) {
            bool ran = false;
            EACH (row, suite.rows)
                ran |= json_member(row, TEXT("unknown")).kind != JSON_STRING;
            if (ran) {
                EACH (item, suite.findings) {
                    struct json lost = json_member(item, TEXT("lost"));
                    if (lost.kind == JSON_STRING && slice_is(lost.string, "Nothing ran."))
                        json_set(item, TEXT("lost"), json_text(TEXT("Its tests did not run.")));
                }
            }
        }
        struct json result = suite.rows.count ? OBJECT({TEXT("tests"), json_array(suite.rows)}) : json_null();
        struct slice verdict = status == 2 ? TEXT("usage") : status ? TEXT("findings") : TEXT("pass");
        struct json report = OBJECT({TEXT("envelope"), json_u64(1)}, {TEXT("verb"), json_text(TEXT("test"))},
                                    {TEXT("verdict"), json_text(verdict)},
                                    {TEXT("exit_code"), json_u64(status)}, {TEXT("result"), result},
                                    {TEXT("findings"), json_array(suite.findings)},
                                    {TEXT("artifacts"), json_array((struct json_list){})},
                                    {TEXT("next"), json_array(suite.next)});
        if (!usage.length)
            json_set(&report, TEXT("receipt"), test_receipt(argc, argv, started, suite.strict, entered, requested));
        print(format("{}\n", json_print_pretty(report)));
    }
    return status;
}
