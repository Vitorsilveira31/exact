// session/src/test_driver/{calls,expect,input}.rs
#include "contract-test.h"
#include "../core-engine/development-menus.h"
#include "../core-engine/development-views.h"
#include "../model/verdict.h"

static bool fail(struct slice *error, struct slice message) {
    *error = message;
    return false;
}

static struct slice missing_hint(const struct plan *plan, struct slice target) {
    struct slice lower = slice_ascii_lower(target);
    size_t limit = slice_characters(target) / 3;
    if (limit < 2)
        limit = 2;
    struct slice_option best = {};
    EACH (node, plan->nodes) {
        struct slice_option id = sites_literal_text(plan, node, GENERATED_PROP_ID_TEST_ID);
        if (!id.some)
            continue;
        if (slice_equal(id.value, target))
            return TEXT(" (the source has it; it is not on screen at this step)");
        size_t d = spelling_edit_distance(lower, slice_ascii_lower(id.value));
        if (d < limit || (d == limit && (!best.some || slice_order(&id.value, &best.value) < 0))) {
            limit = d;
            best = id;
        }
    }
    return best.some ? format(" (did you mean {:?}?)", best.value) : (struct slice){};
}

static bool find(struct contract_test *t, struct slice target, struct u32_option *node, struct slice *error) {
    struct api_question q = {.kind = API_QUESTION_FIND, .find = {.test_id = target}};
    struct answered answer;
    enum verdict refusal;
    if (!core_engine_core_engine_sync(t->engine, q, &answer, &refusal) || answer.kind != ANSWERED_NODE)
        return fail(error, format("could not read the test witness {:?}", target));
    *node = answer.node;
    return true;
}

static bool read_text(struct contract_test *t, uint32_t node, struct slice target, struct slice *text,
                      struct slice *error) {
    struct api_question q = {.kind = API_QUESTION_TEXT, .text = {.node = node}};
    struct answered answer;
    enum verdict refusal;
    if (!core_engine_core_engine_sync(t->engine, q, &answer, &refusal) || answer.kind != ANSWERED_TEXTS)
        return fail(error, format("could not read text for {:?}", target));
    *text = slice_join(answer.texts, (struct slice){});
    return true;
}

static bool require(struct contract_test *t, struct slice target, struct slice what, bool press,
                    uint32_t *out, struct slice *error) {
    struct u32_option node;
    TRY(find(t, target, &node, error));
    if (node.some) {
        *out = node.value;
        return true;
    }
    if (press) {
        struct u32_list named = {};
        TRY(dev_named_controls(t->engine, target, &named, error));
        if (named.count == 1) {
            *out = named.at[0];
            return true;
        }
        if (named.count > 1)
            return fail(
                error,
                format("the Contract test found {} controls named {:?}; give the one to press a testId",
                       named.count, target));
    }
    return fail(error,
                format("the Contract test found no {} {:?}{}", what, target, missing_hint(t->plan, target)));
}

static bool expect_disabled(struct contract_test *t, struct slice target, bool disabled,
                            struct slice *error) {
    struct api_question q = {.kind = API_QUESTION_DISABLED, .disabled = {.test_id = target}};
    struct answered answer;
    enum verdict refusal;
    if (!core_engine_core_engine_sync(t->engine, q, &answer, &refusal) || answer.kind != ANSWERED_DISABLED)
        return fail(error, format("could not read the disabled state of {:?}", target));
    if (!answer.disabled.some)
        return fail(error, format("no node has test ID {:?}", target));
    if (answer.disabled.value != disabled)
        return fail(error, format("expected {} {:?}", disabled ? TEXT("disabled") : TEXT("enabled"), target));
    return true;
}

static bool key_refusal(struct slice target, struct slice key, enum verdict verdict, struct slice *error) {
    if (slice_equal(key, TEXT("Enter")))
        return fail(error, format("Enter was refused for {:?}. Use a visible, enabled input with a submit "
                                  "handler and no keydown handler.",
                                  target));
    if (verdict == VERDICT_DROPPED)
        return fail(
            error, format("Key {:?} needs a focused control with a keydown handler. Check the focus of {:?}.",
                          key, target));
    if (!key.length || key.length > MAX_NATIVE_KEY_BYTES)
        return fail(error,
                    format("Use a key of 1 to {} UTF-8 bytes for {:?}.", MAX_NATIVE_KEY_BYTES, target));
    return fail(error, format("Key input was refused for {:?}. Use a keyboard host to test password fields.",
                              target));
}

static bool post(struct contract_test *t, const struct test_steps_step *step, struct slice kind,
                 struct api_event event, struct slice *error) {
    struct core_engine_core_engine *engine = t->engine;
    uint64_t first = core_engine_core_engine_recorded(engine);
    enum verdict verdict = core_engine_core_engine_post(engine, event);
    if (verdict == VERDICT_QUEUED)
        verdict = core_engine_core_engine_run(engine);
    if (step->kind == TEST_STEPS_STEP_TAP_REFUSAL || step->kind == TEST_STEPS_STEP_TYPE_REFUSAL) {
        if (verdict == VERDICT_DROPPED || verdict == VERDICT_COMMIT_REFUSED)
            return true;
        if (verdict == VERDICT_ACCEPTED)
            return fail(error,
                        format("the Contract test expected {} to be refused, but it was accepted", kind));
        return fail(error, format("the Contract test expected {} to be refused, got Verdict({})", kind,
                                  session_verdict_debug(verdict)));
    }
    if (verdict == VERDICT_ACCEPTED)
        return true;
    if (step->kind == TEST_STEPS_STEP_KEY && (verdict == VERDICT_DROPPED || verdict == VERDICT_APP_REFUSED))
        return key_refusal(step->key.target, step->key.key, verdict, error);
    if (verdict == VERDICT_COMMIT_REFUSED && engine->inspect.dev && engine->log.turns.count) {
        const struct api_turn *turn = LAST(engine->log.turns);
        if (turn->index >= first
            && (turn->verdict == VERDICT_COMMIT_REFUSED || turn->verdict == VERDICT_APP_REFUSED)) {
            const struct development_detail *detail =
                u64_development_detail_map_get(engine->inspect.dev->details, turn->index);
            struct slice why =
                detail && detail->refusal.some ? detail->refusal.value : verdict_fix(turn->verdict);
            return fail(error, format("the Contract test's {} was refused ({})", kind, why));
        }
    }
    return fail(error, format("the Contract test's {} was refused", kind));
}

bool contract_test_tree(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    struct u32_option found;
    uint32_t node;
    switch (step->kind) {
    case TEST_STEPS_STEP_EXPECT_TREE: {
        struct slice target = step->expect_tree.target;
        TRY(find(t, target, &found, error));
        if (found.some != step->expect_tree.present)
            return fail(error,
                        format("expected tree to {} {:?}", found.some ? TEXT("omit") : TEXT("have"), target));
        return true;
    }
    case TEST_STEPS_STEP_EXPECT_TEXT: {
        struct slice target = step->expect_text.target, value = step->expect_text.value;
        TRY(find(t, target, &found, error));
        if (!found.some)
            return fail(error, format("expected text {:?} to be {:?}, but no node has testId {:?}{}", target,
                                      value, target, missing_hint(t->plan, target)));
        struct slice actual;
        TRY(read_text(t, found.value, target, &actual, error));
        if (!slice_equal(actual, value))
            return fail(error,
                        format("expected text {:?} to be {:?}, got Some({:?})", target, value, actual));
        return true;
    }
    case TEST_STEPS_STEP_EXPECT_DISABLED:
        return expect_disabled(t, step->expect_disabled.target, step->expect_disabled.disabled, error);
    case TEST_STEPS_STEP_EXPECT_FOCUSED:
    case TEST_STEPS_STEP_EXPECT_NAME: {
        struct slice target = step->kind == TEST_STEPS_STEP_EXPECT_NAME ? step->expect_name.target
                                                                        : step->expect_focused.target;
        TRY(find(t, target, &found, error));
        if (!found.some)
            return fail(error, format("no node has test ID {:?}", target));
        if (step->kind == TEST_STEPS_STEP_EXPECT_FOCUSED) {
            struct u32_option focus = dev_authored_focus(t->engine);
            if (!focus.some || focus.value != found.value)
                return fail(error, format("expected {:?} to be focused", target));
            return true;
        }
        struct slice_option name;
        TRY(dev_control_name(t->engine, found.value, &name, error));
        if (!name.some)
            return fail(error, format("no accessible control has test ID {:?}", target));
        if (!slice_equal(name.value, step->expect_name.value))
            return fail(error, format("expected name {:?} to be {:?}, got {:?}", target,
                                      step->expect_name.value, name.value));
        return true;
    }
    case TEST_STEPS_STEP_TAP:
    case TEST_STEPS_STEP_TAP_REFUSAL: {
        enum tap_form_kind form = step->tap.form.kind;
        if (step->tap.modifiers.length || (form != TAP_FORM_PRESS && form != TAP_FORM_CONTEXTMENU))
            break;
        bool press = form == TAP_FORM_PRESS;
        TRY(require(t, step->tap.target, press ? TEXT("control") : TEXT("context target"), press, &node,
                    error));
        struct api_event event =
            press ? (struct api_event){.kind = API_EVENT_PRESS, .press = {.node = node}}
                  : (struct api_event){.kind = API_EVENT_CONTEXT_MENU, .context_menu = {.node = node}};
        return post(t, step, TEXT("Tap"), event, error);
    }
    case TEST_STEPS_STEP_TYPE:
    case TEST_STEPS_STEP_TYPE_REFUSAL: {
        struct slice target = step->type.target, text = step->type.text;
        TRY(require(t, target, TEXT("field"), false, &node, error));
        if (step->type.append) {
            struct slice current;
            TRY(read_text(t, node, target, &current, error));
            text = format("{}{}", current, text);
        }
        struct api_event event = {.kind = API_EVENT_TEXT, .text = {.node = node, .text = text}};
        return post(t, step, TEXT("Type"), event, error);
    }
    case TEST_STEPS_STEP_CLIPBOARD: {
        if (!slice_equal(step->clipboard.edit, TEXT("paste")))
            break;
        TRY(require(t, step->clipboard.target, TEXT("field"), false, &node, error));
        struct api_event event = {.kind = API_EVENT_PASTE,
                                  .paste = {.node = node, .text = step->clipboard.text}};
        return post(t, step, TEXT("Clipboard"), event, error);
    }
    case TEST_STEPS_STEP_KEY: {
        if (step->key.phase.some || step->key.duration.some)
            break;
        TRY(require(t, step->key.target, TEXT("key target"), false, &node, error));
        struct slice key = step->key.key;
        struct api_event event =
            slice_equal(key, TEXT("Enter"))
                ? (struct api_event){.kind = API_EVENT_ENTER, .enter = {.node = node}}
                : (struct api_event){.kind = API_EVENT_KEY, .key = {.node = node, .key = key}};
        return post(t, step, TEXT("Key"), event, error);
    }
    case TEST_STEPS_STEP_SCROLL: {
        struct slice id = step->scroll.target;
        TRY(find(t, id, &found, error));
        if (!found.some) {
            PUSH(&t->result->assertions, {step->scroll.span,
                format("the Contract test found no scroll target {:?}{}", id, missing_hint(t->plan, id))});
            return false;
        }
        struct api_event event = {.kind = API_EVENT_REVEAL, .reveal = {.node = found.value}};
        enum verdict verdict = core_engine_core_engine_post(t->engine, event);
        if (verdict == VERDICT_QUEUED)
            verdict = core_engine_core_engine_run(t->engine);
        if (verdict == VERDICT_ACCEPTED)
            return true;
        if (verdict == VERDICT_DROPPED) {
            PUSH(&t->result->assertions, {step->scroll.span, format("scroll target {:?} is unavailable", id)});
            return false;
        }
        return fail(error, TEXT("the Contract test's scroll was refused"));
    }
    default:
        break;
    }
    return fail(error, TEXT("the Contract test requires a host for this input"));
}
