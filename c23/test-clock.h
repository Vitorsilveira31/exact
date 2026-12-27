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
static void test_deadlines(void) {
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
static void test_deadlines(void) {}
#endif

#ifdef EX_TEST_SOUNDS
// Record commands only as the headless host receives them after commit.
// This models explicit cancellation, not audio playback or clip duration.
typedef struct {
    char src[CAP], group[CAP];
    double at;
    bool cancelled;
} TestSound;
static TestSound test_sounds[64];
static int test_sound_count;
static void test_sound_command(const char *kind,const char *args) {
    if (!equal(kind,"playSound") && !equal(kind,"stopSounds")) return;
    static char buffer[4096];
    static Json values[16];
    int length=0;
    while (args[length]) ++length;
    const Json *command=json_read_into(buffer,sizeof buffer,values,16,args,length);
    if (!command) { ++test_clock_failures; return; }
    const Json *group=json_member(command,"group");
    if (equal(kind,"stopSounds")) {
        for (int i=0; i<test_sound_count; ++i)
            if (!group || equal(test_sounds[i].group,json_text(group)))
                test_sounds[i].cancelled=true;
        return;
    }
    const char *src=json_text(json_member(command,"src"));
    int i=0;
    while (test_sound_files[i] && !equal(src,test_sound_files[i])) ++i;
    if (!test_sound_files[i]) return;
    if (test_sound_count==64) { ++test_clock_failures; return; }
    double at=json_num(json_member(command,"at"));
    TestSound *sound=&test_sounds[test_sound_count++];
    sound->cancelled=false;
    sound->at=at>clock_ms ? at : clock_ms;
    copy_text(sound->src,src);
    copy_text(sound->group,json_text(group));
}
static bool test_sound(const char *src,double at,bool cancelled) {
    for (int i=0; i<test_sound_count; ++i) {
        const TestSound *sound=&test_sounds[i];
        if (equal(sound->src,src) && (at<0 || sound->at==at) && (!cancelled || sound->cancelled))
            return true;
    }
    return false;
}
#endif

static void test_sync(void) {
    test_deadlines();
    // Simulate a host that consumes each committed batch before the next
    // action. Headless tests never invoke the external operations.
#ifdef EX_EFFECTS
    while (*ex_effect_kind()) {
#ifdef EX_TEST_SOUNDS
        test_sound_command(ex_effect_kind(),ex_effect_args());
#endif
        ex_effect_pop();
    }
#endif
}

#ifdef EX_ORACLE_MUTATIONS
static int commit(void);
static unsigned long long test_cursor;

// An answer's then runs before another queued request or timer due at
// this instant. Each group uses mutation declaration order.
static int test_due_send(void) {
    for (int i = 0; i < EX_ORACLE_MUTATIONS; ++i)
        if (model.sends[i].armed) return i;
    for (int i = 0; i < EX_ORACLE_MUTATIONS; ++i)
        if (model.sends[i].count && !model.sends[i].stalled) return i;
    return -1;
}
static int test_continue(int i) {
    bool armed = model.sends[i].armed;
    if (armed) {
        // A refused then consumes its turn without undoing the answer.
        model.sends[i].armed = false;
        pending = model;
        complete_action(i + 1);
    } else {
        pending = model;
        TestSend *s = &pending.sends[i];
        s->key = s->waiting[s->first];
        s->first = (s->first + 1) % TEST_QUEUE_LIMIT;
        --s->count;
        s->sending = true;
    }
    int ok = commit();
#ifdef EX_TEST_REFUSALS
    if (armed) property_ran(pending.property_action,ok,"then");
#endif
#ifdef EX_PROPERTY_CLOCK
    if (ok) observe_clock_commit();
#endif
    if (!ok && !armed) model.sends[i].stalled = true;
    test_sync();
    return ok;
}
#endif

[[maybe_unused]] static void test_clock_start(void) {
#ifdef EX_TEST_SOUNDS
    test_sound_count=0;
#endif
#ifdef EX_ORACLE_MUTATIONS
    test_cursor = 0;
#endif
#ifdef EX_TIMERS
    for (int i = 0; i < EX_TIMERS; ++i) deadlines[i].active = false;
    test_sync();
#endif
}

static void test_run_until(double target, bool held) {
    if (target < clock_ms || target > 9007199254740991.0) return;
#if defined(EX_TIMERS) || defined(EX_ORACLE_MUTATIONS)
    test_sync();
    for (unsigned fires = 0;; ++fires) {
#ifdef EX_ORACLE_MUTATIONS
        int mutation = test_due_send();
        if (mutation >= 0) {
            if (fires >= 4096) return;
            if (!test_continue(mutation) && !held) return;
            continue;
        }
#endif
#ifdef EX_TIMERS
        int next = -1;
        for (int i = 0; i < EX_TIMERS; ++i)
            if (deadlines[i].active && deadlines[i].due <= target &&
                (next < 0 || test_precedes(i, next))) next = i;
        if (next < 0) break;
        if (fires >= 4096) return;
        if (deadlines[next].due > clock_ms) clock_ms = deadlines[next].due;
        if (!test_tasks[next].once) test_schedule(next, false);
        int ok = ex_timer_fire(next);
#ifdef EX_PROPERTY_CLOCK
        if (ok) observe_clock_commit();
#endif
        test_sync();
        // A plain clock step yields after a change. A held input resumes
        // after all the work that was due when the input arrived.
        if (!held && (!ok || test_tasks[next].change)) return;
#else
        break;
#endif
    }
#else
    (void)held;
#endif
    clock_ms = target;
}

// Device tests land input continuations before their mutation clock.
// One millisecond per issued request, including a request issued by
// the preceding clock step, with the same 16 rounds as difftest.
static void test_mutation_clock(bool land) {
#ifdef EX_ORACLE_MUTATIONS
    if (land) test_land();
    for (int pass = 0; pass < 16; ++pass) {
        unsigned long long count = model.requests - test_cursor;
        if (!count) return;
        test_cursor = model.requests;
        test_run_until(clock_ms + (double)count, false);
    }
    if (test_cursor < model.requests) {
        fprintf(stderr, "mutations still issuing requests after 16 clock steps\n");
        ++test_clock_failures;
    }
#else
    (void)land;
#endif
}
// clock until checks the state after a single Land event in the synchronous
// differential runner. A timeout does not advance unrelated virtual timers.
[[maybe_unused]] static void test_land(void) {
#ifdef EX_ORACLE_MUTATIONS
    for (int n=0;n<4096;++n) {
        int i=test_due_send();
        if (i<0 || !test_continue(i)) break;
    }
#endif
}
[[maybe_unused]] static void test_advance(double delta) {
    test_run_until(clock_ms + delta, false);
    test_mutation_clock(false);
}
[[maybe_unused]] static void test_data_clock(void) {
    test_mutation_clock(true);
    bool outstanding = test_pending_providers();
    for (int i = 0; i < ex_request_count(); ++i)
        if (ex_request_token(i) > 0) outstanding = true;
    for (int i = 0; i < ex_service_count(); ++i)
        if (ex_service_token(i) > 0) outstanding = true;
#ifdef EX_MUTATIONS
    for (int i = 0; i < EX_MUTATIONS; ++i)
        if (model.replies[i].pending) outstanding = true;
#endif
    if (outstanding) {
        fprintf(stderr, "clock data has no response for a pending host request\n");
        ++test_clock_failures;
    }
}
[[maybe_unused]] static void test_settle(void) {
    test_run_until(clock_ms, false);
#ifdef EX_TIMERS
    // Settle only crosses the next millisecond, for at most 16 rounds.
    for (int pass = 0; pass < 16; ++pass) {
        double target = clock_ms;
        for (int i = 0; i < EX_TIMERS; ++i)
            if (deadlines[i].active && deadlines[i].due > target && deadlines[i].due <= clock_ms + 1)
                target = deadlines[i].due;
        if (target == clock_ms) break;
        test_run_until(target, false);
        test_run_until(clock_ms, false);
    }
#endif
    test_mutation_clock(false);
}

// Select the node before processing pending work. A renamed button
// remains selected, a replacement with the same testId does not.
static int dispatch_event(int, const char *, bool);
[[maybe_unused]] static void test_press(int i) {
    if (!ex_visible(i)) return;
    if (ex_kind(i) != EX_BUTTON && ex_kind(i) != EX_TOGGLE && !ex_pressable(i)) return;
    test_run_until(clock_ms, true);
    // The semantic runner can dispatch a disabled button directly.
    // Hosts still decline that interaction at the public ex_press API.
    int delivered = ex_kind(i) == EX_BUTTON && ex_disabled(i)
                      ? dispatch_event(i, "", false) : ex_press(i);
    test_sync();
    test_mutation_clock(delivered);
}
[[maybe_unused]] static void test_input(int i, const char *value) {
    if (!ex_visible(i) || ex_disabled(i)) return;
    test_run_until(clock_ms, true);
    int delivered = ex_input(i, value);
    test_sync();
    test_mutation_clock(delivered);
}
