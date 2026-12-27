// Headless Contract tests use deterministic time. An idle advance does
// not render. Each due action sees the previous successful commit.
#ifdef EX_TIMERS
typedef struct {
    bool active;
    int token;
    double base, nominal, due;
    unsigned long long beat;
} TestDeadline;
static TestDeadline deadlines[EX_TIMERS];

// Compute from the anchor, multiplying before dividing so frame 60
// lands at exactly 1000 ms. A wait uses the global frame grid.
static double test_frame_at(double nominal) {
    unsigned long long beat = (unsigned long long)(nominal * 60.0 / 1000.0);
    if (beat && (beat - 1) * 1000.0 / 60.0 >= nominal) --beat;
    if (beat * 1000.0 / 60.0 < nominal) ++beat;
    return beat * 1000.0 / 60.0;
}
static void test_schedule(int i, bool start) {
    TestDeadline *d = &deadlines[i];
    double period = model.timers[i].delay;
    if (test_tasks[i].frame) {
        d->due = d->nominal = d->base + (++d->beat) * 1000.0 / 60.0;
    } else if (test_tasks[i].change) {
        d->due = d->nominal = clock_ms;
    } else if (test_tasks[i].wait_frame) {
        // A delayed repeat skips any nominal beats already passed.
        double base = start ? clock_ms : d->nominal;
        unsigned beats = start ? 1 : (unsigned)((d->due - base) / period) + 1;
        if (beats > 1 && base + (beats - 1) * period > d->due) --beats;
        if (!start && base + beats * period <= d->due) ++beats;
        d->nominal = base + beats * period;
        d->due = test_frame_at(d->nominal);
    } else {
        d->due = d->nominal = (start ? clock_ms : d->due) + period;
    }
}
static void test_sync(void) {
    for (int i = 0; i < EX_TIMERS; ++i) {
        TestDeadline *d = &deadlines[i];
        int token = ex_timer_token(i);
        if (ex_timer_delay(i) <= 0) {
            d->active = false;
        } else if (!d->active || token != d->token) {
            *d = (TestDeadline){.active = true, .token = token, .base = clock_ms};
            test_schedule(i, true);
        }
    }
}
static bool test_precedes(int i, int j) {
    if (deadlines[i].due != deadlines[j].due) return deadlines[i].due < deadlines[j].due;
    if (test_tasks[i].idle != test_tasks[j].idle) return !test_tasks[i].idle;
    return deadlines[i].nominal < deadlines[j].nominal;
}
#else
static void test_sync(void) {}
#endif

[[maybe_unused]] static void test_clock_start(void) {
#ifdef EX_TIMERS
    for (int i = 0; i < EX_TIMERS; ++i) deadlines[i].active = false;
    test_sync();
#endif
}

static void test_run_until(double target, bool held) {
    if (target < clock_ms || target > 9007199254740991.0) return;
#ifdef EX_TIMERS
    test_sync();
    for (unsigned fires = 0;; ++fires) {
        int next = -1;
        for (int i = 0; i < EX_TIMERS; ++i)
            if (deadlines[i].active && deadlines[i].due <= target &&
                (next < 0 || test_precedes(i, next))) next = i;
        if (next < 0) break;
        if (fires >= 4096) return;
        if (deadlines[next].due > clock_ms) clock_ms = deadlines[next].due;
        if (!test_tasks[next].once) test_schedule(next, false);
        int ok = ex_timer_fire(next);
        test_sync();
        // A plain clock step yields after a change. A held input resumes
        // after all the work that was due when the input arrived.
        if (!held && (!ok || test_tasks[next].change)) return;
    }
#else
    (void)held;
#endif
    clock_ms = target;
}
[[maybe_unused]] static void test_advance(double delta) {
    test_run_until(clock_ms + delta, false);
}
[[maybe_unused]] static void test_data_clock(void) {}
[[maybe_unused]] static void test_settle(void) {
    test_advance(0);
#ifdef EX_TIMERS
    // Settle only crosses the next millisecond, for at most 16 rounds.
    for (int pass = 0; pass < 16; ++pass) {
        double target = clock_ms;
        for (int i = 0; i < EX_TIMERS; ++i)
            if (deadlines[i].active && deadlines[i].due > target && deadlines[i].due <= clock_ms + 1)
                target = deadlines[i].due;
        if (target == clock_ms) break;
        test_run_until(target, false);
        test_advance(0);
    }
#endif
}

// Select the node before processing pending work. A renamed button
// remains selected, a replacement with the same testId does not.
[[maybe_unused]] static void test_press(int i) {
    if (!ex_visible(i) || ex_disabled(i)) return;
    if (ex_kind(i) != EX_BUTTON && ex_kind(i) != EX_TOGGLE && !ex_pressable(i)) return;
    test_run_until(clock_ms, true);
    ex_press(i);
    test_sync();
}
[[maybe_unused]] static void test_input(int i, const char *value) {
    if (!ex_visible(i) || ex_disabled(i)) return;
    test_run_until(clock_ms, true);
    ex_input(i, value);
    test_sync();
}
