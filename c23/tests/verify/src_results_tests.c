// session/verify/src/results_tests.rs

struct src_results_answers {
    uint32_t calls;
};

static struct api_reply src_results_answer(void *context, struct slice source,
                                           struct u8_list encoded_args) {
    struct src_results_answers *answers = context;
    answers->calls++;
    if (!slice_is(source, "load"))
        return (struct api_reply){
            .kind = API_REPLY_CALLED,
            .called = {.ok = false,
                       .error = api_call_failure_new(API_CALL_FAILURE_KIND_UNKNOWN_SOURCE,
                                                     source)},
        };
    struct plan_value args = {};
    struct plan_error error = {};
    if (!plan_value_from_bytes(encoded_args, &args, &error)
        || args.kind != PLAN_VALUE_LIST
        || (args.list.count && args.list.at[0].kind != PLAN_VALUE_STR))
        return (struct api_reply){
            .kind = API_REPLY_CALLED,
            .called = {.ok = false,
                       .error = api_call_failure_new(API_CALL_FAILURE_KIND_BAD_ARGUMENTS,
                                                     source)},
        };
    struct plan_value fields[] = {plan_value_str(TEXT("Loaded"))};
    struct plan_value value =
        plan_value_record((struct plan_value_list){fields, 1, 1});
    return (struct api_reply){
        .kind = API_REPLY_CALLED,
        .called = {.ok = true, .value = plan_value_to_bytes(&value)},
    };
}

static bool src_results_write(struct slice path, struct slice contents) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(contents.at, 1, contents.length, file) == contents.length;
    return fclose(file) == 0 && wrote;
}

static const struct json *src_results_claim(const struct json *receipt, const char *name) {
    const struct json *claims = json_get(receipt, TEXT("claims"));
    if (!claims || claims->kind != JSON_ARRAY)
        return nullptr;
    for (uint32_t i = 0; i < claims->array.count; i++) {
        const struct json *fact = json_get(&claims->array.at[i], TEXT("fact"));
        if (fact && fact->kind == JSON_STRING && slice_is(fact->string, name))
            return &claims->array.at[i];
    }
    return nullptr;
}

static bool src_results_run(struct slice source, uint32_t depth, bool answers_enabled,
                            struct src_results_answers *answers, struct json *claim) {
    char pattern[] = "/tmp/verify-results-XXXXXX";
    char *root = mkdtemp(pattern);
    if (!root)
        return false;
    struct slice app = slice_of(root);
    struct slice path = path_join(app, TEXT("app.contract"));
    bool ok = src_results_write(path, source);
    if (ok) {
        struct json args = OBJECT({TEXT("depth"), json_u64(depth)},
                                  {TEXT("states"), json_u64(64)});
        struct verify_world_carrier carrier = {
            .context = answers,
            .answer = src_results_answer,
        };
        struct verify_run_options options = {
            .answers = answers_enabled ? &carrier : nullptr,
        };
        struct cli_outcome outcome = {};
        ok = verify_run_hostless_cancellable_with_options(
            app, &args, &options, &outcome, nullptr);
        const struct json *found = src_results_claim(&outcome.result, "single-results");
        if (!found)
            ok = false;
        else
            *claim = json_clone(*found);
    }
    unlink(slice_c(path));
    rmdir(root);
    return ok;
}

static bool src_results_contains(const struct json *claim, const char *verdict,
                                 const char *detail) {
    const struct json *said = json_get(claim, TEXT("verdict"));
    const struct json *text = json_get(claim, TEXT("detail"));
    return said && said->kind == JSON_STRING && slice_is(said->string, verdict)
           && text && text->kind == JSON_STRING && slice_contains(text->string, slice_of(detail));
}

static bool src_results_diagnose(const char *case_name, const struct json *claim) {
    const struct json *verdict = claim ? json_get(claim, TEXT("verdict")) : nullptr;
    const struct json *detail = claim ? json_get(claim, TEXT("detail")) : nullptr;
    fprintf(stderr, "results %s failed", case_name);
    if (verdict && verdict->kind == JSON_STRING)
        fprintf(stderr, ": verdict=%.*s", (int)verdict->string.length, verdict->string.at);
    if (detail && detail->kind == JSON_STRING)
        fprintf(stderr, ": detail=%.*s", (int)detail->string.length, detail->string.at);
    fputc('\n', stderr);
    return false;
}

static struct slice src_results_request_app(uint32_t requests) {
    struct builder source = {};
    put(&source, TEXT("type Item = {\n  title: string,\n}\n"
                      "source load(id: string) -> Item:\n"
                      "  url \"https://fixture.example/{id}\"\n"
                      "component Requests:\n"));
    for (uint32_t i = 0; i < requests; i++)
        put_format(&source, "  resource item{} = load(\"{}\") as shape Item else empty()\n",
                   (uint64_t)i, (uint64_t)i);
    put(&source, TEXT("  view:\n    column:\n"));
    for (uint32_t i = 0; i < requests; i++)
        put_format(&source, "      text item{}.title\n", (uint64_t)i);
    return built(&source);
}

static struct slice src_results_call_app(uint32_t calls) {
    struct builder source = {};
    put(&source, TEXT("type Item = {\n  title: string,\n}\ncomponent Calls:\n"));
    for (uint32_t i = 0; i < calls; i++)
        put_format(&source, "  resource item{} = load(\"{}\") as shape Item else empty()\n",
                   (uint64_t)i, (uint64_t)i);
    put(&source, TEXT("  view:\n    column:\n"));
    for (uint32_t i = 0; i < calls; i++)
        put_format(&source, "      text item{}.title\n", (uint64_t)i);
    return built(&source);
}

static bool src_results_request_size(uint32_t requests) {
    struct json claim = {};
    if (!src_results_run(src_results_request_app(requests), 1, false, nullptr, &claim))
        return src_results_diagnose("HTTP arrival setup", &claim);
    struct slice expected =
        format("{} late schedules, {} duplicate deliveries, {} newer-first pairs",
               (uint64_t)requests, (uint64_t)requests, (uint64_t)(requests - 1));
    return src_results_contains(&claim, "held", slice_c(expected))
               ? true
               : src_results_diagnose("HTTP arrival counts", &claim);
}

static bool src_results_call_size(uint32_t calls) {
    struct src_results_answers answers = {};
    struct json claim = {};
    if (!src_results_run(src_results_call_app(calls), 1, true, &answers, &claim))
        return src_results_diagnose("native app-call setup", &claim);
    struct slice expected =
        format("{} app-call schedules, {} late, {} duplicate, {} newer-first",
               (uint64_t)calls, (uint64_t)calls, (uint64_t)calls, (uint64_t)(calls - 1));
    if (!src_results_contains(&claim, "held", slice_c(expected)))
        return src_results_diagnose("native app-call counts", &claim);
    if (answers.calls != calls) {
        fprintf(stderr, "results native app-call answers: expected %u, got %u\n", calls,
                answers.calls);
        return false;
    }
    return true;
}

static bool src_results_reuses_same_call_answer(void) {
    struct src_results_answers answers = {};
    struct json claim = {};
    struct slice source = TEXT(
        "type Item = {\n"
        "  title: string,\n"
        "}\n"
        "component Calls:\n"
        "  resource first = load(\"same\") as shape Item else empty()\n"
        "  resource second = load(\"same\") as shape Item else empty()\n"
        "  view:\n"
        "    column:\n"
        "      text first.title\n"
        "      text second.title\n");
    if (!src_results_run(source, 1, true, &answers, &claim))
        return src_results_diagnose("reused native app-call setup", &claim);
    if (!src_results_contains(&claim, "held", "2 app-call schedules"))
        return src_results_diagnose("reused native app-call result", &claim);
    if (answers.calls != 1) {
        fprintf(stderr, "results reused native app-call answers: expected 1, got %u\n",
                answers.calls);
        return false;
    }
    return true;
}

static bool src_results_dependent_press(uint32_t depth, struct slice controls,
                                        const char *reason) {
    struct builder source = {};
    put(&source, TEXT("type Item = {\n  title: string,\n}\n"
                      "component Catalog:\n"
                      "  state page = \"first\"\n"
                      "  resource item = load(page) as shape Item else empty()\n"
                      "  state ready = false\n"
                      "  action reveal:\n"
                      "    ready = true\n"
                      "  action advance:\n"
                      "    if item.title == \"Loaded\":\n"
                      "      page = \"next\"\n"
                      "  view:\n"
                      "    column:\n"
                      "      text item.title\n"));
    put(&source, controls);
    struct src_results_answers answers = {};
    struct json claim = {};
    if (!src_results_run(built(&source), depth, true, &answers, &claim)
        || !src_results_contains(&claim, "unknown", "2 app-call schedules, 2 late, 2 duplicate, 0 newer-first"))
        return src_results_diagnose("dependent native app-call press", &claim);
    const struct json *detail = json_get(&claim, TEXT("detail"));
    const struct json *why = json_get(&claim, TEXT("obligation"));
    if (!detail || detail->kind != JSON_STRING
        || !slice_contains(detail->string,
                           TEXT("unresolved newer-first pairs by target: item (1)"))
        || !why || why->kind != JSON_STRING
        || !slice_contains(why->string, TEXT("while holding ticket 1: "))
        || !slice_contains(why->string, slice_of(reason)))
        return src_results_diagnose("dependent native app-call ordering gap", &claim);
    return true;
}

static bool src_results_retired_capability_is_refused(void) {
    static const struct slice source = TEXT(
        "routes nav:\n"
        "  old \"/\":\n"
        "    next \"/next\"\n"
        "type Item = {\n"
        "  title: string,\n"
        "}\n"
        "component Results:\n"
        "  derive route = top(nav).name\n"
        "  resource item = load(route) as shape Item else empty()\n"
        "  view:\n"
        "    text item.title\n");
    char pattern[] = "/tmp/verify-results-stale-XXXXXX";
    char *root = mkdtemp(pattern);
    if (!root)
        return false;
    struct slice app = slice_of(root);
    struct slice file = path_join(app, TEXT("app.contract"));
    struct src_results_answers answers = {};
    struct verify_world_carrier carrier = {.context = &answers, .answer = src_results_answer};
    struct verify_app prepared = {};
    struct slice error = {};
    bool ok = src_results_write(file, source)
              && verify_prepare(app, nullptr, false, &prepared, &error);
    struct verify_world *world = nullptr;
    if (ok) {
        struct verify_world_provider_options provider = {
            .app = app,
            .plan = prepared.plan,
            .answers = &carrier,
        };
        enum verify_world_provider_kind kind = VERIFY_WORLD_PROVIDER_NONE;
        ok = verify_world_provider_new(&provider, &world, &kind, &error)
             && kind == VERIFY_WORLD_PROVIDER_ANSWERS;
    }
    struct core_engine_core_engine *old = nullptr, *current = nullptr;
    struct verify_collection_engine *old_collection = nullptr, *current_collection = nullptr;
    struct api_call_data_capability_list old_calls = {}, current_calls = {};
    if (ok) {
        struct slice opened = {};
        struct model_refusal refusal = {};
        ok = verify_make_engine(&prepared, &old, &old_collection, &error)
             && verify_make_engine(&prepared, &current, &current_collection, &error)
             && core_engine_core_engine_open(old, TEXT("/"), &opened, &refusal)
             && core_engine_core_engine_open(current, TEXT("/next"), &opened, &refusal);
        if (ok) {
            old_calls = core_engine_core_engine_take_calls(old);
            current_calls = core_engine_core_engine_take_calls(current);
            ok = old_calls.count == 1 && current_calls.count == 1;
        }
    }
    if (ok && old_calls.count && current_calls.count) {
        const struct api_call_data_capability *retired = &old_calls.at[0];
        const struct api_call_data_capability *live = &current_calls.at[0];
        struct verify_observed before = {}, after = {};
        struct verify_release current_release = {};
        struct slice url = core_engine_core_engine_url(current);
        ok = retired->capability.info.session == live->capability.info.session
             && retired->capability.info.ticket == live->capability.info.ticket
             && retired->capability.info.generation != live->capability.info.generation
             && verify_key_observe(current, prepared.plan, url, world, &current_release, &before);
        struct api_reply reply = verify_world_arrival(world, retired);
        enum verdict verdict = core_engine_core_engine_deliver(current, &retired->capability,
                                                               reply);
        ok = ok && verdict == VERDICT_STALE_GENERATION
             && verify_key_observe(current, prepared.plan, url, world, &current_release, &after)
             && before.key == after.key;
    } else {
        ok = false;
    }
    verify_world_drop(world);
    unlink(slice_c(file));
    rmdir(root);
    if (!ok)
        fprintf(stderr, "results retired native app-call capability was not refused\n");
    return ok;
}

struct src_results_seeded_arrivals {
    uint32_t count;
    uint32_t expected;
};

// The unit owns this deliberate third delivery; production has no seed or schedule switch.
static void src_results_count_seeded_arrival(struct src_results_seeded_arrivals *schedule) {
    schedule->count++;
}

static bool src_results_seed_extra_request_arrival(uint32_t requests) {
    char pattern[] = "/tmp/verify-results-extra-http-XXXXXX";
    char *root = mkdtemp(pattern);
    if (!root)
        return false;
    struct slice app = slice_of(root);
    struct slice file = path_join(app, TEXT("app.contract"));
    struct verify_app prepared = {};
    struct slice error = {};
    struct verify_world *world = nullptr;
    bool ok = src_results_write(file, src_results_request_app(requests))
              && verify_prepare(app, nullptr, false, &prepared, &error);
    if (ok)
        world = verify_world_new(nullptr);
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    struct verify_walk walk = {.depth = 1, .budget = 64, .world = world};
    struct verify_input_list path = {};
    struct verify_release released = {};
    struct verify_drive_result driven = {};
    if (ok) {
        PUSH(&path, ((struct verify_input){.kind = VINPUT_OPEN, .url = TEXT("/")}));
        ok = verify_make_engine(&prepared, &engine, &collection, &error)
             && verify_drive_engine(&prepared, world, engine, collection, &walk.unanswered,
                                    &path, &released, false, &driven, &error)
             && released.latest.count == requests;
    }

    struct src_results_seeded_arrivals schedule = {.expected = requests * 3 - 1};
    for (uint32_t i = 0; ok && i < released.latest.count; i++) {
        uint64_t ticket = released.latest.at[i];
        struct verify_work *work = verify_release_find(&released, ticket);
        if (!work) {
            ok = false;
            break;
        }
        struct api_reply reply = verify_single_packet(prepared.plan, work, false);
        for (uint32_t delivery = 0; ok && delivery < 3; delivery++) {
            src_results_count_seeded_arrival(&schedule);
            struct verify_result_fault fault =
                verify_single_arrive(&prepared, &walk, engine, collection, &released, ticket,
                                     reply);
            if (fault.kind)
                ok = false;
        }
        if (ok && i > 0) {
            uint64_t earlier = released.latest.at[i - 1];
            struct verify_work *older_work = verify_release_find(&released, earlier);
            if (!older_work) {
                ok = false;
                break;
            }
            struct api_reply older_reply = verify_single_packet(prepared.plan, older_work, true);
            src_results_count_seeded_arrival(&schedule);
            struct verify_result_fault fault =
                verify_single_arrive(&prepared, &walk, engine, collection, &released, earlier,
                                     older_reply);
            if (fault.kind)
                ok = false;
        }
    }
    ok = ok && schedule.count == requests * 4 - 1 && schedule.count != schedule.expected;
    if (!ok)
        fprintf(stderr, "results seeded extra HTTP arrival failed: requests=%u arrivals=%u "
                        "expected-seed-count=%u\n",
                requests, schedule.count, schedule.expected);
    verify_world_drop(world);
    unlink(slice_c(file));
    rmdir(root);
    return ok;
}

static bool src_results_seed_extra_app_call_arrival(uint32_t calls) {
    char pattern[] = "/tmp/verify-results-extra-call-XXXXXX";
    char *root = mkdtemp(pattern);
    if (!root)
        return false;
    struct slice app = slice_of(root);
    struct slice file = path_join(app, TEXT("app.contract"));
    struct src_results_answers answers = {};
    struct verify_world_carrier carrier = {.context = &answers, .answer = src_results_answer};
    struct verify_app prepared = {};
    struct slice error = {};
    bool ok = src_results_write(file, src_results_call_app(calls))
              && verify_prepare(app, nullptr, false, &prepared, &error);
    struct verify_world *world = nullptr;
    if (ok) {
        struct verify_world_provider_options provider = {
            .app = app,
            .plan = prepared.plan,
            .answers = &carrier,
        };
        enum verify_world_provider_kind kind = VERIFY_WORLD_PROVIDER_NONE;
        ok = verify_world_provider_new(&provider, &world, &kind, &error)
             && kind == VERIFY_WORLD_PROVIDER_ANSWERS;
    }

    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    struct api_call_data_capability_list issued = {};
    if (ok) {
        struct slice opened = {};
        struct model_refusal refusal = {};
        ok = verify_make_engine(&prepared, &engine, &collection, &error)
             && core_engine_core_engine_open(engine, TEXT("/"), &opened, &refusal);
        if (ok) {
            issued = core_engine_core_engine_take_calls(engine);
            ok = issued.count == calls;
        }
    }

    struct verify_walk walk = {.depth = 1, .budget = 64, .world = world};
    struct verify_release released = {};
    struct src_results_seeded_arrivals schedule = {.expected = calls * 3 - 1};
    for (uint32_t i = 0; ok && i < issued.count; i++) {
        const struct api_call_data_capability *issued_call = &issued.at[i];
        uint64_t ticket = issued_call->capability.info.ticket;
        verify_calls_record(&released.calls, ticket, issued_call, i != 0,
                            i ? issued.at[i - 1].capability.info.ticket : 0);
        verify_u64_add_unique(&released.calls.held, ticket);
        struct verify_call *call = verify_call_find(&released.calls, ticket);
        if (!call) {
            ok = false;
            break;
        }
        struct verify_call_fork fork = {
            .app = &prepared,
            .walk = &walk,
            .world = world,
            .engine = engine,
            .collection = collection,
            .rel = &released,
            .turn = core_engine_core_engine_next_turn_index(engine),
        };
        struct api_call_data_capability arrival = {
            .capability = call->capability,
            .target = call->target,
            .source = call->source,
            .args = call->args,
        };
        struct api_reply reply = verify_world_arrival(world, &arrival);
        for (uint32_t delivery = 0; ok && delivery < 3; delivery++) {
            src_results_count_seeded_arrival(&schedule);
            struct verify_result_fault fault =
                verify_call_arrive(&fork, ticket, call->capability, reply,
                                   delivery ? "duplicate" : nullptr);
            if (fault.kind)
                ok = false;
        }
        if (ok && i > 0) {
            const struct api_call_data_capability *older_issued = &issued.at[i - 1];
            uint64_t older_ticket = older_issued->capability.info.ticket;
            struct verify_call *older = verify_call_find(&released.calls, older_ticket);
            if (!older) {
                ok = false;
                break;
            }
            struct verify_call_fork older_fork = {
                .app = &prepared,
                .walk = &walk,
                .world = world,
                .engine = engine,
                .collection = collection,
                .rel = &released,
                .turn = core_engine_core_engine_next_turn_index(engine),
            };
            struct api_call_data_capability older_arrival = {
                .capability = older->capability,
                .target = older->target,
                .source = older->source,
                .args = older->args,
            };
            struct api_reply older_reply = verify_world_arrival(world, &older_arrival);
            src_results_count_seeded_arrival(&schedule);
            struct verify_result_fault fault =
                verify_call_arrive(&older_fork, older_ticket, older->capability, older_reply,
                                   "superseded");
            if (fault.kind)
                ok = false;
        }
    }
    verify_world_drop(world);
    unlink(slice_c(file));
    rmdir(root);
    ok = ok && issued.count == calls && answers.calls == calls
         && schedule.count == calls * 4 - 1 && schedule.count != schedule.expected;
    if (!ok)
        fprintf(stderr,
                "results seeded extra native app-call arrival failed: calls=%u issued=%u "
                "answers=%u arrivals=%u expected-seed-count=%u\n",
                calls, issued.count, answers.calls, schedule.count, schedule.expected);
    return ok;
}

bool verify_test_session_verify_src_results_tests(void) {
    if (!src_results_request_size(1) || !src_results_request_size(8)
        || !src_results_call_size(1) || !src_results_call_size(8)
        || !src_results_reuses_same_call_answer()) {
        fprintf(stderr, "results HTTP/native arrival law failed\n");
        return false;
    }
    if (!src_results_dependent_press(
            2, TEXT("      if item.title == \"Loaded\" && page == \"first\":\n"
                    "        button \"Next\" press=advance\n"),
            "was not accepted")) {
        fprintf(stderr, "results dependent accepted press failed\n");
        return false;
    }
    if (!src_results_dependent_press(
            2, TEXT("      if page == \"first\":\n"
                    "        button \"Next\" press=advance\n"),
            "did not release the same call")) {
        fprintf(stderr, "results press releasing the same native call failed\n");
        return false;
    }
    if (!src_results_dependent_press(
            3, TEXT("      if item.title == \"Loaded\" && !ready:\n"
                    "        button \"Reveal\" press=reveal\n"
                    "      if ready && page == \"first\":\n"
                    "        button \"Next\" press=advance\n"),
            "the replay diverged")) {
        fprintf(stderr, "results dependent replay press failed\n");
        return false;
    }
    if (!src_results_retired_capability_is_refused())
        return false;
    for (uint32_t count_i = 0; count_i < 2; count_i++) {
        uint32_t count = count_i ? 8 : 1;
        if (!src_results_seed_extra_request_arrival(count)
            || !src_results_seed_extra_app_call_arrival(count))
            return false;
    }
    return true;
}
