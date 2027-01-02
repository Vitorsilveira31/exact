#include "session_verify_tests_s4_protocol_validate_scene.h"

#include "../../compiler/modules/modules.h"
#include "../../compiler/selection/cli-verify.h"
#include "../../compiler/selection/verify/served.h"
#include "../../compiler/selection/verify/verify_protocol.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct session_verify_tests_s4_fixture {
    char directory[1024];
    struct cli_outcome outcome;
};

struct session_verify_tests_s4_scene_fixture {
    struct slice root;
    struct slice app_dir;
    struct core_engine_core_engine *engine;
    struct snapshot_snapshot scene;
};

static bool session_verify_tests_s4_scene_fixture_new(
    struct slice source, struct session_verify_tests_s4_scene_fixture *fixture) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/private/var/folders/lv/yb0mhhc97tscxysvkpf58r580000gn/T/opencode";
    struct slice pattern = format("{}/exact-scene-s4-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;
    fixture->root = slice_of(root);
    fixture->app_dir = fixture->root;
    struct slice app_file = path_join(fixture->app_dir, TEXT("app.contract"));
    FILE *file = fopen(slice_c(app_file), "wb");
    if (!file) {
        rmdir(slice_c(fixture->root));
        return false;
    }
    bool wrote = fwrite(source.at, 1, source.length, file) == source.length;
    bool closed = fclose(file) == 0;
    if (!wrote || !closed) {
        unlink(slice_c(app_file));
        rmdir(slice_c(fixture->root));
        return false;
    }
    struct verify_app app = {};
    struct slice error = {};
    struct verify_collection_engine *collection = nullptr;
    if (!verify_prepare(fixture->app_dir, nullptr, false, &app, &error)
        || !verify_make_engine(&app, &fixture->engine, &collection, &error) || collection) {
        unlink(slice_c(app_file));
        rmdir(slice_c(fixture->root));
        return false;
    }
    struct slice opened = {};
    struct model_refusal refusal = {};
    if (!core_engine_core_engine_open(fixture->engine, TEXT("/"), &opened, &refusal)) {
        unlink(slice_c(app_file));
        rmdir(slice_c(fixture->root));
        return false;
    }
    (void)core_engine_core_engine_resize(fixture->engine, (struct api_viewport){320.f, 240.f, 16.f});
    if (!dev_read_scene_raw(fixture->engine, &fixture->scene, &error)) {
        unlink(slice_c(app_file));
        rmdir(slice_c(fixture->root));
        return false;
    }
    return true;
}

static void session_verify_tests_s4_scene_fixture_drop(
    struct session_verify_tests_s4_scene_fixture *fixture) {
    if (!fixture->root.length)
        return;
    unlink(slice_c(path_join(fixture->root, TEXT("app.contract"))));
    rmdir(slice_c(fixture->root));
}

static bool session_verify_tests_s4_scene_find_node(struct core_engine_core_engine *engine,
                                                    struct slice test_id, uint32_t *node) {
    struct api_question question = {.kind = API_QUESTION_FIND, .find = {.test_id = test_id}};
    struct answered answer = {};
    enum verdict error = VERDICT_ACCEPTED;
    if (!core_engine_core_engine_sync(engine, question, &answer, &error)
        || answer.kind != ANSWERED_NODE || !answer.node.some)
        return false;
    *node = answer.node.value;
    return true;
}

static bool session_verify_tests_s4_scene_press(struct core_engine_core_engine *engine,
                                                struct slice test_id) {
    uint32_t node = 0;
    if (!session_verify_tests_s4_scene_find_node(engine, test_id, &node))
        return false;
    struct api_event event = {.kind = API_EVENT_PRESS};
    event.press.node = node;
    enum verdict result = core_engine_core_engine_post(engine, event);
    if (result == VERDICT_QUEUED)
        result = core_engine_core_engine_run(engine);
    return result == VERDICT_ACCEPTED;
}

static bool session_verify_tests_s4_scene_modal_nodes(const struct snapshot_snapshot *scene,
                                                      uint32_t *inside, uint32_t *outside) {
    struct u32_list order = verify_scene_paint_order(scene);
    struct u32_option modal = {};
    for (uint32_t i = 0; i < order.count; i++) {
        struct scene_role_option role = snapshot_snapshot_role(scene, order.at[i]);
        if (role.some && (role.value == SCENE_ROLE_DIALOG || role.value == SCENE_ROLE_ALERTDIALOG)
            && !snapshot_snapshot_inert(scene, order.at[i]))
            modal = (struct u32_option){true, order.at[i]};
    }
    if (!modal.some)
        return false;
    struct u32_option child = {}, external = {};
    for (uint32_t i = 0; i < order.count; i++) {
        uint32_t node = order.at[i];
        if (node != modal.value && verify_scene_descendant(scene, node, modal.value) && !child.some)
            child = (struct u32_option){true, node};
        if (!verify_scene_descendant(scene, node, modal.value) && !external.some)
            external = (struct u32_option){true, node};
    }
    if (!child.some || !external.some)
        return false;
    *inside = child.value;
    *outside = external.value;
    return true;
}

static bool session_verify_tests_s4_run(const char *source,
                                        struct session_verify_tests_s4_fixture *fixture) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/private/var/folders/lv/yb0mhhc97tscxysvkpf58r580000gn/T";
    int length = snprintf(fixture->directory, sizeof fixture->directory,
                          "%s/exact-verify-s4-XXXXXX", tmp);
    if (length < 0 || (size_t)length >= sizeof fixture->directory
        || !mkdtemp(fixture->directory))
        return false;
    char app_path[1200];
    length = snprintf(app_path, sizeof app_path, "%s/app.contract", fixture->directory);
    if (length < 0 || (size_t)length >= sizeof app_path)
        return false;
    FILE *file = fopen(app_path, "wb");
    if (!file)
        return false;
    size_t size = strlen(source);
    bool wrote = fwrite(source, 1, size, file) == size;
    bool closed = fclose(file) == 0;
    if (!wrote || !closed)
        return false;
    struct cli_session_params params = {.cwd = slice_of(fixture->directory),
                                        .args = OBJECT({TEXT("depth"), json_u64(1)})};
    fixture->outcome = verify_fixture_run(&params);
    return true;
}

static void session_verify_tests_s4_remove(struct session_verify_tests_s4_fixture *fixture) {
    if (!fixture->directory[0])
        return;
    char app_path[1200];
    int length = snprintf(app_path, sizeof app_path, "%s/app.contract", fixture->directory);
    if (length >= 0 && (size_t)length < sizeof app_path)
        unlink(app_path);
    if (fixture->directory[0])
        rmdir(fixture->directory);
}

static const struct json *session_verify_tests_s4_property(const struct json *result,
                                                            struct slice fact) {
    const struct json *properties = json_get(result, TEXT("properties"));
    if (!properties || properties->kind != JSON_ARRAY)
        return nullptr;
    for (uint32_t i = 0; i < properties->array.count; i++) {
        const struct json *item = &properties->array.at[i];
        const struct json *name = json_get(item, TEXT("fact"));
        if (name && name->kind == JSON_STRING && slice_equal(name->string, fact))
            return item;
    }
    return nullptr;
}

static bool session_verify_tests_s4_property_is(const struct json *result, struct slice fact,
                                                struct slice verdict, struct slice detail_part) {
    const struct json *item = session_verify_tests_s4_property(result, fact);
    const struct json *actual_verdict = item ? json_get(item, TEXT("verdict")) : nullptr;
    const struct json *detail = item ? json_get(item, TEXT("detail")) : nullptr;
    return actual_verdict && actual_verdict->kind == JSON_STRING
           && slice_equal(actual_verdict->string, verdict) && detail && detail->kind == JSON_STRING
           && (!detail_part.length || slice_contains(detail->string, detail_part));
}

static bool session_verify_tests_s4_world_contains(const struct json *result,
                                                    struct slice phrase) {
    const struct json *world = json_get(result, TEXT("world"));
    if (!world || world->kind != JSON_ARRAY)
        return false;
    for (uint32_t i = 0; i < world->array.count; i++)
        if (world->array.at[i].kind == JSON_STRING
            && slice_contains(world->array.at[i].string, phrase))
            return true;
    return false;
}

static bool session_verify_tests_s4_protocol_validate_scene_predicates(void) {
    struct slice_json_map request = {};
    slice_json_map_put(&request, TEXT("id"), json_text(TEXT("item-42")));
    slice_json_map_put(&request, TEXT("count"), json_u64(7));
    struct json reply = json_object();
    json_set(&reply, TEXT("id"), json_text(TEXT("item-42")));
    json_set(&reply, TEXT("count"), json_u64(9));

    struct response_predicate id_matches = {
        .name = TEXT("reply-id-matches-request"),
        .operation = TEXT("fetchItem"),
        .lhs = {.kind = PREDICATE_TERM_REPLY_FIELD, .reply_field.field = TEXT("id")},
        .op = PREDICATE_OP_EQ,
        .rhs = {.kind = PREDICATE_TERM_REQUEST_FIELD, .request_field.field = TEXT("id")},
        .admission = true,
    };
    if (!predicates_evaluate_response_predicate(&id_matches, request, &reply))
        return false;

    json_set(&reply, TEXT("id"), json_text(TEXT("item-43")));
    if (predicates_evaluate_response_predicate(&id_matches, request, &reply))
        return false;

    struct response_predicate count_grew = {
        .name = TEXT("reply-count-increased"),
        .operation = TEXT("fetchItem"),
        .lhs = {.kind = PREDICATE_TERM_REPLY_FIELD, .reply_field.field = TEXT("count")},
        .op = PREDICATE_OP_GT,
        .rhs = {.kind = PREDICATE_TERM_REQUEST_FIELD, .request_field.field = TEXT("count")},
        .admission = true,
    };
    if (!predicates_evaluate_response_predicate(&count_grew, request, &reply))
        return false;

    count_grew.lhs.reply_field.field = TEXT("missing");
    return !predicates_evaluate_response_predicate(&count_grew, request, &reply);
}

static bool session_verify_tests_s4_protocol_validate_scene_coverage(void) {
    struct slice_list reached = {};
    PUSH(&reached, TEXT("local/demo"));
    struct verify_protocol_model model = {
        .package_id = TEXT("local/demo"),
        .version = TEXT("1.0.0"),
        .binding = VERIFY_PROTOCOL_DOUBLE,
    };
    struct verify_protocol_model_list modeled = {.at = &model, .count = 1, .capacity = 1};

    struct verify_protocol_coverage complete = verify_protocol_evaluate(&reached, &modeled);
    if (!complete.coverage_complete || complete.unmodeled_packages.count
        || complete.assumptions.count != 1)
        return false;
    struct slice_list lines = verify_protocol_receipt_lines(&complete);
    if (lines.count != 1
        || !slice_equal(lines.at[0], TEXT("verified assuming protocol local/demo@1.0.0 (double)")))
        return false;

    PUSH(&reached, TEXT("local/unmodeled"));
    struct verify_protocol_coverage incomplete = verify_protocol_evaluate(&reached, &modeled);
    if (incomplete.coverage_complete || incomplete.unmodeled_packages.count != 1
        || !slice_equal(incomplete.unmodeled_packages.at[0], TEXT("local/unmodeled")))
        return false;
    lines = verify_protocol_receipt_lines(&incomplete);
    for (size_t i = 0; i < lines.count; i++)
        if (slice_contains(lines.at[i], TEXT("not modeled"))
            && slice_contains(lines.at[i], TEXT("local/unmodeled")))
            return true;
    return false;
}

static bool session_verify_tests_s4_d5a_strict_lowering_unknown(void) {
    static const char clean_source[] =
        "component App\n"
        "  state count = 0\n"
        "  derive label = count > 0 ? \"pos\" : \"zero\"\n"
        "  action joinPair(a: string, b: string)\n"
        "    let result = a + b\n"
        "  action guardedInc(flag: bool)\n"
        "    if flag\n"
        "      count = count + 1\n"
        "  view\n"
        "    text label\n";
    struct session_verify_tests_s4_fixture clean = {};
    if (!session_verify_tests_s4_run(clean_source, &clean)) {
        session_verify_tests_s4_remove(&clean);
        return false;
    }
    bool clean_ok = session_verify_tests_s4_world_contains(
        &clean.outcome.result, TEXT("VM lowering validated"));
    session_verify_tests_s4_remove(&clean);
    if (!clean_ok)
        return false;

    static const char source[] =
        "component MapApp\n"
        "  state xs = [1, 2, 3]\n"
        "  derive doubled = xs.map(x => x + 1)\n"
        "  view\n"
        "    text `${doubled.length}`\n";
    struct session_verify_tests_s4_fixture fixture = {};
    if (!session_verify_tests_s4_run(source, &fixture)) {
        session_verify_tests_s4_remove(&fixture);
        return false;
    }
    struct verify_run_options options = {.strict_lowering = true};
    struct cli_outcome strict = {};
    struct json args = OBJECT({TEXT("depth"), json_u64(1)});
    bool ran = verify_run_hostless_cancellable_with_options(
        slice_of(fixture.directory), &args, &options, &strict, nullptr);
    bool result = ran && session_verify_tests_s4_property_is(
                             &strict.result, TEXT("vm-lowering"), TEXT("unknown"),
                             TEXT("body/bodies outside Stage 2 fragment"));
    session_verify_tests_s4_remove(&fixture);
    return result;
}

static bool session_verify_tests_s4_d5b_occluded_control_and_quiet_scroll(void) {
    static const char source[] =
        "component OccludedBtn\n"
        "  state n = 0\n"
        "  action tap\n"
        "    n = n + 1\n"
        "  view\n"
        "    column position=\"relative\" width=300 height=200\n"
        "      button press=tap position=\"absolute\" left=20 top=20 width=120 height=48 testId=\"target\"\n"
        "        text \"Hidden\"\n"
        "      button press=tap position=\"absolute\" left=0 top=0 width=200 height=120 testId=\"cover\"\n"
        "        text \"Cover\"\n";
    struct session_verify_tests_s4_fixture fixture = {};
    if (!session_verify_tests_s4_run(source, &fixture)) {
        session_verify_tests_s4_remove(&fixture);
        return false;
    }
    const struct json *claim =
        session_verify_tests_s4_property(&fixture.outcome.result, TEXT("pointer-reachability"));
    bool failed = claim && session_verify_tests_s4_property_is(
                                &fixture.outcome.result, TEXT("pointer-reachability"),
                                TEXT("false"), (struct slice){});
    session_verify_tests_s4_remove(&fixture);
    if (!failed)
        return false;

    static const char quiet_source[] =
        "component CleanBtn\n"
        "  state n = 0\n"
        "  action tap\n"
        "    n = n + 1\n"
        "  view\n"
        "    column width=300 height=200 overflow-y=\"auto\" testId=\"scroller\"\n"
        "      button press=tap width=120 height=48 testId=\"target\"\n"
        "        text \"Go\"\n";
    struct session_verify_tests_s4_fixture quiet = {};
    if (!session_verify_tests_s4_run(quiet_source, &quiet)) {
        session_verify_tests_s4_remove(&quiet);
        return false;
    }
    bool advised =
        session_verify_tests_s4_world_contains(&quiet.outcome.result, TEXT("quiet-scroll"));
    session_verify_tests_s4_remove(&quiet);
    return advised;
}

static bool session_verify_tests_s4_d5b_scrolled_control_fixtures(void) {
    static const char below[] =
        "component App\n"
        "  state picked = 0\n"
        "  action pick(i: number)\n"
        "    picked = i\n"
        "  view\n"
        "    column width=\"100%\" height=\"100%\" position=\"relative\"\n"
        "      scroll flex=1 min-height=0\n"
        "        column\n"
        "          for i in range(20) key=i\n"
        "            button `Runner ${i}` height=60 flex-shrink=0 press=pick(i)\n"
        "      button \"Reset\" min-height=76 press=pick(0)\n";
    static const char covered[] =
        "component App\n"
        "  state picked = 0\n"
        "  action pick(i: number)\n"
        "    picked = i\n"
        "  view\n"
        "    column width=\"100%\" height=\"100%\" position=\"relative\"\n"
        "      scroll flex=1 min-height=0\n"
        "        column\n"
        "          for i in range(20) key=i\n"
        "            button `Runner ${i}` height=60 flex-shrink=0 press=pick(i)\n"
        "      button \"Reset\" min-height=76 position=\"absolute\" left=0 right=0 bottom=0 top=0 press=pick(0)\n";
    static const char clear[] =
        "component App\n"
        "  state picked = 0\n"
        "  action pick(i: number)\n"
        "    picked = i\n"
        "  view\n"
        "    column width=\"100%\" height=\"100%\" position=\"relative\"\n"
        "      scroll flex=1 min-height=0\n"
        "        column padding-bottom=80\n"
        "          for i in range(20) key=i\n"
        "            button `Runner ${i}` height=60 flex-shrink=0 press=pick(i)\n"
        "      button \"Reset\" min-height=76 position=\"absolute\" left=0 right=0 bottom=0 press=pick(0)\n";
    static const char nested[] =
        "component App\n"
        "  state picked = 0\n"
        "  action pick(i: number)\n"
        "    picked = i\n"
        "  view\n"
        "    column width=\"100%\" height=\"100%\" position=\"relative\"\n"
        "      scroll flex=1 min-height=0\n"
        "        column\n"
        "          row height=900 flex-shrink=0\n"
        "          scroll height=200 flex-shrink=0\n"
        "            column\n"
        "              row height=300 flex-shrink=0\n"
        "              button \"Deep\" height=40 flex-shrink=0 press=pick(1)\n"
        "      button \"Reset\" min-height=76 press=pick(0)\n";
    struct session_verify_tests_s4_fixture visible = {}, clear_footer = {}, occluded = {},
        nested_scroll = {};
    bool visible_ran = session_verify_tests_s4_run(below, &visible);
    bool clear_ran = session_verify_tests_s4_run(clear, &clear_footer);
    bool occluded_ran = session_verify_tests_s4_run(covered, &occluded);
    bool nested_ran = session_verify_tests_s4_run(nested, &nested_scroll);
    bool visible_ok = visible_ran
                      && !session_verify_tests_s4_property(
                          &visible.outcome.result, TEXT("pointer-reachability"));
    bool clear_ok = clear_ran
                    && !session_verify_tests_s4_property(
                        &clear_footer.outcome.result, TEXT("pointer-reachability"));
    bool covered_bad = occluded_ran
                       && session_verify_tests_s4_property_is(
                           &occluded.outcome.result, TEXT("pointer-reachability"), TEXT("false"),
                           (struct slice){});
    bool nested_ok = nested_ran
                     && !session_verify_tests_s4_property(
                         &nested_scroll.outcome.result, TEXT("pointer-reachability"));
    session_verify_tests_s4_remove(&visible);
    session_verify_tests_s4_remove(&clear_footer);
    session_verify_tests_s4_remove(&occluded);
    session_verify_tests_s4_remove(&nested_scroll);
    return visible_ok && clear_ok && covered_bad && nested_ok;
}

static bool session_verify_tests_s4_d5b_modal_back_helpers(void) {
    static const char source[] =
        "component ModalFocus:\n"
        "  view:\n"
        "    column width=320 height=240:\n"
        "      button commandfor=\"modal\" command=\"show-modal\" testId=\"open-modal\":\n"
        "        text \"Open\"\n"
        "      dialog id=\"modal\" role=\"dialog\" width=240 height=160:\n"
        "        button testId=\"inside-modal\":\n"
        "          text \"Inside\"\n";
    struct session_verify_tests_s4_scene_fixture fixture = {};
    if (!session_verify_tests_s4_scene_fixture_new(slice_of(source), &fixture))
        return false;
    if (!session_verify_tests_s4_scene_press(fixture.engine, TEXT("open-modal"))) {
        session_verify_tests_s4_scene_fixture_drop(&fixture);
        return false;
    }
    struct slice error = {};
    if (!dev_read_scene_raw(fixture.engine, &fixture.scene, &error)) {
        session_verify_tests_s4_scene_fixture_drop(&fixture);
        return false;
    }
    uint32_t inside = 0, outside = 0;
    if (!session_verify_tests_s4_scene_modal_nodes(&fixture.scene, &inside, &outside)) {
        session_verify_tests_s4_scene_fixture_drop(&fixture);
        return false;
    }
    struct verify_focus_report contained =
        verify_check_modal_focus_and_back(&fixture.scene, (struct u32_option){true, inside},
                                          (struct u32_option){true, inside});
    struct verify_focus_report escaped =
        verify_check_modal_focus_and_back(&fixture.scene, (struct u32_option){true, outside},
                                          (struct u32_option){});
    struct verify_focus_report missing_back =
        verify_check_modal_focus_and_back(&fixture.scene, (struct u32_option){},
                                          (struct u32_option){true, UINT32_MAX});
    bool escape_reported = false;
    for (uint32_t i = 0; i < escaped.violations.count; i++)
        escape_reported |= slice_contains(escaped.violations.at[i], TEXT("modal focus escape"));
    bool passed = contained.violations.count == 0 && escape_reported
                  && missing_back.violations.count == 1
                  && slice_contains(missing_back.violations.at[0], TEXT("Back focus restoration"));
    session_verify_tests_s4_scene_fixture_drop(&fixture);
    return passed;
}

static bool session_verify_tests_s4_d5b_covered_route_helper(void) {
    static const char source[] =
        "routes nav:\n"
        "  home \"/\":\n"
        "    detail \"/detail\"\n"
        "component RouteChecks:\n"
        "  action detail:\n"
        "    nav = push(nav, \"/detail\")\n"
        "  view:\n"
        "    button press=detail testId=\"open-detail\":\n"
        "      text \"Detail\"\n";
    struct session_verify_tests_s4_scene_fixture fixture = {};
    if (!session_verify_tests_s4_scene_fixture_new(slice_of(source), &fixture))
        return false;
    if (!session_verify_tests_s4_scene_press(fixture.engine, TEXT("open-detail"))) {
        session_verify_tests_s4_scene_fixture_drop(&fixture);
        return false;
    }
    struct slice error = {};
    if (!dev_read_scene_raw(fixture.engine, &fixture.scene, &error)) {
        session_verify_tests_s4_scene_fixture_drop(&fixture);
        return false;
    }
    struct scene_entry_slice_pair_ref_list entries =
        snapshot_snapshot_entries(&fixture.scene);
    bool passed = entries.count >= 2;
    if (passed) {
        const struct scene_entry_slice_pair *top = entries.at[entries.count - 1];
        struct slice_set opaque = {};
        slice_set_add(&opaque, top->second);
        struct verify_route_cover_report report =
            verify_check_covered_routes(&fixture.scene, &opaque);
        passed = report.violations.count == 0;
    }
    session_verify_tests_s4_scene_fixture_drop(&fixture);
    return passed;
}

static bool session_verify_tests_s4_d5b_cli_scope_receipts(void) {
    static const char modal_source[] =
        "component ModalFocus:\n"
        "  view:\n"
        "    column width=320 height=240:\n"
        "      button commandfor=\"modal\" command=\"show-modal\" testId=\"open-modal\":\n"
        "        text \"Open\"\n"
        "      dialog id=\"modal\" role=\"dialog\" width=240 height=160:\n"
        "        button testId=\"inside-modal\":\n"
        "          text \"Inside\"\n";
    static const char route_source[] =
        "routes nav:\n"
        "  home \"/\":\n"
        "    detail \"/detail\"\n"
        "component RouteChecks:\n"
        "  action detail:\n"
        "    nav = push(nav, \"/detail\")\n"
        "  view:\n"
        "    button press=detail testId=\"open-detail\":\n"
        "      text \"Detail\"\n";
    struct session_verify_tests_s4_fixture modal = {}, route = {};
    bool modal_ran = session_verify_tests_s4_run(modal_source, &modal);
    bool route_ran = session_verify_tests_s4_run(route_source, &route);
    struct slice scope =
        TEXT("hostless input eligibility and focus structure only");
    bool modal_receipt = modal_ran && session_verify_tests_s4_world_contains(&modal.outcome.result,
                                                                             scope);
    bool route_receipt = route_ran && session_verify_tests_s4_world_contains(&route.outcome.result,
                                                                             scope);
    session_verify_tests_s4_remove(&modal);
    session_verify_tests_s4_remove(&route);
    return modal_receipt && route_receipt;
}

bool verify_test_session_verify_tests_s4_protocol_validate_scene(void) {
    return session_verify_tests_s4_protocol_validate_scene_predicates()
           && session_verify_tests_s4_protocol_validate_scene_coverage()
           && session_verify_tests_s4_d5a_strict_lowering_unknown()
           && session_verify_tests_s4_d5b_occluded_control_and_quiet_scroll()
           && session_verify_tests_s4_d5b_scrolled_control_fixtures()
           && session_verify_tests_s4_d5b_modal_back_helpers()
           && session_verify_tests_s4_d5b_covered_route_helper()
           && session_verify_tests_s4_d5b_cli_scope_receipts();
}
