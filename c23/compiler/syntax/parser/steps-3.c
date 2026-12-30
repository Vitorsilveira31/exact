// contract/syntax/src/parser/steps.rs
#include "../syntax.h"

#define EXPECT_READS                                                                                         \
    TEXT("`expect` reads `screenshot`, `tree`, `text`, `name`, `drag`, `layout`, `state`, `sent`, "          \
         "`disabled`, `enabled`, `focused`, `refusal`, `sound`, `midi`, `wakelock`, `mediasession`, "        \
         "`perf`, `fetch`, `request`, `stored secret`, `no requests`, or `no failures`")

// Whether the line of a step has ended: a newline, a dedent or the end of the file.
static bool at_step_end(const struct parser *self) {
    enum token_kind_kind kind = parser_peek_kind(self)->kind;
    return kind == TOKEN_KIND_NEWLINE || kind == TOKEN_KIND_DEDENT || kind == TOKEN_KIND_EOF;
}

// steps.rs:549-1306
bool parser_step(struct parser *self, struct test_steps_step *out, struct syntax_error *error) {
    const struct token_kind *first = parser_peek_kind(self);
    if (first->kind != TOKEN_KIND_IDENT)
        return parser_err(
            self, TEXT("syntax-expected-step"),
            format("expected `tap`, `scroll`, `type`, `burst`, `pick`, `clock`, `fold`, `rotate`, "
                   "`keyboard`, `await`, `resize`, `reload`, `close`, `back`, `screenshot`, "
                   "`remember layout`, `remember screenshot`, `answer fetch`, `fail fetch`, "
                   "`fail call`, `pass fetch`, `defer send`, `release send`, `defer fetch`, "
                   "`release fetch`, `defer call`, `release call`, `emit`, `defer emit`, "
                   "`release emit`, `prefer`, `request`, `expect`, or a launch line (`size`, "
                   "`stored`, `epoch`, `time-zone`, `locale`, `seed`, `fresh`, `before data`, "
                   "`fail fetch`), found {}",
                   parser_describe(first)),
            error);
    struct slice word = first->ident;
    struct syntax_span span = parser_peek(self)->span;
    parser_next(self);

    struct test_steps_step step = {};
    if (slice_is(word, "tap") && parser_at_ident(self, TEXT("midi"))) {
        return parser_tap_midi(self, span, out, error);
    } else if (slice_is(word, "prefer") && parser_at_ident(self, TEXT("midi"))) {
        return parser_prefer_midi(self, span, out, error);
    } else if (slice_is(word, "prefer")) {
        // A module's permission is dotted (`permission.notifications`).
        struct slice_syntax_span_pair part = {};
        TRY(parser_ident(self, &part, error));
        struct slice name = part.first;
        while (parser_eat_punct(self, TEXT("."))) {
            TRY(parser_ident(self, &part, error));
            name = format("{}.{}", name, part.first);
        }
        struct lexer_token token = parser_next(self);
        if (token.kind.kind != TOKEN_KIND_IDENT && token.kind.kind != TOKEN_KIND_STR) {
            *error = (struct syntax_error){
                TEXT("syntax-expected-step"),
                TEXT("`prefer` takes a preference, `root-font-size` or a module's permission and its value, "
                     "as "
                     "`prefer prefers-color-scheme dark`, `prefer root-font-size \"24\"` or "
                     "`prefer permission.notifications granted`"),
                token.span};
            return false;
        }
        struct slice value = token.kind.kind == TOKEN_KIND_STR ? token.kind.str : token.kind.ident;
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_PREFER, .prefer = {name, value, span}};
    } else if (slice_is(word, "scroll")) {
        struct slice target = {};
        TRY(parser_str_lit(self, TEXT("a testId"), &target, error));
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_SCROLL, .scroll = {target, span}};
    } else if (slice_is(word, "tap")) {
        struct slice target = {};
        TRY(parser_str_lit(self, TEXT("a testId"), &target, error));
        if (slice_is(target, "@browser") && parser_at_ident(self, TEXT("dismissed"))) {
            parser_next(self);
            TRY(parser_newline(self, error));
            *out =
                (struct test_steps_step){.kind = TEST_STEPS_STEP_DISMISS_BROWSER, .dismiss_browser = {span}};
            return true;
        }
        if (parser_at_ident(self, TEXT("drag")))
            return parser_drag_step(self, target, span, out, error);
        if (parser_at_ident(self, TEXT("dragenter")) || parser_at_ident(self, TEXT("drop")))
            return parser_offer_step(self, target, span, out, error);

        struct tap_form form = {.kind = TAP_FORM_PRESS};
        const struct token_kind *kind = parser_peek_kind(self);
        if (kind->kind == TOKEN_KIND_IDENT
            && slice_in(kind->ident, "hover", "dblclick", "contextmenu", "into", "pinch", "wheel")) {
            struct slice w = kind->ident;
            parser_next(self);
            if (slice_is(w, "hover")) {
                form.kind = TAP_FORM_HOVER;
            } else if (slice_is(w, "dblclick")) {
                form.kind = TAP_FORM_DBLCLICK;
            } else if (slice_is(w, "contextmenu")) {
                form.kind = TAP_FORM_CONTEXTMENU;
            } else if (slice_is(w, "pinch")) {
                // `tap "id" pinch <scale> [at x y]` (stocks: the agent op, refused as a newline).
                double scale = 0;
                TRY(parser_step_number(self, TEXT("the pinch's scale, a number greater than 0"), &scale,
                                       error));
                if (!isfinite(scale) || scale <= 0.0)
                    return parser_err(self, TEXT("syntax-expected-step"),
                                      TEXT("`pinch` takes a scale greater than 0"), error);
                struct f64_f64_pair_option at = {};
                if (parser_at_ident(self, TEXT("at"))) {
                    parser_next(self);
                    struct f64_f64_pair point = {};
                    TRY(parser_step_number(self, TEXT("the pinch's x in the node's box"), &point.first,
                                           error));
                    TRY(parser_step_number(self, TEXT("the pinch's y in the node's box"), &point.second,
                                           error));
                    at = (struct f64_f64_pair_option){true, point};
                }
                form.kind = TAP_FORM_PINCH;
                form.pinch.scale = scale;
                form.pinch.at = at;
            } else if (slice_is(w, "wheel")) {
                // `tap "id" wheel <dx> <dy>`: the agent's wheel, so a Mac's scroll can be tested.
                double dx = 0, dy = 0;
                TRY(parser_step_number(self, TEXT("the wheel's dx, in points"), &dx, error));
                TRY(parser_step_number(self, TEXT("the wheel's dy, in points"), &dy, error));
                if (!isfinite(dx) || !isfinite(dy))
                    return parser_err(self, TEXT("syntax-expected-step"),
                                      TEXT("`wheel` takes two finite deltas"), error);
                form.kind = TAP_FORM_WHEEL;
                form.wheel.dx = dx;
                form.wheel.dy = dy;
            } else {
                form.kind = TAP_FORM_INTO;
                TRY(parser_str_lit(self, TEXT("the row's key"), &form.into, error));
            }
        } else if (parser_at_ident(self, TEXT("mediasession"))) {
            TRY(parser_tap_media_session(self, &form, error));
        } else if (parser_at_ident(self, TEXT("history"))) {
            parser_next(self);
            double delta = 0;
            TRY(parser_step_number(self, TEXT("the history delta, a nonzero integer"), &delta, error));
            if (delta == 0.0 || delta - trunc(delta) != 0.0 || !(delta >= INT32_MIN && delta <= INT32_MAX))
                return parser_err(self, TEXT("syntax-expected-step"),
                                  TEXT("`history` takes a nonzero 32-bit integer"), error);
            form.kind = TAP_FORM_HISTORY;
            form.history = (int32_t)delta;
        } else if (parser_at_ident(self, TEXT("at"))) {
            parser_next(self);
            form.kind = TAP_FORM_PRESS_AT;
            TRY(parser_step_number(self, TEXT("the tap's x in the target box"), &form.press_at.x, error));
            TRY(parser_step_number(self, TEXT("the tap's y in the target box"), &form.press_at.y, error));
        }

        struct slice modifiers = {};
        if (form.kind == TAP_FORM_PRESS && parser_at_ident(self, TEXT("modifiers"))) {
            parser_next(self);
            TRY(parser_str_lit(self, TEXT("the modifiers held, as \"Shift+Meta\""), &modifiers, error));
        }
        bool refusal = false;
        TRY(parser_expect_refusal_suffix(self, &refusal, error));
        if (refusal)
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_TAP_REFUSAL,
                                            .tap_refusal = {target, form, modifiers, span}};
        else
            step =
                (struct test_steps_step){.kind = TEST_STEPS_STEP_TAP, .tap = {target, form, modifiers, span}};
    } else if (slice_is(word, "type")) {
        struct slice target = {};
        TRY(parser_str_lit(self, TEXT("a testId"), &target, error));
        if (parser_at_ident(self, TEXT("key"))) {
            parser_next(self);
            struct slice key = {};
            TRY(parser_str_lit(self, TEXT("the key's name"), &key, error));
            // `down` / `up` / `for <ms>`: one of them, on the virtual clock.
            struct slice_option phase = {};
            struct f64_option duration = {};
            if (parser_at_ident(self, TEXT("down")) || parser_at_ident(self, TEXT("up"))) {
                phase = (struct slice_option){true, parser_at_ident(self, TEXT("down")) ? TEXT("down")
                                                                                        : TEXT("up")};
                parser_next(self);
            } else if (parser_at_ident(self, TEXT("for"))) {
                parser_next(self);
                double ms = 0;
                TRY(parser_step_number(self, TEXT("milliseconds the key stays down"), &ms, error));
                if (!isfinite(ms) || ms < 0.0)
                    return parser_err(self, TEXT("syntax-expected-step"),
                                      TEXT("`for` takes a nonnegative number of milliseconds"), error);
                duration = (struct f64_option){true, ms};
            }
            if ((phase.some && parser_at_ident(self, TEXT("for")))
                || (duration.some
                    && (parser_at_ident(self, TEXT("down")) || parser_at_ident(self, TEXT("up")))))
                return parser_err(self, TEXT("syntax-expected-step"),
                                  TEXT("`key` takes `down`, `up`, or `for <ms>`, not both"), error);
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_KEY,
                                            .key = {target, key, phase, duration, span}};
        } else if (parser_at_ident(self, TEXT("copy")) || parser_at_ident(self, TEXT("cut"))
                   || parser_at_ident(self, TEXT("paste"))) {
            struct slice edit = TEXT("paste");
            if (parser_at_ident(self, TEXT("copy")))
                edit = TEXT("copy");
            else if (parser_at_ident(self, TEXT("cut")))
                edit = TEXT("cut");
            parser_next(self);
            struct slice text = {};
            if (slice_is(edit, "paste"))
                TRY(parser_str_lit(self, TEXT("the pasted text"), &text, error));
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_CLIPBOARD,
                                            .clipboard = {target, edit, text, span}};
        } else {
            struct slice text = {};
            TRY(parser_str_lit(self, TEXT("the text"), &text, error));
            bool append = parser_at_ident(self, TEXT("append"));
            if (append)
                parser_next(self);
            bool refusal = false;
            TRY(parser_expect_refusal_suffix(self, &refusal, error));
            if (refusal)
                step = (struct test_steps_step){.kind = TEST_STEPS_STEP_TYPE_REFUSAL,
                                                .type_refusal = {target, text, append, span}};
            else
                step = (struct test_steps_step){.kind = TEST_STEPS_STEP_TYPE,
                                                .type = {target, text, append, span}};
        }
    } else if (slice_is(word, "pick")) {
        // `pick "id" "path"…` or `pick "id" cancel`.
        struct slice target = {};
        TRY(parser_str_lit(self, TEXT("the picker's node id, or its capability"), &target, error));
        struct slice_list paths = {};
        if (parser_at_ident(self, TEXT("cancel"))) {
            parser_next(self);
        } else {
            struct slice path = {};
            TRY(parser_str_lit(self, TEXT("a path to choose, or `cancel`"), &path, error));
            PUSH(&paths, path);
            while (parser_peek_kind(self)->kind == TOKEN_KIND_STR) {
                struct slice more = parser_peek_kind(self)->str;
                parser_next(self);
                PUSH(&paths, more);
            }
        }
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_PICK, .pick = {target, paths, span}};
    } else if (slice_is(word, "authorize")) {
        // `authorize` or `authorize cancel` (LLP 1146 D4).
        bool cancel = parser_at_ident(self, TEXT("cancel"));
        if (cancel)
            parser_next(self);
        enum token_kind_kind kind = parser_peek_kind(self)->kind;
        if (kind != TOKEN_KIND_NEWLINE && kind != TOKEN_KIND_EOF)
            return parser_err(
                self, TEXT("syntax-expected-step"),
                TEXT("`authorize` takes nothing or `cancel`: it completes the held sign-in against "
                     "the app's fixture server, or cancels it"),
                error);
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_AUTHORIZE, .authorize = {cancel, span}};
    } else if (slice_is(word, "clock")) {
        struct slice arg = {};
        const struct token_kind *kind = parser_peek_kind(self);
        if (kind->kind == TOKEN_KIND_IDENT
            && (slice_is(kind->ident, "settle") || slice_is(kind->ident, "data"))) {
            arg = kind->ident;
            parser_next(self);
        } else if (parser_at_ident(self, TEXT("held"))) {
            // `clock held [<resource>…] [<n>s|<n>ms]`: real time passes, the
            // clock frozen, until each held request (LLP 1016.000 D9), or
            // each named, has had a reply, within the bound (the driver's
            // `clock held`, 20 s unless given).
            parser_next(self);
            struct builder b = {};
            put(&b, TEXT("held"));
            while (parser_peek_kind(self)->kind == TOKEN_KIND_IDENT) {
                struct slice name = parser_peek_kind(self)->ident;
                parser_next(self);
                put(&b, TEXT(" "));
                put(&b, name);
            }
            const struct token_kind *bound = parser_peek_kind(self);
            if (bound->kind == TOKEN_KIND_UNIT
                && (slice_is(bound->unit.unit, "s") || slice_is(bound->unit.unit, "ms"))) {
                put_format(&b, " {}{}", bound->unit.value, bound->unit.unit);
                parser_next(self);
            } else if (bound->kind == TOKEN_KIND_NUMBER) {
                double n = bound->number;
                parser_next(self);
                const struct token_kind *unit = parser_peek_kind(self);
                if (unit->kind != TOKEN_KIND_IDENT
                    || !(slice_is(unit->ident, "s") || slice_is(unit->ident, "ms")))
                    return parser_err(self, TEXT("syntax-expected-step"),
                                      format("expected `s` or `ms` after `clock held`'s bound {}, found {}",
                                             n, parser_describe(unit)),
                                      error);
                parser_next(self);
                put_format(&b, " {}{}", n, unit->ident);
            }
            arg = built(&b);
        } else if (parser_at_ident(self, TEXT("until"))) {
            // `clock until state <path> == <literal> within <ms>`: the wall
            // clock passes, the clock frozen, until the state holds.
            parser_next(self);
            TRY(parser_clock_until(self, &arg, error));
        } else if (kind->kind == TOKEN_KIND_PUNCT && slice_is(kind->punct, "+")) {
            parser_next(self);
            const struct token_kind *number = parser_peek_kind(self);
            if (number->kind != TOKEN_KIND_NUMBER)
                return parser_err(
                    self, TEXT("syntax-expected-step"),
                    format("expected milliseconds after `+`, found {}", parser_describe(number)), error);
            double n = number->number;
            parser_next(self);
            // `clock +ms real`: that much real time passes with the clock (media, the network: LLP 1042 §3).
            if (parser_at_ident(self, TEXT("real"))) {
                parser_next(self);
                arg = format("+{} real", n);
            } else {
                arg = format("+{}", n);
            }
        } else if (kind->kind == TOKEN_KIND_NUMBER) {
            double n = kind->number;
            parser_next(self);
            arg = format("{}", n);
        } else {
            return parser_err(
                self, TEXT("syntax-expected-step"),
                format("`clock` takes `settle`, `data`, `held`, `until state`, `+ms`, `+ms real`, "
                       "or `ms`, found {}",
                       parser_describe(kind)),
                error);
        }
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_CLOCK, .clock = {arg, span}};
    } else if (slice_is(word, "size")) {
        // `size 1200x800`, as the driver's `--size` (the lexer reads
        // `1200` and then the word `x800`).
        struct f64_f64_pair viewport = {};
        TRY(parser_viewport(self, TEXT("size"), &viewport, error));
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_SIZE,
                                        .size = {viewport.first, viewport.second, span}};
    } else if (slice_is(word, "rotate")) {
        struct slice_syntax_span_pair orientation = {};
        TRY(parser_ident(self, &orientation, error));
        if (!slice_in(orientation.first, "portrait", "portraitUpsideDown", "landscapeLeft", "landscapeRight"))
            return parser_err(
                self, TEXT("syntax-expected-step"),
                TEXT("rotate takes portrait, portraitUpsideDown, landscapeLeft or landscapeRight"), error);
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_ROTATE, .rotate = {orientation.first, span}};
    } else if (slice_is(word, "fold")) {
        double degrees = 0;
        TRY(parser_step_number(self, TEXT("a fold angle from 0 through 180 degrees"), &degrees, error));
        if (!(degrees >= 0.0 && degrees <= 180.0))
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("fold takes a hinge angle from 0 through 180 degrees"), error);
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_FOLD, .fold = {degrees, span}};
    } else if (slice_is(word, "keyboard")) {
        struct syntax_span at = {};
        TRY(parser_expect_word(self, TEXT("height"), &at, error));
        struct f64_option points = {};
        if (parser_at_ident(self, TEXT("clear"))) {
            parser_next(self);
        } else {
            double height = 0;
            TRY(parser_step_number(self, TEXT("a keyboard height in points or `clear`"), &height, error));
            if (!(height >= 0.0 && height <= 3.4028234663852886e38)) // f32::MAX
                return parser_err(self, TEXT("syntax-expected-step"),
                                  TEXT("expected a finite, nonnegative keyboard height"), error);
            points = (struct f64_option){true, height};
        }
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_KEYBOARD_HEIGHT,
                                        .keyboard_height = {points, span}};
    } else if (slice_is(word, "await")) {
        TRY(parser_await_step(self, span, &step, error));
    } else if (slice_is(word, "resize")) {
        // `resize 800x600`: the window, mid-test (reader: repagination;
        // the driver's `resize`, a desktop window's or the browser's).
        struct f64_f64_pair viewport = {};
        TRY(parser_viewport(self, TEXT("resize"), &viewport, error));
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_RESIZE,
                                        .resize = {viewport.first, viewport.second, span}};
    } else if (slice_is(word, "stored") && parser_at_ident(self, TEXT("secret"))
               && parser_peek2(self)->kind == TOKEN_KIND_STR && self->pos + 2 < self->tokens.count
               && self->tokens.at[self->pos + 2].kind.kind == TOKEN_KIND_STR) {
        // A persisted setting named `secret` still takes one JSON value.
        parser_next(self);
        struct slice name = {};
        TRY(parser_str_lit(self, TEXT("the declared secret name"), &name, error));
        struct slice value = {};
        TRY(parser_str_lit(self, TEXT("a synthetic secret value"), &value, error));
        if (value.length > 64 * 1024)
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("use a synthetic secret of at most 64 KiB"), error);
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_STORED_SECRET,
                                        .stored_secret = {name, (struct secret_value){value}, span}};
    } else if (slice_is(word, "stored")) {
        // `stored draft "old note"`: a persisted root value at first launch.
        struct slice_syntax_span_pair pair = {};
        TRY(parser_ident(self, &pair, error));
        struct slice value = {};
        TRY(parser_json_value(self, true, &value, error));
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_STORED, .stored = {pair.first, value, span}};
    } else if (slice_is(word, "epoch")) {
        // `epoch "2026-09-21T12:00:00Z"`, `epoch 1790000000000` or
        // `epoch now` (the machine's clock, read once at launch, for a
        // test against a live backend): the driver's `--epoch`, which its
        // launch facts check again.
        struct slice value = {};
        const struct token_kind *kind = parser_peek_kind(self);
        if (kind->kind == TOKEN_KIND_NUMBER && kind->number - trunc(kind->number) == 0.0
            && kind->number >= 0.0) {
            value = format("{}", kind->number);
            parser_next(self);
        } else if (kind->kind == TOKEN_KIND_STR && steps_iso_date(kind->str)) {
            value = kind->str;
            parser_next(self);
        } else if (parser_at_ident(self, TEXT("now"))) {
            value = TEXT("now");
            parser_next(self);
        } else {
            return parser_err(
                self, TEXT("syntax-expected-step"),
                format("`epoch` takes an ISO date in quotes, as \"2026-09-21T12:00:00Z\", whole Unix "
                       "milliseconds, or `now` (the machine's clock at launch), found {}",
                       parser_describe(kind)),
                error);
        }
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EPOCH, .epoch = {value, span}};
    } else if (slice_is(word, "time-zone")) {
        struct slice zone = {};
        TRY(parser_launch_str(self, TEXT("time-zone"), TEXT("an IANA zone, as \"America/New_York\","), &zone,
                              error));
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_TIME_ZONE, .time_zone = {zone, span}};
    } else if (slice_is(word, "locale")) {
        struct slice tag = {};
        TRY(parser_launch_str(self, TEXT("locale"), TEXT("a BCP 47 tag, as \"fr-FR\","), &tag, error));
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_LOCALE, .locale = {tag, span}};
    } else if (slice_is(word, "at") || slice_is(word, "open")) {
        // @ref LLP 1153 D5 — `at "/item/7#moves"`: where the app opens.
        struct slice location = {};
        TRY(parser_launch_str(self, word, TEXT("a location, as \"/item/7#moves\","), &location, error));
        if (!slice_starts(location, TEXT("/")))
            return parser_err(
                self, TEXT("syntax-expected-step"),
                format("`{}` takes a path that starts with `/`, as \"/item/7#moves\", found {:?}", word,
                       location),
                error);
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_AT, .at = {location, span}};
    } else if (slice_is(word, "seed")) {
        double seed = 0;
        TRY(parser_step_number(self, TEXT("the seed, a whole number"), &seed, error));
        // Below 2^32, as every host draws it (LLP 1116.005 D5).
        if (seed - trunc(seed) != 0.0 || !(seed >= 0.0 && seed <= 4294967295.0))
            return parser_err(
                self, TEXT("syntax-expected-step"),
                TEXT("`seed` takes a whole number from 0 through 2^32 - 1 (4294967295), as every "
                     "host's launch seed is"),
                error);
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_SEED, .seed = {seed, span}};
    } else if (slice_is(word, "fresh")) {
        // @ref LLP 1086 D13 — `fresh ["seed.json"]`: the data service dev server emptied
        // (and seeded) before the test opens.
        struct slice_option seed = {};
        if (parser_peek_kind(self)->kind == TOKEN_KIND_STR) {
            struct slice path = {};
            TRY(parser_launch_str(self, TEXT("fresh"), TEXT("a seed file's path ([{\"table\", \"row\"}, …])"),
                                  &path, error));
            seed = (struct slice_option){true, path};
        }
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_FRESH, .fresh = {seed, span}};
    } else if (slice_is(word, "before")) {
        // `before data`: the first step does not wait for the app's data.
        if (!parser_at_ident(self, TEXT("data")))
            return parser_err(
                self, TEXT("syntax-expected-step"),
                TEXT("`before` takes `data`: `before data`, the test's first step before the app's "
                     "data lands"),
                error);
        parser_next(self);
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_BEFORE_DATA, .before_data = {span}};
    } else if (slice_is(word, "answer")
               && (parser_at_ident(self, TEXT("source")) || parser_at_ident(self, TEXT("call")))) {
        parser_next(self);
        struct slice source = {};
        TRY(parser_launch_str(self, TEXT("answer call"), TEXT("the declared source or module operation"),
                              &source, error));
        struct syntax_span at = {};
        TRY(parser_expect_word(self, TEXT("with"), &at, error));
        struct slice body = {};
        TRY(parser_json_value(self, false, &body, error));
        if (body.length > MAX_REPLY)
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("answer call takes at most 8 MiB of JSON"), error);
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_ANSWER_CALL,
                                        .answer_call = {source, body, span}};
    } else if (slice_is(word, "answer") && parser_at_ident(self, TEXT("events"))) {
        TRY(parser_answer_events(self, span, &step, error));
    } else if (slice_is(word, "answer")) {
        TRY(parser_answer_fetch(self, span, &step, error));
    } else if (slice_is(word, "defer") || slice_is(word, "release")) {
        TRY(parser_defer_step(self, word, span, &step, error));
    } else if (slice_is(word, "emit")) {
        TRY(parser_emit_step(self, false, span, &step, error));
    } else if (slice_is(word, "fail") || slice_is(word, "pass")) {
        TRY(parser_fault_step(self, word, span, &step, error));
    } else if (slice_is(word, "request")) {
        // @ref LLP 1116.006 D8 — `request POST "/items" {"title": "Bread"} as grace`.
        TRY(parser_request_step(self, span, &step, error));
    } else if (slice_is(word, "reload")) {
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_RELOAD, .reload = {span}};
    } else if (slice_is(word, "close")) {
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_CLOSE, .close = {span}};
    } else if (slice_is(word, "back")) {
        // @ref LLP 1116.006 D4 — the platform's Back from what is on top: it names no target.
        enum token_kind_kind kind = parser_peek_kind(self)->kind;
        if (kind != TOKEN_KIND_NEWLINE && kind != TOKEN_KIND_EOF)
            return parser_err(
                self, TEXT("syntax-expected-step"),
                TEXT("`back` takes nothing: it is the platform's Back from what is on top (a dialog, "
                     "a sheet, a pushed route); `tap` the app's own control to press it"),
                error);
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_BACK, .back = {span}};
    } else if (slice_is(word, "burst")) {
        return parser_burst(self, span, out, error);
    } else if (slice_is(word, "perf")) {
        return parser_perf_block(self, span, out, error);
    } else if (slice_is(word, "remember")) {
        if (parser_at_ident(self, TEXT("layout"))) {
            parser_next(self);
            TRY(parser_remember_layout(self, span, &step, error));
        } else if (parser_at_ident(self, TEXT("screenshot"))) {
            parser_next(self);
            TRY(parser_screenshot_region(self, span, false, &step, error));
        } else {
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("`remember` takes `layout` or `screenshot`"), error);
        }
    } else if (slice_is(word, "screenshot")) {
        struct slice path = {};
        TRY(parser_str_lit(self, TEXT("a file name"), &path, error));
        step = (struct test_steps_step){.kind = TEST_STEPS_STEP_SCREENSHOT, .screenshot = {path, span}};
    } else if (slice_is(word, "expect")) {
        // `state` is a keyword elsewhere; here it names the reply.
        const struct token_kind *kind = parser_peek_kind(self);
        if (kind->kind != TOKEN_KIND_IDENT)
            return parser_err(self, TEXT("syntax-expected-step"),
                              format("{}, found {}", EXPECT_READS, parser_describe(kind)), error);
        struct slice what = kind->ident;
        parser_next(self);
        if (slice_is(what, "screenshot")) {
            TRY(parser_screenshot_region(self, span, true, &step, error));
        } else if (slice_is(what, "drag")) {
            struct slice target = {};
            TRY(parser_str_lit(self, TEXT("a drag source testId"), &target, error));
            bool present = parser_at_ident(self, TEXT("has"));
            struct slice_option drag_kind = {};
            if (parser_at_ident(self, TEXT("none"))) {
                parser_next(self);
            } else if (present || parser_at_ident(self, TEXT("missing"))) {
                parser_next(self);
                struct slice representation = {};
                TRY(parser_str_lit(self, TEXT("a drag representation type"), &representation, error));
                drag_kind = (struct slice_option){true, representation};
            } else {
                return parser_err(self, TEXT("syntax-expected-step"),
                                  TEXT("use `has`, `missing` or `none` after the drag source"), error);
            }
            struct slice_option value = {};
            struct slice_option name = {};
            if (present && parser_eat_punct(self, TEXT("=="))) {
                struct slice offered = {};
                TRY(parser_str_lit(self, TEXT("the exact offered value"), &offered, error));
                value = (struct slice_option){true, offered};
            } else if (present && parser_at_ident(self, TEXT("name"))) {
                parser_next(self);
                struct slice file = {};
                TRY(parser_str_lit(self, TEXT("the exported file name"), &file, error));
                name = (struct slice_option){true, file};
            }
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_DRAG,
                                            .expect_drag = {target, drag_kind, present, value, name, span}};
        } else if (slice_is(what, "refusal")) {
            struct slice target = {};
            TRY(parser_str_lit(self, TEXT("a mutation name"), &target, error));
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_REFUSAL,
                                            .expect_refusal = {target, span}};
        } else if (slice_is(what, "tree")) {
            bool present = false;
            if (parser_at_ident(self, TEXT("has"))) {
                parser_next(self);
                present = true;
            } else if (parser_at_ident(self, TEXT("missing"))) {
                parser_next(self);
            } else {
                // `lacks`, `contains`, `not has`: the rewrite, not only the
                // forms.
                const struct token_kind *found_kind = parser_peek_kind(self);
                struct slice found = {};
                if (found_kind->kind == TOKEN_KIND_IDENT)
                    found = found_kind->ident;
                struct slice hint = {};
                if (slice_in(found, "lacks", "not", "absent", "excludes", "hasnt", "without"))
                    hint = TEXT("; for a node that is not there, write `expect tree missing \"<testId>\"`");
                else if (slice_in(found, "contains", "includes", "shows"))
                    hint = TEXT(
                        "; it matches a testId only: for a node's text, write `expect text \"<testId>\" == "
                        "\"the whole text\"`");
                struct slice extra = {};
                if (found.length)
                    extra = format(", not `{}`", found);
                return parser_err(
                    self, TEXT("syntax-expected-step"),
                    format("`expect tree` takes `has \"testId\"` or `missing \"testId\"`{}{}", extra, hint),
                    error);
            }
            struct slice target = {};
            TRY(parser_str_lit(self, TEXT("a testId"), &target, error));
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_TREE,
                                            .expect_tree = {target, present, span}};
        } else if (slice_in(what, "disabled", "enabled")) {
            // LLP 1116.010 D3: a control's `disabled`, asserted rather than tapped.
            struct slice target = {};
            TRY(parser_str_lit(self, TEXT("a testId"), &target, error));
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_DISABLED,
                                            .expect_disabled = {target, slice_is(what, "disabled"), span}};
        } else if (slice_is(what, "layout")) {
            TRY(parser_expect_layout(self, span, &step, error));
        } else if (slice_is(what, "focused")) {
            struct slice target = {};
            TRY(parser_str_lit(self, TEXT("a testId"), &target, error));
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_FOCUSED,
                                            .expect_focused = {target, span}};
        } else if (slice_is(what, "name")) {
            struct slice target = {};
            TRY(parser_str_lit(self, TEXT("a control's testId"), &target, error));
            struct syntax_span at = {};
            TRY(parser_expect_punct(self, TEXT("=="), &at, error));
            struct slice value = {};
            TRY(parser_str_lit(self, TEXT("the accessible name"), &value, error));
            if (slice_trim(target).length == 0 || slice_trim(value).length == 0)
                return parser_err(self, TEXT("syntax-expected-step"),
                                  TEXT("`expect name` requires a nonblank testId and accessible name"),
                                  error);
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_NAME,
                                            .expect_name = {target, value, span}};
        } else if (slice_is(what, "text")) {
            struct slice target = {};
            TRY(parser_str_lit(self, TEXT("a testId"), &target, error));
            const struct token_kind *after = parser_peek_kind(self);
            struct slice_option other = {};
            if (after->kind == TOKEN_KIND_IDENT
                && slice_in(after->ident, "contains", "includes", "has", "matches", "startsWith"))
                other = (struct slice_option){true, after->ident};
            else if (after->kind == TOKEN_KIND_PUNCT && !slice_is(after->punct, "=="))
                other = (struct slice_option){true, after->punct};
            if (other.some)
                return parser_err(
                    self, TEXT("syntax-expected-step"),
                    format("`expect text` compares the whole text with `==`, not `{}`: the node's text, "
                           "else its descendants' joined (a row's buttons' labels included). Give the "
                           "part you mean its own node and testId, and write `expect text \"<that "
                           "testId>\" == \"its whole text\"`",
                           other.value),
                    error);
            struct syntax_span at = {};
            TRY(parser_expect_punct(self, TEXT("=="), &at, error));
            struct slice value = {};
            TRY(parser_str_lit(self, TEXT("the text"), &value, error));
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_TEXT,
                                            .expect_text = {target, value, span}};
        } else if (slice_is(what, "wakelock")) {
            bool held = parser_at_ident(self, TEXT("held"));
            if (!held && !parser_at_ident(self, TEXT("released")))
                return parser_err(self, TEXT("syntax-expected-step"),
                                  TEXT("`expect wakelock` takes `held` or `released`"), error);
            parser_next(self);
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_WAKELOCK,
                                            .expect_wakelock = {held, span}};
        } else if (slice_is(what, "sound")) {
            TRY(parser_expect_sound(self, span, &step, error));
        } else if (slice_is(what, "midi")) {
            TRY(parser_expect_midi(self, span, &step, error));
        } else if (slice_is(what, "mediasession")) {
            TRY(parser_expect_media_session(self, span, &step, error));
        } else if (slice_is(what, "perf")) {
            TRY(parser_expect_perf(self, span, &step, error));
        } else if (slice_is(what, "stored")) {
            struct syntax_span at = {};
            TRY(parser_expect_word(self, TEXT("secret"), &at, error));
            struct slice name = {};
            TRY(parser_str_lit(self, TEXT("the declared secret name"), &name, error));
            TRY(parser_expect_word(self, TEXT("none"), &at, error));
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_STORED_SECRET,
                                            .expect_stored_secret = {name, span}};
        } else if (slice_is(what, "fetch")) {
            TRY(parser_expect_fetch(self, span, &step, error));
        } else if (slice_is(what, "request")) {
            struct slice method = {};
            TRY(parser_request_method(self, &method, error));
            struct slice url = {};
            TRY(parser_str_lit(self, TEXT("the full request URL"), &url, error));
            struct slice_option body = {};
            enum token_kind_kind after = parser_peek_kind(self)->kind;
            if (after != TOKEN_KIND_NEWLINE && after != TOKEN_KIND_DEDENT && after != TOKEN_KIND_EOF) {
                struct slice json = {};
                TRY(parser_json_value(self, true, &json, error));
                body = (struct slice_option){true, json};
            }
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_REQUEST,
                                            .expect_request = {method, url, body, span}};
        } else if (slice_is(what, "no") && parser_at_ident(self, TEXT("requests"))) {
            parser_next(self);
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_NO_REQUESTS,
                                            .expect_no_requests = {span}};
        } else if (slice_is(what, "no")) {
            struct syntax_span at = {};
            TRY(parser_expect_word(self, TEXT("failures"), &at, error));
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_NO_FAILURES,
                                            .expect_no_failures = {span}};
        } else if (slice_is(what, "sent")) {
            struct slice path = {};
            TRY(parser_state_path(self, &path, error));
            struct syntax_span at = {};
            if (!slice_contains(path, TEXT(".")))
                TRY(parser_expect_word(self, TEXT("times"), &at, error));
            TRY(parser_expect_punct(self, TEXT("=="), &at, error));
            struct expr value = {};
            TRY(parser_state_literal(self, &value, error));
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_SENT,
                                            .expect_sent = {path, value, span}};
        } else if (slice_is(what, "state")) {
            struct slice name = {};
            TRY(parser_state_path(self, &name, error));
            enum state_comparison comparison = STATE_COMPARISON_EQUAL;
            if (parser_eat_punct(self, TEXT("==")))
                comparison = STATE_COMPARISON_EQUAL;
            else if (parser_eat_punct(self, TEXT(">=")))
                comparison = STATE_COMPARISON_AT_LEAST;
            else if (parser_eat_punct(self, TEXT("<=")))
                comparison = STATE_COMPARISON_AT_MOST;
            else if (parser_at_ident(self, TEXT("in"))) {
                parser_next(self);
                comparison = STATE_COMPARISON_IN;
            } else
                return parser_err(self, TEXT("syntax-expected-step"),
                                  TEXT("`expect state` takes `==`, `>=`, `<=`, or `in`"), error);
            size_t start = self->pos;
            struct expr value = {};
            if (comparison == STATE_COMPARISON_AT_LEAST || comparison == STATE_COMPARISON_AT_MOST) {
                double bound = 0;
                TRY(parser_step_number(self, TEXT("a numeric bound"), &bound, error));
                value = (struct expr){EXPR_NUMBER, .number = {bound, span}};
            } else if (comparison == STATE_COMPARISON_IN) {
                struct expr_list values = {};
                struct expr item = {};
                TRY(parser_state_literal(self, &item, error));
                PUSH(&values, item);
                while (!at_step_end(self)) {
                    TRY(parser_state_literal(self, &item, error));
                    PUSH(&values, item);
                }
                value = (struct expr){EXPR_LIST, .list = {values, span}};
            } else if (comparison == STATE_COMPARISON_EQUAL && parser_at_ident(self, TEXT("state"))) {
                struct syntax_span at = parser_next(self).span;
                struct slice ref_name = {};
                TRY(parser_state_path(self, &ref_name, error));
                value = (struct expr){EXPR_IDENT, .ident = {ref_name, at}};
            } else {
                TRY(parser_state_literal(self, &value, error));
            }
            if (!at_step_end(self))
                return parser_err(self, TEXT("syntax-expected-step"),
                                  TEXT("compare with a literal or use `== state <path>`"), error);
            parser_record_expression(self, start, &value);
            step = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_STATE,
                                            .expect_state = {name, comparison, value, span}};
        } else {
            // A field expectation uses `expect state`, not `expect value`.
            struct slice hint = {};
            if (slice_is(what, "value") || slice_is(what, "checked"))
                hint = TEXT(
                    "; `expect text` reads a control's value too (a checkbox with a `checked` binding reads "
                    "`true` or `false`)");
            else if (slice_is(what, "focus"))
                hint = TEXT("; for the node that holds the focus, write `expect focused \"<testId>\"`");
            return parser_err(self, TEXT("syntax-expected-step"),
                              format("{}, not `{}`{}", EXPECT_READS, what, hint), error);
        }
    } else {
        *error = (struct syntax_error){
            TEXT("syntax-expected-step"),
            format(
                "expected `tap`, `scroll`, `type`, `burst`, `pick`, `clock`, `fold`, `rotate`, `keyboard`, "
                "`await`, `resize`, `reload`, `close`, `back`, `screenshot`, `remember layout`, "
                "`remember screenshot`, `defer send`, `release send`, `defer fetch`, `release fetch`, "
                "`defer call`, `release call`, `emit`, `defer emit`, `release emit`, `prefer`, `request`, "
                "`expect`, or a launch line (`size`, `stored`, `epoch`, `time-zone`, `locale`, `seed`, "
                "`fresh`, `before data`), found `{}`",
                word),
            span};
        return false;
    }
    TRY(parser_newline(self, error));
    *out = step;
    return true;
}
