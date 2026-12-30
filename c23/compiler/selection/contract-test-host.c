// session/src/test_driver.rs. A host-only input cannot earn a pass, even if a refusal was expected.
#include "contract-test.h"

static struct slice tap_requirement(const struct test_steps_step *step) {
    if (step->tap.modifiers.length)
        return TEXT("a modified press");
    switch (step->tap.form.kind) {
    case TAP_FORM_PRESS:
    case TAP_FORM_CONTEXTMENU:
        return (struct slice){};
    case TAP_FORM_PRESS_AT:
        return TEXT("a press at a point");
    case TAP_FORM_HOVER:
        return TEXT("pointer hover");
    case TAP_FORM_DBLCLICK:
        return TEXT("a double click");
    case TAP_FORM_DRAG_ENTER:
        return TEXT("drag entry");
    case TAP_FORM_DROP:
        return TEXT("a drop");
    case TAP_FORM_INTO:
        return TEXT("a keyed row reveal");
    case TAP_FORM_PINCH:
        return TEXT("a pinch");
    case TAP_FORM_WHEEL:
        return TEXT("wheel input");
    case TAP_FORM_HISTORY:
        return TEXT("browser history navigation");
    case TAP_FORM_MEDIA_SESSION:
        return TEXT("a media session action");
    }
}

static struct slice host_only(const struct test_steps_step *step) {
    switch (step->kind) {
    case TEST_STEPS_STEP_TAP:
    case TEST_STEPS_STEP_TAP_REFUSAL:
        return tap_requirement(step);
    case TEST_STEPS_STEP_SCREENSHOT_REGION:
        return TEXT("a screenshot comparison. Run `exact test web`");
    case TEST_STEPS_STEP_KEY:
        if (step->key.phase.some || step->key.duration.some)
            return TEXT("a key phase or held key");
        break;
    case TEST_STEPS_STEP_DRAG:
        if (step->drag.to.some || step->drag.into.some || step->drag.mouse
            || step->drag.path.count || step->drag.during.count)
            return TEXT("a drag");
        break;
    default:
        break;
    }
    return (struct slice){};
}

static struct slice unavailable(struct slice hosts, const struct test_steps_step *step) {
    struct slice word;
    switch (step->kind) {
    case TEST_STEPS_STEP_BURST:
        if (slice_is(hosts, "web"))
            return (struct slice){};
        return format("{} tests do not support `burst`. Remove any `on` list and run `exact test` without "
                      "a host, on macOS or Linux, to hold replies between inputs.", hosts);
    case TEST_STEPS_STEP_FAIL_CALL:
        if (slice_is(hosts, "web"))
            return (struct slice){};
        word = TEXT("fail call");
        break;
    case TEST_STEPS_STEP_STORED_SECRET:
        word = TEXT("stored secret");
        break;
    case TEST_STEPS_STEP_EXPECT_STORED_SECRET:
        word = TEXT("expect stored secret");
        break;
    case TEST_STEPS_STEP_FAIL_SECRET:
        word = TEXT("fail secret");
        break;
    default:
        return (struct slice){};
    }
    return format("{} tests do not support `{}`. Run this case with `exact test` without a host.", hosts, word);
}

struct slice contract_test_host_requirement(const struct test_decl *test, struct syntax_span *span) {
    struct slice hosts = slice_join(test->hosts, TEXT(", "));
    EACH (step, test->steps) {
        struct slice reason = hosts.length ? unavailable(hosts, step) : host_only(step);
        if (reason.length) {
            *span = test_steps_step_span(step);
            return hosts.length ? reason : format("line {} requires a host for {}", span->line, reason);
        }
    }
    *span = test->span;
    return hosts.length ? format("requires a host from {}", hosts) : (struct slice){};
}
