// Source: session/verify/tests/support/app_calls.rs.
#include "tests_support_app_calls.h"

#include "tests_apps_call_data_src_lib.h"
#include "../../compiler/selection/session-carried.h"
#include "../../compiler/selection/session-state-internal.h"
#include "../../compiler/selection/session-startup.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

struct tests_support_app_calls_mock {
    struct verify_world_heard pending;
    uint64_t key;
    uint64_t issued_ticket;
    uint32_t issued_count;
    bool ready;
    bool fail;
    bool changed_on_duplicate;
};

static bool tests_support_app_calls_remove(struct slice path) {
    DIR *directory = opendir(slice_c(path));
    if (!directory)
        return unlink(slice_c(path)) == 0 || rmdir(slice_c(path)) == 0;
    bool ok = true;
    struct dirent *entry;
    while ((entry = readdir(directory)) != nullptr) {
        if (slice_is(slice_of(entry->d_name), ".") || slice_is(slice_of(entry->d_name), ".."))
            continue;
        struct slice child = path_join(path, slice_of(entry->d_name));
        struct stat status = {};
        if (lstat(slice_c(child), &status) != 0) {
            ok = false;
        } else if (S_ISDIR(status.st_mode)) {
            ok = tests_support_app_calls_remove(child) && ok;
        } else {
            ok = unlink(slice_c(child)) == 0 && ok;
        }
    }
    closedir(directory);
    return rmdir(slice_c(path)) == 0 && ok;
}

static bool tests_support_app_calls_write(struct slice path, struct slice contents) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(contents.at, 1, contents.length, file) == contents.length;
    return fclose(file) == 0 && wrote;
}

static bool tests_support_app_calls_fixture(struct slice app, struct slice fixture,
                                            struct slice checkout) {
    struct slice apps = path_join(checkout, TEXT("session/verify/tests/apps"));
    struct slice source_path = path_join(path_join(apps, fixture), TEXT("app.contract"));
    struct slice source = {}, manifest = {}, module = {};
    struct file_error io = {};
    if (!file_read_text(source_path, &source, &io)
        || !file_read_text(path_join(apps, TEXT("call-data/Cargo.toml")), &manifest, &io)
        || !file_read_text(path_join(apps, TEXT("call-data/src/lib.rs")), &module, &io))
        return false;
    if (!directory_make_all(path_join(app, TEXT("data/src")), &io))
        return false;
    struct slice seam = path_join(checkout, TEXT("data/seam"));
    manifest = slice_replace(manifest, TEXT("\"../../../../../data/seam\""), json_print(json_text(seam)));
    return tests_support_app_calls_write(path_join(app, TEXT("app.contract")), source)
           && tests_support_app_calls_write(path_join(app, TEXT("data/Cargo.toml")), manifest)
           && tests_support_app_calls_write(path_join(app, TEXT("data/src/lib.rs")), module);
}

static struct api_reply tests_support_app_calls_reply(struct tests_support_app_calls_mock *mock,
                                                      struct slice source, struct u8_list args) {
    if (mock->fail)
        return (struct api_reply){
            .kind = API_REPLY_CALLED,
            .called = {
                .ok = false,
                .error = api_call_failure_new(API_CALL_FAILURE_KIND_UNKNOWN_SOURCE, source),
            },
        };
    return tests_apps_call_data_src_lib_carrier().answer(nullptr, source, args);
}

static bool tests_support_app_calls_stateful(void *opaque, struct slice source) {
    (void)source;
    return ((struct tests_support_app_calls_mock *)opaque)->changed_on_duplicate;
}

static bool tests_support_app_calls_issued(void *opaque, const struct data_capability *capability,
                                           struct slice target, struct slice source,
                                           struct u8_list args, struct api_reply *out) {
    (void)target;
    struct tests_support_app_calls_mock *mock = opaque;
    if (mock->changed_on_duplicate) {
        if (mock->issued_ticket == capability->info.ticket)
            mock->issued_count++;
        else {
            mock->issued_ticket = capability->info.ticket;
            mock->issued_count = 1;
        }
        if (mock->issued_count > 1) {
            struct plan_value field = plan_value_str(TEXT("Duplicate reply"));
            struct plan_value result =
                plan_value_record((struct plan_value_list){&field, 1, 1});
            *out = (struct api_reply){
                .kind = API_REPLY_CALLED,
                .called = {.ok = true, .value = plan_value_to_bytes(&result)},
            };
            return true;
        }
    }
    *out = tests_support_app_calls_reply(mock, source, args);
    return true;
}

static bool tests_support_app_calls_ask(void *opaque, uint64_t key, struct slice source,
                                        struct u8_list args, struct slice *error) {
    struct tests_support_app_calls_mock *mock = opaque;
    if (mock->ready) {
        *error = TEXT("mock boundary has an unread reply");
        return false;
    }
    mock->key = key;
    mock->pending = (struct verify_world_heard){
        .kind = VERIFY_WORLD_ANSWERED,
        .key = key,
        .reply = tests_support_app_calls_reply(mock, source, args),
    };
    mock->ready = true;
    return true;
}

static bool tests_support_app_calls_receive(void *opaque, uint64_t timeout_ms,
                                            struct verify_world_heard *out) {
    (void)timeout_ms;
    struct tests_support_app_calls_mock *mock = opaque;
    if (!mock->ready)
        return false;
    *out = mock->pending;
    mock->pending = (struct verify_world_heard){};
    mock->ready = false;
    return true;
}

static struct verify_world_carrier tests_support_app_calls_mock_carrier(
    struct tests_support_app_calls_mock *mock) {
    return (struct verify_world_carrier){
        .context = mock,
        .issued = tests_support_app_calls_issued,
        .stateful = tests_support_app_calls_stateful,
        .ask = tests_support_app_calls_ask,
        .receive = tests_support_app_calls_receive,
    };
}

static struct cli_outcome tests_support_app_calls_run(struct slice app, struct slice checkout,
                                                      uint64_t depth,
                                                      struct verify_world_carrier *process) {
    struct verify_run_options options = {.checkout = checkout, .process = process};
    struct cli_outcome out = {};
    struct json args = OBJECT({TEXT("depth"), json_u64(depth)});
    if (!verify_run_hostless_cancellable_with_options(app, &args, &options, &out, nullptr))
        return (struct cli_outcome){};
    if (out.findings.count && out.result.kind != JSON_OBJECT)
        print_error(format("{}: {}\n", app, json_print(out.findings.at[0])));
    return out;
}

static const struct json *tests_support_app_calls_fact(const struct json *result,
                                                       struct slice name) {
    const struct json *claims = json_get(result, TEXT("claims"));
    if (!claims || claims->kind != JSON_ARRAY)
        return nullptr;
    EACH (claim, claims->array) {
        const struct json *fact = json_get(claim, TEXT("fact"));
        if (fact && fact->kind == JSON_STRING && slice_equal(fact->string, name))
            return claim;
    }
    return nullptr;
}

static bool tests_support_app_calls_has(struct slice text, const char *part) {
    return slice_contains(text, slice_of(part));
}

static bool tests_support_app_calls_failure_world(struct slice checkout, struct slice temp) {
    struct slice shown_app = path_join(temp, TEXT("shown"));
    struct slice hidden_app = path_join(temp, TEXT("hidden"));
    if (!directory_make_all(shown_app, nullptr) || !directory_make_all(hidden_app, nullptr)
        || !tests_support_app_calls_fixture(shown_app, TEXT("call-shown"), checkout)
        || !tests_support_app_calls_fixture(hidden_app, TEXT("call-hidden"), checkout))
        return false;
    struct cli_outcome shown = tests_support_app_calls_run(shown_app, checkout, 0, nullptr);
    struct cli_outcome hidden = tests_support_app_calls_run(hidden_app, checkout, 0, nullptr);
    const struct json *held = tests_support_app_calls_fact(&shown.result, TEXT("requests"));
    const struct json *unheld = tests_support_app_calls_fact(&hidden.result, TEXT("requests"));
    const struct json *held_detail = held ? json_get(held, TEXT("detail")) : nullptr;
    const struct json *unheld_detail = unheld ? json_get(unheld, TEXT("detail")) : nullptr;
    return held && unheld && held_detail && held_detail->kind == JSON_STRING
           && unheld_detail && unheld_detail->kind == JSON_STRING
           && json_get(held, TEXT("verdict"))
           && slice_is(json_get(held, TEXT("verdict"))->string, "held")
           && json_get(unheld, TEXT("verdict"))
           && slice_is(json_get(unheld, TEXT("verdict"))->string, "false")
           && tests_support_app_calls_has(held_detail->string, "3 app-call failure outcomes")
           && tests_support_app_calls_has(unheld_detail->string, "no active failure presentation");
}

static bool tests_support_app_calls_seeded_failure_boundary(struct slice checkout, struct slice temp) {
    struct slice app = path_join(temp, TEXT("failure-seeded"));
    if (!directory_make_all(app, nullptr)
        || !tests_support_app_calls_fixture(app, TEXT("call-hidden"), checkout))
        return false;
    struct tests_support_app_calls_mock mock = {.fail = true};
    struct verify_world_carrier carrier = tests_support_app_calls_mock_carrier(&mock);
    struct cli_outcome out = tests_support_app_calls_run(app, checkout, 0, &carrier);
    const struct json *claim = tests_support_app_calls_fact(&out.result, TEXT("requests"));
    const struct json *verdict = claim ? json_get(claim, TEXT("verdict")) : nullptr;
    const struct json *detail = claim ? json_get(claim, TEXT("detail")) : nullptr;
    return verdict && verdict->kind == JSON_STRING && slice_is(verdict->string, "false")
           && detail && detail->kind == JSON_STRING
           && tests_support_app_calls_has(detail->string, "no active failure presentation");
}

static bool tests_support_app_calls_session_restore(struct slice app);
static bool tests_support_app_calls_session_shows(struct session_state *state, struct slice test_id,
                                                  struct slice expected);

static bool tests_support_app_calls_ordering(struct slice checkout, struct slice temp) {
    struct slice once_app = path_join(temp, TEXT("once"));
    struct slice stale_app = path_join(temp, TEXT("stale"));
    if (!directory_make_all(once_app, nullptr) || !directory_make_all(stale_app, nullptr)
        || !tests_support_app_calls_fixture(once_app, TEXT("call-once"), checkout)
        || !tests_support_app_calls_fixture(stale_app, TEXT("call-stale"), checkout))
        return false;
    struct cli_outcome once = tests_support_app_calls_run(once_app, checkout, 1, nullptr);
    struct cli_outcome stale = tests_support_app_calls_run(stale_app, checkout, 1, nullptr);
    const struct json *one = tests_support_app_calls_fact(&once.result, TEXT("single-results"));
    const struct json *two = tests_support_app_calls_fact(&stale.result, TEXT("single-results"));
    const struct json *one_detail = one ? json_get(one, TEXT("detail")) : nullptr;
    const struct json *two_detail = two ? json_get(two, TEXT("detail")) : nullptr;
    bool receipts = one && two && one_detail && one_detail->kind == JSON_STRING
           && two_detail && two_detail->kind == JSON_STRING
           && json_get(one, TEXT("verdict"))
           && slice_is(json_get(one, TEXT("verdict"))->string, "held")
           && json_get(two, TEXT("verdict"))
           && slice_is(json_get(two, TEXT("verdict"))->string, "held")
           && tests_support_app_calls_has(one_detail->string, "app-call schedules")
           && tests_support_app_calls_has(one_detail->string, "1 superseded")
           && tests_support_app_calls_has(two_detail->string, "1 restore pairs");
    if (!receipts)
        return false;
    if (!tests_support_app_calls_session_restore(once_app)) {
        fputs("restoring pending and answered session calls failed\n", stderr);
        return false;
    }

    struct verify_app prepared = {};
    struct slice error = {};
    if (!verify_prepare(stale_app, nullptr, false, &prepared, &error))
        return false;
    struct verify_world_carrier answers = tests_apps_call_data_src_lib_carrier();
    struct verify_world_provider_options provider = {
        .app = stale_app,
        .plan = prepared.plan,
        .answers = &answers,
    };
    struct verify_world *world = nullptr;
    enum verify_world_provider_kind provider_kind = VERIFY_WORLD_PROVIDER_NONE;
    if (!verify_world_provider_new(&provider, &world, &provider_kind, &error)
        || provider_kind != VERIFY_WORLD_PROVIDER_ANSWERS)
        return false;

    struct core_engine_core_engine *older = nullptr, *current = nullptr;
    struct verify_collection_engine *older_collection = nullptr, *current_collection = nullptr;
    struct slice opened = {};
    struct model_refusal refusal = {};
    bool ok = verify_make_engine(&prepared, &older, &older_collection, &error)
              && verify_make_engine(&prepared, &current, &current_collection, &error)
              && core_engine_core_engine_open(older, TEXT("/"), &opened, &refusal)
              && core_engine_core_engine_open(current, TEXT("/next"), &opened, &refusal);
    struct api_call_data_capability_list old_calls = {};
    struct session_engine_factory factory = session_startup_factory(stale_app);
    struct session_state *state = nullptr;
    if (ok) {
        old_calls = core_engine_core_engine_take_calls(older);
        state = session_state_new(current, &factory, stale_app, TEXT("restored"), stale_app);
        session_state_absorb(state, false, 0, (struct api_reply){});
        ok = old_calls.count == 1 && state->held.count == 1 && state->asked.count == 1;
    }
    if (ok) {
        const struct api_call_data_capability *retired = &old_calls.at[0];
        const struct session_book_entry *entry = &state->held.at[0];
        struct api_call_data_capability live = {.capability = entry->capability,
                                                .target = entry->seen.target,
                                                .source = entry->seen.url,
                                                .args = entry->seen.body};
        struct verify_release release = {};
        struct verify_observed before = {}, after = {};
        uint64_t turn = core_engine_core_engine_next_turn_index(current);
        enum verdict admission = VERDICT_ACCEPTED;
        ok = retired->capability.info.session == live.capability.info.session
             && retired->capability.info.ticket == live.capability.info.ticket
             && retired->capability.info.generation != live.capability.info.generation
             && !u8_list_equal(retired->args, live.args)
             && !core_engine_core_engine_check_reply_admitted(current, &retired->capability, &admission)
             && admission == VERDICT_STALE_GENERATION
             && verify_key_observe(current, prepared.plan,
                                   core_engine_core_engine_url(current), world, &release, &before);
        if (ok) {
            struct api_reply reply = verify_world_arrival(world, retired);
            ok = session_state_answer(state, retired->capability.info, reply)
                     == VERDICT_STALE_GENERATION
                 && verify_key_observe(current, prepared.plan,
                                       core_engine_core_engine_url(current), world, &release,
                                       &after)
                 && before.key == after.key
                 && state->outstanding.count == 1
                 && core_engine_core_engine_turns(current, turn).count == 0;
        }
        if (ok) {
            struct api_reply reply = verify_world_arrival(world, &live);
            ok = session_state_answer(state, live.capability.info, reply)
                     == VERDICT_ACCEPTED
                 && !state->outstanding.count
                 && tests_support_app_calls_session_shows(state, TEXT("item"), TEXT("next"))
                 && core_engine_core_engine_turns(current, turn).count == 1;
        }
    }
    verify_world_drop(world);
    if (older)
        core_engine_core_engine_drop(older);
    if (current)
        core_engine_core_engine_drop(current);
    return ok;
}

static bool tests_support_app_calls_seeded_duplicate_boundary(struct slice checkout,
                                                              struct slice temp) {
    struct slice app = path_join(temp, TEXT("duplicate-seeded"));
    if (!directory_make_all(app, nullptr)
        || !tests_support_app_calls_fixture(app, TEXT("call-once"), checkout))
        return false;
    struct tests_support_app_calls_mock mock = {
        .issued_ticket = UINT64_MAX,
        .changed_on_duplicate = true,
    };
    struct verify_world_carrier carrier = tests_support_app_calls_mock_carrier(&mock);
    struct cli_outcome out = tests_support_app_calls_run(app, checkout, 1, &carrier);
    const struct json *claim = tests_support_app_calls_fact(&out.result, TEXT("single-results"));
    const struct json *verdict = claim ? json_get(claim, TEXT("verdict")) : nullptr;
    const struct json *detail = claim ? json_get(claim, TEXT("detail")) : nullptr;
    return verdict && verdict->kind == JSON_STRING && slice_is(verdict->string, "held")
           && detail && detail->kind == JSON_STRING
           && tests_support_app_calls_has(detail->string, "1 superseded")
           && tests_support_app_calls_has(detail->string, "duplicate");
}

static bool tests_support_app_calls_all_releases(struct slice checkout, struct slice temp) {
    struct slice app = path_join(temp, TEXT("cancelled-later"));
    if (!directory_make_all(app, nullptr)
        || !tests_support_app_calls_fixture(app, TEXT("call-cancelled-later"), checkout))
        return false;
    struct cli_outcome out = tests_support_app_calls_run(app, checkout, 0, nullptr);
    const struct json *claim = tests_support_app_calls_fact(&out.result, TEXT("requests"));
    const struct json *verdict = claim ? json_get(claim, TEXT("verdict")) : nullptr;
    const struct json *detail = claim ? json_get(claim, TEXT("detail")) : nullptr;
    if (!(verdict && verdict->kind == JSON_STRING && slice_is(verdict->string, "held")
          && detail && detail->kind == JSON_STRING
          && tests_support_app_calls_has(
              detail->string,
              "9 app-call failure outcomes delivered for 3 live app-call releases")))
        return false;

    struct tests_support_app_calls_mock mock = {};
    struct verify_world_carrier carrier = tests_support_app_calls_mock_carrier(&mock);
    out = tests_support_app_calls_run(app, checkout, 0, &carrier);
    claim = tests_support_app_calls_fact(&out.result, TEXT("requests"));
    verdict = claim ? json_get(claim, TEXT("verdict")) : nullptr;
    detail = claim ? json_get(claim, TEXT("detail")) : nullptr;
    return verdict && verdict->kind == JSON_STRING && slice_is(verdict->string, "held")
           && detail && detail->kind == JSON_STRING
           && tests_support_app_calls_has(
               detail->string,
               "9 app-call failure outcomes delivered for 3 live app-call releases");
}

static bool tests_support_app_calls_session_shows(struct session_state *state,
                                                  struct slice test_id,
                                                  struct slice expected) {
    struct json until = OBJECT(
        {TEXT("shows"), OBJECT({TEXT("test_id"), json_text(test_id)},
                               {TEXT("text"), json_text(expected)})});
    struct slice seen = {};
    bool met = false;
    return session_state_holds(state, &until, &seen, &met) && met;
}

static bool tests_support_app_calls_session_find(struct session_state *state,
                                                 struct slice test_id, uint32_t *node) {
    struct json question = OBJECT({TEXT("Find"), OBJECT({TEXT("test_id"), json_text(test_id)})});
    struct json op = OBJECT({TEXT("sync"), question});
    struct json answer = {};
    struct session_refused refused = {};
    if (!session_state_handle(state, &op, &answer, &refused) || refused.refused)
        return false;
    const struct json *answered = json_get(&answer, TEXT("answered"));
    const struct json *found = answered ? json_get(answered, TEXT("Node")) : nullptr;
    uint64_t value = 0;
    if (!found || !json_is_u64(found, &value) || value > UINT32_MAX)
        return false;
    *node = (uint32_t)value;
    return true;
}

static bool tests_support_app_calls_session_press(struct session_state *state,
                                                  struct slice test_id) {
    uint32_t node = 0;
    if (!tests_support_app_calls_session_find(state, test_id, &node))
        return false;
    struct api_event event = {.kind = API_EVENT_PRESS, .press = {.node = node}};
    struct json op = OBJECT({TEXT("input"), session_json_event(&event)});
    struct json answer = {};
    struct session_refused refused = {};
    return session_state_handle(state, &op, &answer, &refused) && !refused.refused
           && json_equal(json_member(&answer, TEXT("verdict")), session_json_verdict(VERDICT_ACCEPTED));
}

static bool tests_support_app_calls_session_restore(struct slice app) {
    struct session_engine_factory factory = session_startup_factory(app);
    struct core_engine_core_engine *engine = nullptr;
    struct slice error = {};
    if (!factory.create(factory.context, &engine, &error))
        return false;
    struct session_state *state = session_state_new(engine, &factory, app, TEXT("restore"), app);
    struct channel_sender *inbox_sender = nullptr;
    struct channel_receiver *inbox = nullptr;
    if (!channel_open(sizeof(struct session_message), SIZE_MAX, &inbox_sender, &inbox)) {
        core_engine_core_engine_drop(state->engine);
        return false;
    }

    struct session_carrier *carrier = nullptr;
    struct session_message held[3] = {};
    uint32_t received = 0;
    struct json answer = {};
    struct session_refused refused = {};
    struct json open = OBJECT({TEXT("open"), json_text(TEXT("/"))});
    bool ok = session_state_handle(state, &open, &answer, &refused) && !refused.refused;
    struct json opened = json_member(&answer, TEXT("opened"));
    ok = ok && json_get(&opened, TEXT("Ok")) && state->outstanding.count == 2;
    struct slice checkpoint = ok ? session_state_checkpoint(state) : (struct slice){};
    uint64_t initial_turns = session_state_turns(state);
    struct json reopen = OBJECT({TEXT("reopen"), json_text(checkpoint)});
    if (ok) {
        session_carrier_dispatch(&carrier, state, inbox_sender);
        ok = session_state_handle(state, &reopen, &answer, &refused) && !refused.refused;
    }
    if (ok) {
        session_carrier_dispatch(&carrier, state, inbox_sender);
        ok = tests_support_app_calls_session_press(state, TEXT("replace"));
    }
    if (ok)
        session_carrier_dispatch(&carrier, state, inbox_sender);
    while (ok && received < 3) {
        ok = channel_receive_for(inbox, &held[received], 30000000000LL) == CHANNEL_OK;
        if (ok)
            ok = held[received++].kind == SESSION_MSG_CARRIED;
    }
    // The replacement retired the first call. Its reply must remain available to the checkpoint.
    uint64_t before_originals = session_state_turns(state);
    for (uint32_t i = 2; ok && i > 0; i--) {
        session_carrier_deliver(state, held[i - 1].carried);
        held[i - 1].carried = nullptr;
    }
    ok = ok && before_originals == initial_turns + 1
         && session_state_turns(state) == before_originals + 1
         && tests_support_app_calls_session_shows(state, TEXT("other"), TEXT("Other"))
         && !tests_support_app_calls_session_shows(state, TEXT("item"), TEXT("First"));
    if (ok)
        ok = session_state_handle(state, &reopen, &answer, &refused) && !refused.refused;
    if (ok) {
        session_carrier_dispatch(&carrier, state, inbox_sender);
        ok = !state->outstanding.count && session_state_turns(state) == initial_turns + 2
             && tests_support_app_calls_session_shows(state, TEXT("item"), TEXT("First"))
             && tests_support_app_calls_session_shows(state, TEXT("other"), TEXT("Other"));
    }
    struct slice settled_checkpoint = ok ? session_state_checkpoint(state) : (struct slice){};
    uint64_t settled_turns = session_state_turns(state);
    if (ok) {
        session_carrier_deliver(state, held[2].carried);
        held[2].carried = nullptr;
        ok = session_state_turns(state) == settled_turns
             && slice_equal(session_state_checkpoint(state), settled_checkpoint);
    }

    session_carrier_close(carrier);
    struct session_message extra = {};
    while (channel_try_receive(inbox, &extra) == CHANNEL_OK) {
        session_discard_message(&extra);
        ok = false;
    }
    for (uint32_t i = 0; i < received; i++) {
        if (held[i].kind != SESSION_MSG_CARRIED || held[i].carried)
            session_discard_message(&held[i]);
    }
    channel_sender_drop(inbox_sender);
    channel_receiver_drop(inbox);
    core_engine_core_engine_drop(state->engine);
    return ok;
}

static bool tests_support_app_calls_scenario(struct slice checkout, struct slice temp) {
    static const struct {
        const char *name;
        bool (*run)(struct slice, struct slice);
    } cases[] = {
        {"failure presentation", tests_support_app_calls_failure_world},
        {"seeded failure", tests_support_app_calls_seeded_failure_boundary},
        {"reply ordering", tests_support_app_calls_ordering},
        {"duplicate reply", tests_support_app_calls_seeded_duplicate_boundary},
        {"live releases", tests_support_app_calls_all_releases},
    };
    bool ok = true;
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        if (!cases[i].run(checkout, temp)) {
            fprintf(stderr, "app calls: %s failed\n", cases[i].name);
            ok = false;
        }
    }
    return ok;
}

bool verify_test_tests_support_app_calls(void) {
    struct slice checkout = root_checkout();
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-app-calls-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;
    bool ok = tests_support_app_calls_scenario(checkout, slice_of(root));
    return tests_support_app_calls_remove(slice_of(root)) && ok;
}
