// contract/syntax/src/parser/screenshot.rs
#include "../syntax.h"

// screenshot.rs:4-29
bool parser_screenshot_region(struct parser *self, struct syntax_span span, bool compare,
                              struct test_steps_step *out, struct syntax_error *error) {
    struct slice target;
    TRY(parser_str_lit(self, TEXT("the screenshot target's testId"), &target, error));
    struct syntax_span word;
    TRY(parser_expect_word(self, TEXT("at"), &word, error));
    uint32_t x, y, width, height;
    TRY(parser_pixel(self, TEXT("left offset"), 0, UINT32_MAX, &x, error));
    TRY(parser_pixel(self, TEXT("top offset"), 0, UINT32_MAX, &y, error));
    TRY(parser_expect_word(self, TEXT("size"), &word, error));
    TRY(parser_pixel(self, TEXT("width"), 1, UINT32_MAX, &width, error));
    TRY(parser_pixel(self, TEXT("height"), 1, UINT32_MAX, &height, error));
    TRY(parser_expect_word(self, compare ? TEXT("matches") : TEXT("as"), &word, error));
    struct slice_syntax_span_pair ident;
    TRY(parser_ident(self, &ident, error));
    struct u8_option within = {};
    if (compare) {
        if (parser_at_ident(self, TEXT("within"))) {
            parser_next(self);
            uint32_t tolerance;
            TRY(parser_pixel(self, TEXT("tolerance"), 0, 255, &tolerance, error));
            within = (struct u8_option){true, (uint8_t)tolerance};
        } else {
            within = (struct u8_option){true, 0};
        }
    }
    *out = (struct test_steps_step){
        .kind = TEST_STEPS_STEP_SCREENSHOT_REGION,
        .screenshot_region =
            {
                .target = target,
                .rect = {.at = {x, y, width, height}},
                .name = ident.first,
                .within = within,
                .span = span,
            },
    };
    return true;
}

// screenshot.rs:31-42
bool parser_pixel(struct parser *self, struct slice label, uint32_t min, uint32_t max, uint32_t *out,
                  struct syntax_error *error) {
    const struct token_kind *kind = parser_peek_kind(self);
    if (kind->kind == TOKEN_KIND_NUMBER) {
        double n = kind->number;
        // `fract() == 0.0` in Rust: the fraction is `n - trunc(n)`, which is NaN for infinities.
        if (n - trunc(n) == 0.0 && n >= min && n <= max) {
            parser_next(self);
            *out = (uint32_t)n;
            return true;
        }
    }
    return parser_err(self, TEXT("syntax-expected-step"),
                      format("use a whole number from {} to {} for the screenshot {}", min, max, label),
                      error);
}

// The size and span of a screenshot that a step without `within` saved, for later steps to match.
struct saved_shot {
    struct slice name;
    uint32_t width, height;
    struct syntax_span span;
};
LIST(saved_shot_list, struct saved_shot);

static struct saved_shot *saved_shot_find(struct saved_shot_list *saved, struct slice name) {
    EACH (shot, *saved)
        if (slice_equal(shot->name, name))
            return shot;
    return nullptr;
}

// screenshot.rs:45-80
bool screenshot_check(struct test_steps_step_list steps, struct syntax_error *error) {
    struct saved_shot_list saved = {};
    EACH (step, steps) {
        if (step->kind != TEST_STEPS_STEP_SCREENSHOT_REGION)
            continue;
        struct slice name = step->screenshot_region.name;
        struct syntax_span span = step->screenshot_region.span;
        uint32_t width = step->screenshot_region.rect.at[2];
        uint32_t height = step->screenshot_region.rect.at[3];
        struct saved_shot *earlier = saved_shot_find(&saved, name);
        if (!step->screenshot_region.within.some) {
            if (earlier)
                return parser_duplicate(TEXT("screenshot"), name, span, earlier->span, error);
            PUSH(&saved, {name, width, height, span});
            continue;
        }
        if (earlier && earlier->width == width && earlier->height == height)
            continue;
        struct slice message =
            earlier ? format("match screenshot `{}` with `size {} {}`", name, earlier->width, earlier->height)
                    : format("use `remember screenshot … as {}` earlier in this test", name);
        *error = (struct syntax_error){TEXT("syntax-expected-step"), message, span};
        return false;
    }
    return true;
}
