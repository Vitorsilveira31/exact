// session/src/test_driver/{calls.rs,../test_driver.rs} and session/src/state/between.rs
#include "contract-test-record.h"
#include "../model/verdict.h"

enum test_orientation {
    PORTRAIT,
    LANDSCAPE_LEFT,
    PORTRAIT_UPSIDE_DOWN,
    LANDSCAPE_RIGHT
};

struct contract_test_viewport {
    struct api_viewport size;
    struct f32_x4_option edges;
    struct f32_x2_option hinge;
    bool folded;
    enum test_orientation orientation;
};

static const struct api_viewport initial = {390, 844, 17};

static void publish_page(void *context, struct host_facts *facts) {
    facts->window_page = (struct page_page_option){true, *(const struct page_page *)context};
}

static void publish_activities(void *context, struct host_facts *facts) {
    facts->activities_linked = false;
    facts->activities_json = (struct slice_option){true, slice_copy(*(const struct slice *)context)};
}

static enum verdict preference(struct core_engine_core_engine *engine, struct slice name, struct slice value) {
    struct viewport_sample sample = core_engine_core_engine_viewport_sample(engine);
    // The high bits of preferences describe the panes and must survive media changes.
    const uint32_t reduced_motion = 1u, dark = 1u << 4;
    if (slice_is(name, "prefers-reduced-motion") && slice_in(value, "reduce", "no-preference")) {
        sample.preferences = (sample.preferences & ~reduced_motion) | (slice_is(value, "reduce") ? reduced_motion : 0);
    } else if (slice_is(name, "prefers-color-scheme") && slice_in(value, "dark", "light")) {
        sample.preferences = (sample.preferences & ~dark) | (slice_is(value, "dark") ? dark : 0);
    } else if (slice_is(name, "root-font-size")) {
        struct slice size;
        if (!slice_strip_suffix(value, TEXT("px"), &size))
            size = value;
        if (!slice_f32(size, &sample.font))
            return VERDICT_APP_REFUSED;
    } else if (slice_is(name, "visibility-state") && slice_in(value, "hidden", "visible")) {
        struct page_page page = core_engine_core_engine_window_page(engine);
        bool hidden = slice_is(value, "hidden");
        if (page.hidden == hidden && page.has_focus != hidden)
            return VERDICT_IDLE;
        page.hidden = hidden;
        page.has_focus = !hidden;
        return core_engine_core_engine_update_host_facts(engine, publish_page, &page);
    } else if (slice_is(name, "exactActivities")) {
        return core_engine_core_engine_update_host_facts(engine, publish_activities, &value);
    } else {
        return VERDICT_APP_REFUSED;
    }
    return core_engine_core_engine_resize_with_sample(engine, sample);
}

bool contract_test_preference_step(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    bool answer = step->kind == TEST_STEPS_STEP_ANSWER_CALL;
    struct slice word = answer ? TEXT("answer source") : TEXT("prefer");
    struct slice name = answer ? step->answer_call.source : step->prefer.name;
    struct slice value = answer ? step->answer_call.body : step->prefer.value;
    uint32_t line = answer ? step->answer_call.span.line : step->prefer.span.line;
    enum verdict verdict = preference(t->engine, name, value);
    if (verdict == VERDICT_ACCEPTED && t->report)
        contract_test_between(t, format("TestPreference {{ name: {:?}, value: {:?} }}", name, value));
    if (verdict == VERDICT_ACCEPTED || verdict == VERDICT_IDLE)
        return true;
    if (verdict == VERDICT_APP_REFUSED)
        *error = format("line {}: unsupported test preference `{} {} {}`", line, word, name, value);
    else
        *error = format("line {}: `{} {} {}` returned Verdict({})", line, word, name, value,
                        session_verdict_debug(verdict));
    return false;
}

static bool distances(struct slice value, float *out, uint32_t count, struct slice why, struct slice *error) {
    struct slice_list parts = slice_split_whitespace(value);
    if (parts.count != count) {
        *error = why;
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        if (!slice_f32(parts.at[i], &out[i]) || !isfinite(out[i]) || out[i] < 0) {
            *error = why;
            return false;
        }
    }
    return true;
}

static bool insets(struct slice value, struct f32_x4 *edges, struct slice *error) {
    return distances(value, edges->at, 4,
                     TEXT("prefer safe-area needs four finite nonnegative insets in top, right, bottom, left order"),
                     error);
}

static bool hinge(struct contract_test_viewport *view, struct slice value, struct slice *error) {
    struct f32_x2 pair;
    TRY(distances(value, pair.at, 2, TEXT("prefer hinge needs a nonnegative start and gap"), error));
    view->hinge = (struct f32_x2_option){true, pair};
    return true;
}

static bool landscape(enum test_orientation orientation) {
    return orientation == LANDSCAPE_LEFT || orientation == LANDSCAPE_RIGHT;
}

static bool columns(const struct contract_test_viewport *view) {
    return view->size.width > view->size.height
           || (view->size.width == view->size.height && landscape(view->orientation));
}

static struct env_viewport_fold duo_fold(const struct contract_test_viewport *view) {
    float w = view->size.width, h = view->size.height;
    float start = view->hinge.some ? view->hinge.value.at[0] : fmaxf(w, h) / 2.f;
    float gap = view->hinge.some ? view->hinge.value.at[1] : 0.f;
    float end = start + gap;
    struct env_viewport_fold fold = env_viewport_fold_continuous();
    fold.posture = 1;
    fold.separating = true;
    fold.segment_count = 2;
    if (columns(view)) {
        fold.cols = 2;
        fold.hinge_x = start;
        fold.hinge_w = gap;
        fold.segments.at[0] = (struct segment_rect){0, 0, start, h};
        fold.segments.at[1] = (struct segment_rect){end, 0, w - end, h};
    } else {
        fold.rows = 2;
        fold.hinge_y = start;
        fold.hinge_h = gap;
        fold.segments.at[0] = (struct segment_rect){0, 0, w, start};
        fold.segments.at[1] = (struct segment_rect){0, end, w, h - end};
    }
    return fold;
}

static bool resize(struct contract_test *t, struct slice *error) {
    const struct contract_test_viewport *view = t->viewport;
    struct api_viewport size = view->size;
    if (view->folded && view->hinge.some) {
        float start = view->hinge.value.at[0];
        if (start <= 0 || start + view->hinge.value.at[1] >= fmaxf(size.width, size.height)) {
            *error = TEXT("prefer hinge must leave room for both panes");
            return false;
        }
    }

    // The host controls body font size and keyboard overlap independently of window size.
    struct viewport_sample sample = core_engine_core_engine_viewport_sample(t->engine);
    size.font = sample.font;
    enum verdict verdict;
    if (!view->folded && !view->edges.some && !sample.fold.posture) {
        verdict = core_engine_core_engine_resize(t->engine, size);
    } else {
        sample.width = size.width;
        sample.height = size.height;
        if (view->edges.some) {
            const float *e = view->edges.value.at;
            sample.safe_area = (struct safe_area_insets){e[0], e[1], e[2], e[3]};
        }
        sample.fold = view->folded ? duo_fold(view) : env_viewport_fold_continuous();
        verdict = core_engine_core_engine_resize_with_sample(t->engine, sample);
        if (verdict == VERDICT_IDLE)
            return true;
    }
    if (verdict == VERDICT_ACCEPTED) {
        if (t->report) {
            const float *edges = view->edges.value.at, *hinge = view->hinge.value.at;
            struct slice insets = view->edges.some
                ? format("Some([{:?}, {:?}, {:?}, {:?}])", edges[0], edges[1], edges[2], edges[3]) : TEXT("None");
            struct slice panes = view->hinge.some ? format("Some([{:?}, {:?}])", hinge[0], hinge[1]) : TEXT("None");
            const struct slice orientations[] = {
                TEXT("Portrait"), TEXT("LandscapeLeft"), TEXT("PortraitUpsideDown"), TEXT("LandscapeRight")};
            contract_test_between(t, format("TestViewport(Viewport {{ width: {:?}, height: {:?}, font: {:?} }}, "
                                            "{}, {}, {}, {})", size.width, size.height, size.font,
                                            insets, view->folded, panes, orientations[view->orientation]));
        }
        return true;
    }
    *error = format("the session refused the {} by {} viewport", size.width, size.height);
    return false;
}

static bool rotate(struct contract_test *t, struct slice orientation, struct slice *error) {
    enum test_orientation next;
    if (slice_is(orientation, "portrait"))
        next = PORTRAIT;
    else if (slice_is(orientation, "landscapeLeft"))
        next = LANDSCAPE_LEFT;
    else if (slice_is(orientation, "portraitUpsideDown"))
        next = PORTRAIT_UPSIDE_DOWN;
    else if (slice_is(orientation, "landscapeRight"))
        next = LANDSCAPE_RIGHT;
    else {
        *error = format("unsupported orientation {}", orientation);
        return false;
    }

    struct contract_test_viewport *view = t->viewport;
    struct contract_test_viewport before = *view;
    uint32_t turns = (next + 4 - before.orientation) % 4;
    // A turn from portrait puts the old top edge on the left, bottom, then right.
    uint32_t leading = ((columns(&before) ? 3 : 0) + 4 - turns) % 4;
    if (view->hinge.some && (leading == 1 || leading == 2)) {
        float *pair = view->hinge.value.at;
        pair[0] = fmaxf(view->size.width, view->size.height) - pair[0] - pair[1];
    }
    if (view->edges.some)
        for (uint32_t i = 0; i < 4; i++)
            view->edges.value.at[i] = before.edges.value.at[(i + turns) % 4];
    view->orientation = next;
    // A resize changes the aspect ratio without turning the edges.
    if ((view->size.width > view->size.height) != landscape(next)) {
        view->size.width = before.size.height;
        view->size.height = before.size.width;
    }
    bool split_changed = view->folded
                         && (columns(view) != columns(&before) || !f32_x2_option_equal(before.hinge, view->hinge));
    if (api_viewport_equal(before.size, view->size) && f32_x4_option_equal(before.edges, view->edges)
        && !split_changed)
        return true;
    return resize(t, error);
}

bool contract_test_viewport_launch(struct contract_test *t, struct test_steps_step_list launch,
                                   struct slice *error) {
    // Reload preserves the last turn, edges and hinge, but starts with a fresh engine.
    if (!t->viewport) {
        struct contract_test_viewport view = {.size = initial};
        EACH (step, launch) {
            if (step->kind == TEST_STEPS_STEP_SIZE) {
                view.size.width = (float)step->size.width;
                view.size.height = (float)step->size.height;
            } else if (step->kind == TEST_STEPS_STEP_PREFER) {
                if (slice_is(step->prefer.name, "safe-area")) {
                    TRY(insets(step->prefer.value, &view.edges.value, error));
                    view.edges.some = true;
                } else if (slice_is(step->prefer.name, "hinge")) {
                    TRY(hinge(&view, step->prefer.value, error));
                }
            }
        }
        view.orientation = view.size.width <= view.size.height ? PORTRAIT : LANDSCAPE_LEFT;
        t->viewport = BOX(view);
    }
    if (!api_viewport_equal(t->viewport->size, initial) || t->viewport->edges.some || t->viewport->folded)
        return resize(t, error);
    return true;
}

bool contract_test_viewport_step(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    struct contract_test_viewport *view = t->viewport;
    switch (step->kind) {
    case TEST_STEPS_STEP_ROTATE:
        return rotate(t, step->rotate.orientation, error);
    case TEST_STEPS_STEP_RESIZE:
        view->size.width = (float)step->resize.width;
        view->size.height = (float)step->resize.height;
        return resize(t, error);
    case TEST_STEPS_STEP_FOLD: {
        bool next = step->fold.degrees > 0 && step->fold.degrees < 180;
        if (view->folded == next)
            return true;
        view->folded = next;
        return resize(t, error);
    }
    case TEST_STEPS_STEP_PREFER:
        if (slice_is(step->prefer.name, "safe-area")) {
            struct f32_x4 edges;
            TRY(insets(step->prefer.value, &edges, error));
            if (f32_x4_equal(&edges, &view->edges.value))
                return true;
            view->edges = (struct f32_x4_option){true, edges};
            return resize(t, error);
        }
        if (slice_is(step->prefer.name, "hinge")) {
            TRY(hinge(view, step->prefer.value, error));
            return !view->folded || resize(t, error);
        }
        break;
    case TEST_STEPS_STEP_KEYBOARD_HEIGHT: {
        contract_test_fetch_input(t);
        t->before_data = false;
        struct f64_option points = step->keyboard_height.points;
        struct api_event event = {.kind = API_EVENT_KEYBOARD_HEIGHT};
        if (points.some)
            event.keyboard_height.points = (struct f32_option){true, (float)points.value};
        enum verdict verdict = core_engine_core_engine_post(t->engine, event);
        if (verdict == VERDICT_QUEUED)
            verdict = core_engine_core_engine_run(t->engine);
        if (verdict == VERDICT_ACCEPTED)
            return true;
        *error = format("the Contract test's {} was refused", TEST_STEPS_STEP_KINDS.at[step->kind]);
        return false;
    }
    default:
        break;
    }
    *error = format("the hostless test cannot run {}", TEST_STEPS_STEP_KINDS.at[step->kind]);
    return false;
}
