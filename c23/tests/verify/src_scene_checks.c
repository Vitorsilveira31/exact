#include "src_scene_checks.h"

#include "../../compiler/selection/cli-verify.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct scene_checks_fixture {
    struct slice root;
    struct slice app_dir;
    struct core_engine_core_engine *engine;
    struct snapshot_snapshot scene;
};

static void scene_checks_fixture_drop(struct scene_checks_fixture *fixture);

static bool scene_checks_fixture_new(struct slice source, struct scene_checks_fixture *fixture) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-scene-checks-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;

    fixture->root = slice_of(root);
    fixture->app_dir = fixture->root;
    struct slice app_file = path_join(fixture->app_dir, TEXT("app.contract"));
    FILE *file = fopen(slice_c(app_file), "wb");
    if (!file) {
        scene_checks_fixture_drop(fixture);
        return false;
    }
    bool wrote = fwrite(source.at, 1, source.length, file) == source.length;
    bool closed = fclose(file) == 0;
    if (!wrote || !closed) {
        scene_checks_fixture_drop(fixture);
        return false;
    }

    struct verify_app app = {};
    struct slice error = {};
    struct verify_collection_engine *collection = nullptr;
    if (!verify_prepare(fixture->app_dir, nullptr, false, &app, &error)) {
        fprintf(stderr, "scene-check: verify_prepare refused: %.*s\n", (int)error.length,
                error.at ? error.at : "");
        scene_checks_fixture_drop(fixture);
        return false;
    }
    if (!verify_make_engine(&app, &fixture->engine, &collection, &error) || collection) {
        fprintf(stderr, "scene-check: engine creation refused or returned collection: %.*s\n",
                (int)error.length, error.at ? error.at : "");
        scene_checks_fixture_drop(fixture);
        return false;
    }
    struct slice opened = {};
    struct model_refusal refusal = {};
    if (!core_engine_core_engine_open(fixture->engine, TEXT("/"), &opened, &refusal)) {
        fprintf(stderr, "scene-check: open / refused\n");
        scene_checks_fixture_drop(fixture);
        return false;
    }
    (void)core_engine_core_engine_resize(
        fixture->engine, (struct api_viewport){320.f, 240.f, 16.f});
    if (!dev_read_scene_raw(fixture->engine, &fixture->scene, &error)) {
        fprintf(stderr, "scene-check: initial scene read failed: %.*s\n", (int)error.length,
                error.at ? error.at : "");
        scene_checks_fixture_drop(fixture);
        return false;
    }
    return true;
}

static void scene_checks_fixture_drop(struct scene_checks_fixture *fixture) {
    if (fixture->engine) {
        core_engine_core_engine_drop(fixture->engine);
        fixture->engine = nullptr;
    }
    if (!fixture->root.length)
        return;
    unlink(slice_c(path_join(fixture->root, TEXT("app.contract"))));
    rmdir(slice_c(fixture->root));
    fixture->root = (struct slice){};
}

static bool scene_checks_find_node(struct core_engine_core_engine *engine, struct slice test_id,
                                   uint32_t *node) {
    struct api_question question = {.kind = API_QUESTION_FIND, .find = {.test_id = test_id}};
    struct answered answer = {};
    enum verdict error = VERDICT_ACCEPTED;
    if (!core_engine_core_engine_sync(engine, question, &answer, &error)
        || answer.kind != ANSWERED_NODE || !answer.node.some)
        return false;
    *node = answer.node.value;
    return true;
}

static bool scene_checks_press(struct core_engine_core_engine *engine, struct slice test_id) {
    uint32_t node = 0;
    if (!scene_checks_find_node(engine, test_id, &node))
        return false;
    struct api_event event = {.kind = API_EVENT_PRESS};
    event.press.node = node;
    enum verdict result = core_engine_core_engine_post(engine, event);
    if (result == VERDICT_QUEUED)
        result = core_engine_core_engine_run(engine);
    return result == VERDICT_ACCEPTED;
}

static bool scene_checks_modal_nodes(const struct snapshot_snapshot *scene, uint32_t *modal,
                                     uint32_t *inside, uint32_t *outside) {
    struct u32_list order = verify_scene_paint_order(scene);
    struct u32_option found_modal = {};
    for (uint32_t i = 0; i < order.count; i++) {
        struct scene_role_option role = snapshot_snapshot_role(scene, order.at[i]);
        if (role.some && (role.value == SCENE_ROLE_DIALOG || role.value == SCENE_ROLE_ALERTDIALOG)
            && !snapshot_snapshot_inert(scene, order.at[i]))
            found_modal = (struct u32_option){true, order.at[i]};
    }
    if (!found_modal.some)
        return false;
    struct u32_option child = {}, external = {};
    for (uint32_t i = 0; i < order.count; i++) {
        uint32_t node = order.at[i];
        if (node != found_modal.value
            && verify_scene_descendant(scene, node, found_modal.value) && !child.some)
            child = (struct u32_option){true, node};
        if (!verify_scene_descendant(scene, node, found_modal.value) && !external.some)
            external = (struct u32_option){true, node};
    }
    if (!child.some || !external.some)
        return false;
    *modal = found_modal.value;
    *inside = child.value;
    *outside = external.value;
    return true;
}

static bool scene_checks_quiet_scroll_receipt(void) {
    static const char source[] =
        "component QuietScroll:\n"
        "  view:\n"
        "    column width=300 height=200 overflow-y=\"auto\" testId=\"quiet\"\n"
        "      text \"quiet\"\n";
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-scene-checks-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;

    struct slice app_dir = slice_of(root);
    struct slice app_file = path_join(app_dir, TEXT("app.contract"));
    FILE *file = fopen(slice_c(app_file), "wb");
    if (!file) {
        rmdir(slice_c(app_dir));
        return false;
    }
    size_t source_length = sizeof source - 1;
    bool wrote = fwrite(source, 1, source_length, file) == source_length;
    bool closed = fclose(file) == 0;
    if (!wrote || !closed) {
        unlink(slice_c(app_file));
        rmdir(slice_c(app_dir));
        return false;
    }

    struct cli_session_params params = {
        .cwd = app_dir,
        .args = OBJECT({TEXT("depth"), json_u64(1)}),
    };
    struct cli_outcome outcome = verify_fixture_run(&params);
    struct slice response = json_print(outcome.result);
    bool advisory = slice_contains(
        response,
        TEXT("quiet-scroll app-authoring advisory: 1/1 scroll container(s) have zero engine scroll readers"));

    unlink(slice_c(app_file));
    rmdir(slice_c(app_dir));
    return advisory;
}

static bool scene_checks_pointer_reachability(void) {
    static const char clean_source[] =
        "component CleanBtn:\n"
        "  state n = 0\n"
        "  action tap:\n"
        "    n = n + 1\n"
        "  view:\n"
        "    column width=300 height=200 overflow-y=\"auto\" testId=\"scroller\":\n"
        "      button press=tap width=120 height=48 testId=\"target\":\n"
        "        text \"Go\"\n";
    static const char covered_source[] =
        "component CoveredBtn:\n"
        "  state n = 0\n"
        "  action tap:\n"
        "    n = n + 1\n"
        "  view:\n"
        "    column position=\"relative\" width=300 height=200:\n"
        "      button press=tap position=\"absolute\" left=20 top=20 width=120 height=48 testId=\"target\":\n"
        "        text \"Hidden\"\n"
        "      button press=tap position=\"absolute\" left=0 top=0 width=200 height=120 testId=\"cover\":\n"
        "        text \"Cover\"\n";
    struct scene_checks_fixture clean = {};
    if (!scene_checks_fixture_new(slice_of(clean_source), &clean)) {
        fprintf(stderr, "scene-check: could not create clean pointer fixture\n");
        return false;
    }
    struct verify_reachability_report visible =
        verify_check_pointer_reachability(&clean.scene, nullptr, nullptr);
    bool clean_ok = visible.checked_controls > 0 && visible.occluded.count == 0;
    scene_checks_fixture_drop(&clean);
    if (!clean_ok) {
        fprintf(stderr,
                "scene-check: clean pointer fixture checked %u controls and reported %u occluded\n",
                visible.checked_controls, visible.occluded.count);
        return false;
    }

    struct scene_checks_fixture covered = {};
    if (!scene_checks_fixture_new(slice_of(covered_source), &covered)) {
        fprintf(stderr, "scene-check: could not create covered pointer fixture\n");
        return false;
    }
    uint32_t target = 0;
    if (!scene_checks_find_node(covered.engine, TEXT("target"), &target)) {
        fprintf(stderr, "scene-check: covered pointer fixture has no target node\n");
        scene_checks_fixture_drop(&covered);
        return false;
    }
    struct verify_reachability_report occluded =
        verify_check_pointer_reachability(&covered.scene, nullptr, nullptr);
    bool found_occluded = false;
    for (uint32_t i = 0; i < occluded.occluded.count; i++) {
        const struct u32_option_list *hits = &occluded.occluded.at[i].hits_observed;
        bool saw_hit = false;
        for (uint32_t j = 0; j < hits->count; j++)
            saw_hit |= hits->at[j].some;
        found_occluded |= occluded.occluded.at[i].node == target && hits->count == 5 && saw_hit;
    }
    bool covered_ok = occluded.checked_controls > 1 && found_occluded;
    if (!covered_ok)
        fprintf(stderr,
                "scene-check: covered pointer fixture checked %u controls; target %u "
                "occlusion=%s (expected an observed hit among 5 initial samples)\n",
                occluded.checked_controls, target, found_occluded ? "found" : "missing");
    scene_checks_fixture_drop(&covered);
    return covered_ok;
}

static bool scene_checks_modal_focus(void) {
    static const char source[] =
        "component ModalFocus:\n"
        "  view:\n"
        "    column width=320 height=240:\n"
        "      button commandfor=\"modal\" command=\"show-modal\" testId=\"open-modal\":\n"
        "        text \"Open\"\n"
        "      dialog id=\"modal\" role=\"dialog\" width=240 height=160:\n"
        "        button testId=\"inside-modal\":\n"
        "          text \"Inside\"\n";
    struct scene_checks_fixture fixture = {};
    if (!scene_checks_fixture_new(slice_of(source), &fixture))
        return false;
    if (!scene_checks_press(fixture.engine, TEXT("open-modal"))) {
        fprintf(stderr, "scene-check: could not press open-modal control\n");
        scene_checks_fixture_drop(&fixture);
        return false;
    }
    struct slice error = {};
    if (!dev_read_scene_raw(fixture.engine, &fixture.scene, &error)) {
        fprintf(stderr, "scene-check: modal scene read failed: %.*s\n", (int)error.length,
                error.at ? error.at : "");
        scene_checks_fixture_drop(&fixture);
        return false;
    }
    uint32_t modal = 0, inside = 0, outside = 0;
    if (!scene_checks_modal_nodes(&fixture.scene, &modal, &inside, &outside)) {
        fprintf(stderr, "scene-check: could not find active modal and inside/outside nodes\n");
        scene_checks_fixture_drop(&fixture);
        return false;
    }
    struct verify_focus_report contained =
        verify_check_modal_focus_and_back(&fixture.scene, (struct u32_option){true, inside},
                                          (struct u32_option){true, inside});
    struct verify_focus_report escaped =
        verify_check_modal_focus_and_back(&fixture.scene, (struct u32_option){true, outside},
                                          (struct u32_option){});
    struct verify_focus_report missing_restore =
        verify_check_modal_focus_and_back(&fixture.scene, (struct u32_option){},
                                          (struct u32_option){true, UINT32_MAX});
    bool escape_reported = false;
    for (uint32_t i = 0; i < escaped.violations.count; i++)
        escape_reported |= slice_contains(escaped.violations.at[i], TEXT("modal focus escape"));
    bool ok = contained.violations.count == 0 && escape_reported
              && missing_restore.violations.count == 1;
    if (contained.violations.count)
        fprintf(stderr, "scene-check: contained modal focus produced %u violation(s); first: %.*s\n",
                contained.violations.count, (int)contained.violations.at[0].length,
                contained.violations.at[0].at);
    else if (!escape_reported)
        fprintf(stderr, "scene-check: outside focus did not report modal focus escape (%u violation(s))\n",
                escaped.violations.count);
    else if (missing_restore.violations.count != 1)
        fprintf(stderr, "scene-check: missing Back restoration produced %u violation(s), expected 1\n",
                missing_restore.violations.count);
    else if (!slice_contains(missing_restore.violations.at[0], TEXT("Back focus restoration")))
        fprintf(stderr, "scene-check: missing Back restoration had unexpected first violation: %.*s\n",
                (int)missing_restore.violations.at[0].length, missing_restore.violations.at[0].at);
    scene_checks_fixture_drop(&fixture);
    return ok;
}

static const char scene_checks_route_source[] =
        "routes nav:\n"
        "  home \"/\":\n"
        "    detail \"/detail\"\n"
        "component RouteChecks:\n"
        "  action detail:\n"
        "    nav = push(nav, \"/detail\")\n"
        "  view:\n"
        "    main navigationBack=\"back\" width=\"100%\" height=\"100%\":\n"
        "      for entry in stack(nav) key=entry.id:\n"
        "        column navigationKey=`${entry.id}` position=\"absolute\" inset=0:\n"
        "          if entry.name == \"home\":\n"
        "            button \"Detail\" press=detail testId=\"open-detail\"\n"
        "          if entry.name == \"detail\":\n"
        "            text \"Detail\"\n";

static bool scene_checks_covered_routes(void) {
    struct scene_checks_fixture fixture = {};
    if (!scene_checks_fixture_new(slice_of(scene_checks_route_source), &fixture))
        return false;
    if (!scene_checks_press(fixture.engine, TEXT("open-detail"))) {
        fprintf(stderr, "scene-check: could not press open-detail control\n");
        scene_checks_fixture_drop(&fixture);
        return false;
    }
    struct slice error = {};
    if (!dev_read_scene_raw(fixture.engine, &fixture.scene, &error)) {
        fprintf(stderr, "scene-check: route scene read failed: %.*s\n", (int)error.length,
                error.at ? error.at : "");
        scene_checks_fixture_drop(&fixture);
        return false;
    }
    struct scene_entry_slice_pair_ref_list entries =
        snapshot_snapshot_entries(&fixture.scene);
    bool valid = entries.count >= 2;
    struct slice_set opaque = {};
    if (valid) {
        const struct scene_entry_slice_pair *top = entries.at[entries.count - 1];
        slice_set_add(&opaque, top->second);
        struct verify_route_cover_report report =
            verify_check_covered_routes(&fixture.scene, &opaque);
        valid = report.violations.count == 0;
        if (!valid)
            fprintf(stderr, "scene-check: covered-route policy reported %u violation(s); first: %.*s\n",
                    report.violations.count, report.violations.count ? (int)report.violations.at[0].length : 0,
                    report.violations.count ? report.violations.at[0].at : "");
    } else {
        fprintf(stderr, "scene-check: route fixture has %u entries, expected at least 2\n", entries.count);
    }
    scene_checks_fixture_drop(&fixture);
    return valid;
}

bool verify_test_scene_checks(void) {
    bool quiet_scroll = scene_checks_quiet_scroll_receipt();
    bool pointer_reachability = scene_checks_pointer_reachability();
    bool modal_focus = scene_checks_modal_focus();
    bool covered_routes = scene_checks_covered_routes();
    if (!quiet_scroll)
        fprintf(stderr, "scene-check: quiet-scroll advisory receipt failed\n");
    if (!pointer_reachability)
        fprintf(stderr, "scene-check: pointer reachability clean/occluded fixture failed\n");
    if (!modal_focus)
        fprintf(stderr, "scene-check: modal focus containment/escape/restoration failed\n");
    if (!covered_routes)
        fprintf(stderr, "scene-check: covered-route policy fixture failed\n");
    return quiet_scroll && pointer_reachability && modal_focus && covered_routes;
}
