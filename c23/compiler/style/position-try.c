// kernel/style/src/position_try.rs
#include "style.h"

static const struct slice TACTICS_1[] = {TEXT("flip-block"), TEXT("flip-inline"), TEXT("flip-start")};
static const struct slice_list TACTICS = {(void *)TACTICS_1, 3, 0};

// position_try.rs:14-34
struct position_try_fallbacks_option position_try_fallbacks_parse(struct slice css) {
    if (slice_equal_ignore_case(slice_trim(css), TEXT("none")))
        return (struct position_try_fallbacks_option){true, {}};
    struct slice_list_list attempts = {};
    struct slice_list pieces = slice_split(css, TEXT(","));
    EACH (attempt, pieces) {
        struct slice_list flips = {};
        struct slice_list words = slice_split_ascii_whitespace(*attempt);
        EACH (word, words) {
            struct slice tactic = {};
            bool known = false;
            EACH (t, TACTICS)
                if (slice_equal_ignore_case(*word, *t)) {
                    tactic = *t;
                    known = true;
                    break;
                }
            if (!known)
                return (struct position_try_fallbacks_option){};
            if (slice_list_has(flips, tactic))
                return (struct position_try_fallbacks_option){};
            PUSH(&flips, tactic);
        }
        if (!flips.count)
            return (struct position_try_fallbacks_option){};
        PUSH(&attempts, flips);
    }
    return (struct position_try_fallbacks_option){true, {attempts}};
}

// position_try.rs:73-75
struct u8_x4 block_tactic_sides(struct block_tactic self) {
    return self.value;
}
