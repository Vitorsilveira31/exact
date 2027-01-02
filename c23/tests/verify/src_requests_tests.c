// session/verify/src/requests_tests.rs
#include "src_requests_tests.h"

#include "../../compiler/selection/verify/failure_view.h"
#include "../../compiler/selection/verify/served.h"
#include "../../compiler/selection/verify/verify_process_transport.h"
#include "tests_apps_call_data_src_lib.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static bool src_requests_tests_write(struct slice path, struct slice source) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(source.at, 1, source.length, file) == source.length;
    return fclose(file) == 0 && wrote;
}

static struct slice src_requests_tests_temp(void) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-requests-XXXXXX", slice_of(tmp));
    char *path = mkdtemp((char *)pattern.at);
    return path ? slice_of(path) : (struct slice){};
}

static bool src_requests_tests_app(struct slice source, struct slice *app) {
    *app = src_requests_tests_temp();
    return app->length
           && src_requests_tests_write(path_join(*app, TEXT("app.contract")), source);
}

static bool src_requests_tests_remove(struct slice app, bool manifest, bool authored) {
    bool ok = true;
    struct slice contract = path_join(app, TEXT("app.contract"));
    ok = unlink(slice_c(contract)) == 0 && ok;
    if (manifest) {
        struct slice path = path_join(app, TEXT("app.json"));
        ok = unlink(slice_c(path)) == 0 && ok;
    }
    if (authored) {
        struct slice path = path_join(app, TEXT("app.test.contract"));
        ok = unlink(slice_c(path)) == 0 && ok;
    }
    return rmdir(slice_c(app)) == 0 && ok;
}

static bool src_requests_tests_prepare(struct slice source, struct slice *app,
                                       struct verify_app *prepared) {
    if (!src_requests_tests_app(source, app))
        return false;
    struct slice error = {};
    if (verify_prepare(*app, nullptr, false, prepared, &error))
        return true;
    src_requests_tests_remove(*app, false, false);
    return false;
}

static bool src_requests_tests_target_mapping_and_guard_kind(void) {
    struct slice strings[] = {TEXT("item"), TEXT("save")};
    struct resources_row resources[] = {{.name = {0}}};
    struct mutations_row mutations[] = {{.name = {1}}};
    struct plan plan = {
        .strings = {.at = strings, .count = 2, .room = 2},
        .resources = {.at = resources, .count = 1, .room = 1},
        .mutations = {.at = mutations, .count = 1, .room = 1},
    };
    struct verify_failure_target_option item =
        verify_failure_target_of(&plan, TEXT("item"));
    struct verify_failure_target_option save =
        verify_failure_target_of(&plan, TEXT("save"));
    struct verify_failure_target_option missing =
        verify_failure_target_of(&plan, TEXT("missing"));
    struct verify_failure_target resource = {VERIFY_FAILURE_TARGET_RESOURCE, 3};
    struct verify_failure_target tail = {VERIFY_FAILURE_TARGET_TAIL, 3};
    struct verify_failure_target mutation = {VERIFY_FAILURE_TARGET_MUTATION, 3};

    return item.some && item.value.kind == VERIFY_FAILURE_TARGET_RESOURCE
           && item.value.index == 0 && save.some
           && save.value.kind == VERIFY_FAILURE_TARGET_MUTATION
           && save.value.index == 0 && !missing.some
           && verify_failure_target_guards(resource, OPCODE_FAILED_RESOURCE, 3)
           && !verify_failure_target_guards(resource, OPCODE_FAILED_MORE_RESOURCE, 3)
           && verify_failure_target_guards(tail, OPCODE_FAILED_MORE_RESOURCE, 3)
           && !verify_failure_target_guards(tail, OPCODE_FAILED_RESOURCE, 3)
           && verify_failure_target_guards(mutation, OPCODE_FAILED_MUTATION, 3)
           && !verify_failure_target_guards(mutation, OPCODE_FAILED_MUTATION, 2);
}

static bool src_requests_tests_candidate_target_validation(void) {
    struct verify_candidate resource = {.kind = VERIFY_FAILURE_TARGET_RESOURCE,
                                        .target_index = 7};
    struct verify_candidate tail = {.kind = VERIFY_FAILURE_TARGET_TAIL, .target_index = 9};
    struct verify_candidate mutation = {.kind = VERIFY_FAILURE_TARGET_MUTATION,
                                        .target_index = 11};
    struct verify_candidate invalid = {.kind = 3, .target_index = 0};
    struct verify_failure_target_option resource_target =
        verify_failure_candidate_target(&resource);
    struct verify_failure_target_option tail_target = verify_failure_candidate_target(&tail);
    struct verify_failure_target_option mutation_target =
        verify_failure_candidate_target(&mutation);
    return resource_target.some && resource_target.value.kind == VERIFY_FAILURE_TARGET_RESOURCE
           && resource_target.value.index == 7
           && tail_target.some && tail_target.value.kind == VERIFY_FAILURE_TARGET_TAIL
           && tail_target.value.index == 9
           && mutation_target.some
           && mutation_target.value.kind == VERIFY_FAILURE_TARGET_MUTATION
           && mutation_target.value.index == 11
           && !verify_failure_candidate_target(&invalid).some
           && slice_contains(verify_failure_candidate_missing_view(tail_target.value),
                             TEXT("failedMore"))
           && slice_contains(verify_failure_candidate_missing_view(resource_target.value),
                             TEXT("failed"));
}

static bool src_requests_tests_tail_witness(void) {
    struct slice app = {};
    struct verify_app prepared = {};
    struct slice source = TEXT(
        "component App:\n"
        "  resource feed = read(cursor)\n"
        "    pages cursor: string\n"
        "    next page => some(page)\n"
        "    limit 3\n"
        "    as shape string\n"
        "  view:\n"
        "    column:\n"
        "      if pendingMore(feed):\n"
        "        text \"Loading\" testId=\"waiting\"\n"
        "      if failedMore(feed):\n"
        "        text \"Try again\" testId=\"tail\"\n");
    if (!src_requests_tests_prepare(source, &app, &prepared))
        return false;

    struct verify_failure_target_option head =
        verify_failure_target_of(prepared.plan, TEXT("feed"));
    bool valid = head.some
                 && !verify_failure_witness(prepared.plan, head.value).some
                 && slice_is(verify_failure_witness(
                                 prepared.plan,
                                 (struct verify_failure_target){VERIFY_FAILURE_TARGET_TAIL, 0})
                                 .value,
                             "tail");
    bool removed = src_requests_tests_remove(app, false, false);
    return valid && removed;
}

static bool src_requests_tests_shared_view_witness(void) {
    struct slice app = {};
    struct verify_app prepared = {};
    struct slice source = TEXT(
        "type Item = {\n"
        "  title: string,\n"
        "}\n"
        "source load(id: string) -> Item:\n"
        "  url \"https://fixture.example/{id}\"\n"
        "component App:\n"
        "  resource item = load(\"a\") as shape Item else empty()\n"
        "  view:\n"
        "    column:\n"
        "      Badge(id=\"normal\")\n"
        "      if failed(item):\n"
        "        column:\n"
        "          Badge(id=\"failure\")\n"
        "component Badge:\n"
        "  props:\n"
        "    id: string\n"
        "  view:\n"
        "    text id testId=id\n");
    if (!src_requests_tests_prepare(source, &app, &prepared))
        return false;
    struct verify_failure_target_option target =
        verify_failure_target_of(prepared.plan, TEXT("item"));
    struct slice_option witness =
        target.some ? verify_failure_witness(prepared.plan, target.value)
                    : (struct slice_option){};
    bool valid = target.some && prepared.plan->component_uses.count == 2
                 && witness.some && slice_is(witness.value, "failure");
    bool removed = src_requests_tests_remove(app, false, false);
    return valid && removed;
}

static bool src_requests_tests_shared_view_argument_guard(void) {
    static const char source[] =
        "type Item = {\n"
        "  title: string,\n"
        "}\n"
        "source load(id: string) -> Item:\n"
        "  url \"https://fixture.example/{id}\"\n"
        "component App:\n"
        "  resource item = load(\"a\") as shape Item else empty()\n"
        "  view:\n"
        "    column:\n"
        "      Badge(id=\"normal\", show=true)\n"
        "      Badge(id=\"failure\", show=failed(item))\n"
        "component Badge:\n"
        "  props:\n"
        "    id: string\n"
        "    show: bool\n"
        "  view:\n"
        "    column:\n"
        "      GUARD\n";
    static const char *guards[] = {
        "if show:\n        text id testId=id",
        "match some(show):\n"
        "        case some(flag):\n"
        "          if flag:\n"
        "            text id testId=id\n"
        "        case none:\n"
        "          text \"No flag\"",
    };

    for (size_t i = 0; i < sizeof guards / sizeof guards[0]; i++) {
        struct slice app = {};
        struct verify_app prepared = {};
        struct slice rendered =
            slice_replace_first(slice_of(source), TEXT("GUARD"), slice_of(guards[i]));
        if (!src_requests_tests_prepare(rendered, &app, &prepared))
            return false;
        struct verify_failure_target_option target =
            verify_failure_target_of(prepared.plan, TEXT("item"));
        struct slice_option witness =
            target.some ? verify_failure_witness(prepared.plan, target.value)
                        : (struct slice_option){};
        bool valid = target.some && prepared.plan->component_uses.count == 2
                     && witness.some && slice_is(witness.value, "failure");
        bool removed = src_requests_tests_remove(app, false, false);
        if (!valid || !removed)
            return false;
    }
    return true;
}

static bool src_requests_tests_verification_expansion_omits_call_spans(uint32_t uses) {
    struct builder source = {};
    put(&source, TEXT("component App:\n  view:\n    column:\n"));
    for (uint32_t i = 0; i < uses; i++)
        put_format(&source, "      Badge(id=\"badge-{}\")\n", (uint64_t)i);
    put(&source,
        TEXT("component Badge:\n"
             "  props:\n"
             "    id: string\n"
             "  view:\n"
             "    text id testId=id\n"));

    struct ast_file file = {};
    struct syntax_error syntax = {};
    if (!parser_parse_source(built(&source), 0, &file, &syntax))
        return false;
    struct expanded_syntax_error_list_pair development = inline_expand_checked(&file, true);
    struct expanded_syntax_error_list_pair verification =
        inline_expand_checked_for_verification(&file);
    if (development.second.count || verification.second.count
        || development.first.instances.count != uses + 1
        || verification.first.instances.count != development.first.instances.count)
        return false;

    uint32_t call_spans = 0;
    for (uint32_t i = 0; i < development.first.instances.count; i++) {
        const struct instance *with_call = &development.first.instances.at[i];
        const struct instance *without_call = &verification.first.instances.at[i];
        if (!slice_equal(with_call->component, without_call->component)
            || with_call->parent.some != without_call->parent.some
            || (with_call->parent.some && with_call->parent.value != without_call->parent.value))
            return false;
        call_spans += with_call->span.some;
        if (without_call->span.some)
            return false;
    }
    return call_spans == uses;
}

static bool src_requests_tests_verification_expansion(void) {
    return src_requests_tests_verification_expansion_omits_call_spans(50)
           && src_requests_tests_verification_expansion_omits_call_spans(400);
}

static bool src_requests_tests_candidate_is_a_snapshot(void) {
    struct verify_request_checks checks = {};
    struct verify_input path_item = {.kind = VINPUT_OPEN, .url = TEXT("/")};
    struct verify_input_list path = {.at = &path_item, .count = 1, .room = 1};
    uint8_t bytes[] = {'a', 'b'};
    struct verify_work work = {
        .ticket = 9,
        .method = TEXT("call"),
        .url = TEXT("load"),
        .target = TEXT("item"),
        .body_bytes = {.at = bytes, .count = 2, .room = 2},
    };
    verify_failure_candidate_add(&checks, VERIFY_FAILURE_TARGET_RESOURCE, 4, TEXT("item"),
                                 &path, 10, 11, true, 2, &work);
    if (checks.candidates.count != 1)
        return false;

    path_item.url = TEXT("/changed");
    bytes[0] = 'z';
    const struct verify_candidate *candidate = &checks.candidates.at[0];
    return candidate->path.count == 1
           && slice_is(candidate->path.at[0].url, "/")
           && candidate->work.body_bytes.count == 2
           && candidate->work.body_bytes.at[0] == 'a'
           && candidate->work.body_bytes.at[1] == 'b'
           && candidate->base == 10 && candidate->key == 11 && candidate->call
           && candidate->failure_kind == 2;
}

static bool src_requests_tests_app_call_failure_law_one(bool dependent, uint32_t calls) {
    struct builder source = {};
    put(&source,
        TEXT("type Item = {\n  title: string,\n}\n"
             "component Calls:\n"));
    for (uint32_t n = 0; n < calls; n++) {
        if (dependent) {
            put_format(&source,
                       "  resource first{} = load(\"{}\") as shape Item else empty(title=\"Pending\")\n",
                       (uint64_t)n, (uint64_t)n);
            put_format(&source,
                       "  resource item{} = load(first{}.title) as shape Item else empty()\n",
                       (uint64_t)n, (uint64_t)n);
        } else {
            put_format(&source,
                       "  resource item{} = load(\"{}\") as shape Item else empty()\n",
                       (uint64_t)n, (uint64_t)n);
        }
    }
    put(&source, TEXT("  view:\n    column:\n"));
    for (uint32_t n = 0; n < calls; n++) {
        if (dependent)
            put_format(&source, "      text `${{failed(first{})}}`\n", (uint64_t)n);
        put_format(&source, "      text `${{failed(item{})}}`\n", (uint64_t)n);
    }

    struct slice app = {};
    if (!src_requests_tests_app(built(&source), &app))
        return false;
    struct verify_world_carrier carrier = tests_apps_call_data_src_lib_carrier();
    struct verify_run_options options = {.answers = &carrier};
    struct json args =
        OBJECT({TEXT("depth"), json_u64(0)}, {TEXT("states"), json_u64(1)});
    struct cli_outcome outcome = {};
    bool ran = verify_run_hostless_cancellable_with_options(app, &args, &options, &outcome,
                                                            nullptr);
    const struct json *claims = json_get(&outcome.result, TEXT("claims"));
    struct slice expected = format("{} app-call failure outcomes delivered for {} live app-call releases",
                                   dependent ? 9 * (uint64_t)calls : 3 * (uint64_t)calls,
                                   dependent ? 3 * (uint64_t)calls : (uint64_t)calls);
    bool found = false;
    if (claims && claims->kind == JSON_ARRAY)
        for (uint32_t i = 0; i < claims->array.count; i++) {
            const struct json *fact = json_get(&claims->array.at[i], TEXT("fact"));
            const struct json *detail = json_get(&claims->array.at[i], TEXT("detail"));
            if (fact && fact->kind == JSON_STRING && slice_is(fact->string, "requests")
                && detail && detail->kind == JSON_STRING
                && slice_contains(detail->string, expected)) {
                found = true;
                break;
            }
        }
    bool removed = src_requests_tests_remove(app, false, false);
    return ran && outcome.findings.count == 0 && found && removed;
}

static bool src_requests_tests_app_call_failure_laws(void) {
    for (uint32_t calls = 1; calls <= 8; calls *= 8)
        if (!src_requests_tests_app_call_failure_law_one(false, calls)
            || !src_requests_tests_app_call_failure_law_one(true, calls))
            return false;
    return true;
}

static bool src_requests_tests_missing_clipboard_grant_is_refused(void) {
    struct slice app = {};
    struct slice source = TEXT(
        "component App:\n"
        "  action copy:\n"
        "    copyText(\"A1\")\n"
        "  view:\n"
        "    button(\"Copy\", press=copy)\n");
    if (!src_requests_tests_app(source, &app))
        return false;
    struct verify_app prepared = {};
    struct slice error = {};
    bool prepared_ok = verify_prepare(app, nullptr, false, &prepared, &error);
    bool removed = src_requests_tests_remove(app, false, false);
    return !prepared_ok && slice_contains(error, TEXT("clipboard.write")) && removed;
}

static bool src_requests_tests_http_release_fixture(uint32_t count, bool hidden, struct slice *app,
                                                    struct verify_app *prepared) {
    struct builder source = {};
    put(&source,
        TEXT("type Item = {\n  title: string,\n}\n"
             "source load(id: string) -> Item:\n"
             "  url \"https://fixture.example/{id}\"\n"
             "component Requests:\n"));
    for (uint32_t n = 0; n < count; n++)
        put_format(&source,
                   "  resource item{} = load(\"{}\") as shape Item else empty()\n",
                   (uint64_t)n, (uint64_t)n);
    put(&source, TEXT("  view:\n    column:\n"));
    for (uint32_t n = 0; n < count; n++) {
        if (hidden)
            put_format(&source,
                       "      if item{}.title == \"Loaded\":\n"
                       "        if failed(item{}):\n"
                       "          text \"Failed\" testId=\"failure{}\"\n",
                       (uint64_t)n, (uint64_t)n, (uint64_t)n);
        else
            put_format(&source, "      text `${{failed(item{})}}`\n", (uint64_t)n);
    }
    return src_requests_tests_prepare(built(&source), app, prepared);
}

static bool src_requests_tests_http_probe_law_and_seeded_duplicate(uint32_t count, bool hidden) {
    struct slice app = {};
    struct verify_app prepared = {};
    if (!src_requests_tests_http_release_fixture(count, hidden, &app, &prepared))
        return false;
    struct verify_world *world = verify_world_new(nullptr);
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    struct slice error = {};
    bool ok = world && verify_make_engine(&prepared, &engine, &collection, &error);
    struct verify_input root = {.kind = VINPUT_OPEN, .url = TEXT("/")};
    struct verify_input_list path = {.at = &root, .count = 1, .room = 1};
    struct slice_list unanswered = {};
    struct verify_drive_result driven = {};
    struct verify_release original = {};
    if (ok)
        ok = verify_drive_engine(&prepared, world, engine, collection, &unanswered, &path,
                                 &original, true, &driven, &error)
             && driven.ok && original.latest.count == count;
    if (!ok) {
        if (world)
            verify_world_drop(world);
        src_requests_tests_remove(app, false, false);
        return false;
    }

    struct verify_walk walk = {.world = world};
    verify_requests_check(&prepared, &walk, &path, &driven.observed, &original);
    bool baseline = walk.requests.requests == count
                    && walk.requests.outcomes == 5 * (uint64_t)count
                    && !walk.requests.fail_gap.length && !walk.requests.gaps.count
                    && walk.requests.candidates.count == (hidden ? 5 * count : 0);
    bool all_replayed = baseline;
    EACH (candidate, walk.requests.candidates)
        all_replayed = all_replayed && candidate->replayed;
    struct slice coverage = verify_facts_request_coverage(&walk.requests, false);
    bool urls_omitted = !slice_contains(coverage, TEXT("fixture.example"));

    struct verify_release seeded = original;
    seeded.latest.at = allocate((count + 1) * sizeof *seeded.latest.at);
    memcpy(seeded.latest.at, original.latest.at, count * sizeof *seeded.latest.at);
    seeded.latest.at[count] = original.latest.at[0];
    seeded.latest.count = seeded.latest.room = count + 1;
    struct verify_walk mutated = {.world = world};
    verify_requests_check(&prepared, &mutated, &path, &driven.observed, &seeded);
    bool mutation_refused = mutated.requests.requests == count + 1
                            && mutated.requests.outcomes == 5 * (uint64_t)(count + 1);
    if (!baseline || !all_replayed || !mutation_refused)
        print_error(format("HTTP probes (hidden={}): {} releases, {} outcomes, {} candidates; {}; {}\n",
                           (uint64_t)hidden, walk.requests.requests, walk.requests.outcomes,
                           (uint64_t)walk.requests.candidates.count, walk.requests.fail_gap,
                           walk.requests.gaps.count ? walk.requests.gaps.at[0].why : TEXT("")));

    verify_world_drop(world);
    bool removed = src_requests_tests_remove(app, false, false);
    return baseline && all_replayed && urls_omitted && mutation_refused && removed;
}

static bool src_requests_tests_app_call_release_fixture(struct slice *app,
                                                        struct verify_app *prepared,
                                                        struct verify_world **world,
                                                        struct verify_drive_result *driven,
                                                        struct verify_input_list *path) {
    struct slice source = TEXT(
        "type Item = {\n"
        "  title: string,\n"
        "}\n"
        "component Calls:\n"
        "  resource item = load(\"value\") as shape Item else empty()\n"
        "  view:\n"
        "    column:\n"
        "      if failed(item):\n"
        "        text \"Failed\" testId=\"failure\"\n");
    if (!src_requests_tests_prepare(source, app, prepared))
        return false;
    struct verify_world_carrier carrier = tests_apps_call_data_src_lib_carrier();
    *world = verify_world_new(&carrier);
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    struct slice error = {};
    bool ok = *world && verify_make_engine(prepared, &engine, &collection, &error);
    struct verify_input *root = NEW(struct verify_input);
    *root = (struct verify_input){.kind = VINPUT_OPEN, .url = TEXT("/")};
    *path = (struct verify_input_list){.at = root, .count = 1, .room = 1};
    struct slice_list unanswered = {};
    struct verify_release released = {};
    if (ok)
        ok = verify_drive_engine(prepared, *world, engine, collection, &unanswered, path,
                                 &released, true, driven, &error)
             && driven->ok && released.calls.latest.count == 1;
    driven->released = released;
    if (!ok) {
        if (*world)
            verify_world_drop(*world);
        src_requests_tests_remove(*app, false, false);
    }
    return ok;
}

static bool src_requests_tests_app_call_seeded_duplicate_and_cancelled_boundary(void) {
    struct slice app = {};
    struct verify_app prepared = {};
    struct verify_world *world = nullptr;
    struct verify_drive_result driven = {};
    struct verify_input_list path = {};
    if (!src_requests_tests_app_call_release_fixture(&app, &prepared, &world, &driven, &path))
        return false;
    struct verify_walk baseline = {.world = world};
    verify_calls_failures_check(&prepared, &baseline, &path, &driven.observed,
                                &driven.released);
    bool normal = baseline.requests.app_releases == 1
                  && baseline.requests.app_outcomes == 3;

    struct verify_release seeded = driven.released;
    seeded.calls.latest.at = allocate(2 * sizeof *seeded.calls.latest.at);
    seeded.calls.latest.at[0] = driven.released.calls.latest.at[0];
    seeded.calls.latest.at[1] = driven.released.calls.latest.at[0];
    seeded.calls.latest.count = seeded.calls.latest.room = 2;
    struct verify_walk duplicate = {.world = world};
    verify_calls_failures_check(&prepared, &duplicate, &path, &driven.observed, &seeded);
    bool extra_detected = duplicate.requests.app_releases == 2
                          && duplicate.requests.app_outcomes == 6;

    struct verify_release cancelled = driven.released;
    uint64_t ticket = cancelled.calls.latest.at[0];
    PUSH(&cancelled.calls.cancelled_at_release, ticket);
    struct verify_walk skipped = {.world = world};
    verify_calls_failures_check(&prepared, &skipped, &path, &driven.observed, &cancelled);
    bool cancellation_is_counted = skipped.requests.app_releases == 0
                                   && skipped.requests.app_outcomes == 0
                                   && skipped.requests.app_cancelled == 1;
    verify_world_drop(world);
    bool removed = src_requests_tests_remove(app, false, false);
    return normal && extra_detected && cancellation_is_counted && removed;
}

static bool src_requests_tests_spent_delivery_refusals_do_not_abort_probes(void) {
    struct slice fixture =
        path_join(root_checkout(), TEXT("session/tests/refused-reply.contract"));
    struct slice source = {};
    struct file_error io = {};
    if (!file_read_text(fixture, &source, &io))
        return false;
    struct slice app = {};
    struct verify_app prepared = {};
    if (!src_requests_tests_prepare(source, &app, &prepared))
        return false;
    struct verify_world *world = verify_world_new(nullptr);
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    struct slice error = {};
    bool ready = world && verify_make_engine(&prepared, &engine, &collection, &error);
    struct verify_input *root = NEW(struct verify_input);
    *root = (struct verify_input){.kind = VINPUT_OPEN, .url = TEXT("/")};
    struct verify_input_list path = {.at = root, .count = 1, .room = 1};
    struct slice_list unanswered = {};
    struct verify_release released = {};
    struct verify_drive_result driven = {};
    if (ready)
        ready = verify_drive_engine(&prepared, world, engine, collection, &unanswered, &path,
                                    &released, true, &driven, &error)
                && driven.ok;
    struct verify_walk walk = {.world = world};
    if (ready)
        verify_requests_check(&prepared, &walk, &path, &driven.observed, &released);
    bool completed = ready && walk.requests.outcomes == 5
                     && !walk.requests.fail_gap.length;
    if (world)
        verify_world_drop(world);
    bool removed = src_requests_tests_remove(app, false, false);
    if (!completed || !removed)
        return false;

    struct slice source_call = slice_replace_first(
        source, TEXT("source load() -> Item:\n  url \"https://fixture.example/item\"\n\n"),
        (struct slice){});
    struct slice call_app = {};
    struct verify_app call_prepared = {};
    if (!src_requests_tests_prepare(source_call, &call_app, &call_prepared))
        return false;
    struct verify_world_carrier carrier = tests_apps_call_data_src_lib_carrier();
    struct verify_world *call_world = verify_world_new(&carrier);
    engine = nullptr;
    collection = nullptr;
    ready = call_world
            && verify_make_engine(&call_prepared, &engine, &collection, &error);
    struct verify_release call_release = {};
    struct verify_drive_result call_driven = {};
    if (ready)
        ready = verify_drive_engine(&call_prepared, call_world, engine, collection,
                                    &unanswered, &path, &call_release, true, &call_driven,
                                    &error)
                && call_driven.ok;
    struct verify_walk call_walk = {.world = call_world};
    if (ready)
        verify_calls_failures_check(&call_prepared, &call_walk, &path, &call_driven.observed,
                                    &call_release);
    bool call_completed = ready && call_walk.requests.app_outcomes == 3
                          && !call_walk.requests.app_gap.length;
    if (call_world)
        verify_world_drop(call_world);
    bool call_removed = src_requests_tests_remove(call_app, false, false);
    return call_completed && call_removed;
}

static bool src_requests_tests_provider_refusals_are_distinct(void) {
    struct slice app = {};
    struct verify_app prepared = {};
    struct slice source = TEXT(
        "type Item = { title: string }\n"
        "source load() -> Item:\n"
        "  url \"https://fixture.invalid/item\"\n"
        "component App:\n"
        "  resource item = load() as shape Item else empty(title=\"\")\n"
        "  resource label = formatTitle(item.title) as shape string else empty()\n"
        "  view:\n"
        "    text label\n");
    if (!src_requests_tests_prepare(source, &app, &prepared))
        return false;
    struct verify_world_provider_options options = {
        .app = app,
        .plan = prepared.plan,
        .checkout = TEXT("."),
    };
    struct verify_world *world = nullptr;
    enum verify_world_provider_kind kind = VERIFY_WORLD_PROVIDER_NONE;
    struct slice error = {};
    bool refused = !verify_world_provider_new(&options, &world, &kind, &error)
                   && !world && kind == VERIFY_WORLD_PROVIDER_PROCESS_MODULE_ABSENT
                   && slice_contains(error, TEXT("data/Cargo.toml"));
    struct slice executable = path_join(app, TEXT("carrier-does-not-exist"));
    const char *spawn_error = nullptr;
    struct verify_process_transport *process =
        verify_process_transport_spawn(slice_c(executable), nullptr, 0, &spawn_error);
    bool launch_refused = process == nullptr && spawn_error
                          && slice_contains(slice_of(spawn_error), TEXT("the carrier did not start"));
    free((void *)spawn_error);
    bool removed = src_requests_tests_remove(app, false, false);
    return refused && launch_refused && removed;
}

static bool src_requests_tests_collection_engine_stays_ephemeral(void) {
    struct slice checkout = root_checkout();
    struct slice source_path =
        path_join(checkout, TEXT("apps/notes/release/app.contract"));
    struct slice manifest_path =
        path_join(checkout, TEXT("apps/notes/release/app.json"));
    struct slice source = {}, manifest = {};
    struct file_error io = {};
    if (!file_read_text(source_path, &source, &io)
        || !file_read_text(manifest_path, &manifest, &io))
        return false;

    struct slice app = src_requests_tests_temp();
    if (!app.length)
        return false;
    bool wrote = src_requests_tests_write(path_join(app, TEXT("app.contract")), source)
                 && src_requests_tests_write(path_join(app, TEXT("app.json")), manifest);
    struct verify_app prepared = {};
    struct slice error = {};
    bool ready = wrote && verify_prepare(app, nullptr, false, &prepared, &error)
                 && prepared.collection != nullptr;
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    if (ready)
        ready = verify_make_engine(&prepared, &engine, &collection, &error)
                && collection != nullptr;
    struct file_information info = {};
    struct file_error status_error = {};
    bool no_persistent_data =
        !file_status(path_join(path_join(app, TEXT(".exact")), TEXT("data")), &info,
                     &status_error)
        && status_error.kind == FILE_NOT_FOUND;
    struct slice contract = path_join(app, TEXT("app.contract"));
    struct slice manifest_file = path_join(app, TEXT("app.json"));
    bool removed = unlink(slice_c(contract)) == 0 && unlink(slice_c(manifest_file)) == 0
                   && rmdir(slice_c(app)) == 0;
    return ready && no_persistent_data && removed;
}

static bool src_requests_tests_authored_stream_delivery_depth(void) {
    struct slice app = {};
    struct slice source = TEXT(
        "source chat() -> string:\n"
        "  url \"https://chat.example/messages\"\n"
        "component Chat:\n"
        "  state history = \"\"\n"
        "  resource message = chat() as shape string else empty()\n"
        "  action received:\n"
        "    history = history + message\n"
        "  view:\n"
        "    text history\n");
    if (!src_requests_tests_app(source, &app))
        return false;
    struct slice manifest = path_join(app, TEXT("app.json"));
    struct slice tests = path_join(app, TEXT("app.test.contract"));
    struct slice manifest_text = TEXT(
        "{\"app\":{\"id\":\"dev.exact.chat\",\"name\":\"Chat\"},"
        "\"event_streams\":{\"message\":{\"on_event\":\"received\"}}}");
    struct slice test_text = TEXT(
        "answer events \"message\" with [at 99 \"Hi\", at 100 \"!\"]\n"
        "test \"both\":\n"
        "  clock +100\n"
        "  expect state history == \"Hi!\"\n"
        "test \"too soon\":\n"
        "  clock +99\n"
        "  expect state history == \"Hi!\"\n");
    bool wrote = src_requests_tests_write(manifest, manifest_text)
                 && src_requests_tests_write(tests, test_text);
    struct json args = OBJECT({TEXT("depth"), json_u64(0)});
    struct cli_outcome outcome = {};
    if (wrote)
        outcome = verify_lib_run_with_prepared(app, &args, nullptr, nullptr, nullptr);
    const struct json *world = json_get(&outcome.result, TEXT("world"));
    const struct json *properties = json_get(&outcome.result, TEXT("properties"));
    bool omits_stream_events = false, held_both = false, false_too_soon = false;
    if (world && world->kind == JSON_ARRAY)
        for (uint32_t i = 0; i < world->array.count; i++)
            if (world->array.at[i].kind == JSON_STRING
                && slice_contains(world->array.at[i].string, TEXT("omits stream events")))
                omits_stream_events = true;
    if (properties && properties->kind == JSON_ARRAY)
        for (uint32_t i = 0; i < properties->array.count; i++) {
            const struct json *fact = json_get(&properties->array.at[i], TEXT("fact"));
            const struct json *verdict =
                json_get(&properties->array.at[i], TEXT("verdict"));
            if (!fact || fact->kind != JSON_STRING || !verdict || verdict->kind != JSON_STRING)
                continue;
            held_both = held_both
                        || (slice_is(fact->string, "both")
                            && slice_is(verdict->string, "held"));
            false_too_soon = false_too_soon
                             || (slice_is(fact->string, "too soon")
                                 && slice_is(verdict->string, "false"));
        }
    bool removed = src_requests_tests_remove(app, true, true);
    return wrote && outcome.findings.count == 0 && omits_stream_events && held_both
           && false_too_soon && removed;
}

static bool src_requests_tests_report(const char *name, bool passed) {
    if (!passed)
        fprintf(stderr, "request failure subtest failed: %s\n", name);
    return passed;
}

bool verify_test_src_requests_tests(void) {
    bool passed = true;
    passed = src_requests_tests_report(
                 "target mapping and guard kind",
                 src_requests_tests_target_mapping_and_guard_kind())
             && passed;
    passed = src_requests_tests_report(
                 "candidate target validation",
                 src_requests_tests_candidate_target_validation())
             && passed;
    passed = src_requests_tests_report("tail witness", src_requests_tests_tail_witness())
             && passed;
    passed = src_requests_tests_report("shared view witness",
                                       src_requests_tests_shared_view_witness())
             && passed;
    passed = src_requests_tests_report("shared view argument guard",
                                       src_requests_tests_shared_view_argument_guard())
             && passed;
    passed = src_requests_tests_report("verification expansion",
                                       src_requests_tests_verification_expansion())
             && passed;
    passed = src_requests_tests_report("candidate snapshot",
                                       src_requests_tests_candidate_is_a_snapshot())
             && passed;
    passed = src_requests_tests_report("app-call failure laws",
                                       src_requests_tests_app_call_failure_laws())
             && passed;
    for (uint32_t size = 1; size <= 8; size *= 8) {
        passed = src_requests_tests_report("HTTP probe and seeded duplicate",
                                           src_requests_tests_http_probe_law_and_seeded_duplicate(size, false))
                 && passed;
        passed = src_requests_tests_report("hidden HTTP failure replay",
                                           src_requests_tests_http_probe_law_and_seeded_duplicate(size, true))
                 && passed;
    }
    passed = src_requests_tests_report(
                 "app-call seeded duplicate and cancelled boundary",
                 src_requests_tests_app_call_seeded_duplicate_and_cancelled_boundary())
             && passed;
    passed = src_requests_tests_report(
                 "spent-delivery refusals",
                 src_requests_tests_spent_delivery_refusals_do_not_abort_probes())
             && passed;
    passed = src_requests_tests_report(
                 "missing clipboard grant",
                 src_requests_tests_missing_clipboard_grant_is_refused())
             && passed;
    passed = src_requests_tests_report("provider refusals",
                                       src_requests_tests_provider_refusals_are_distinct())
             && passed;
    passed = src_requests_tests_report(
                 "ephemeral collection engine",
                 src_requests_tests_collection_engine_stays_ephemeral())
             && passed;
    passed = src_requests_tests_report(
                 "authored stream delivery depth",
                 src_requests_tests_authored_stream_delivery_depth())
             && passed;
    return passed;
}
