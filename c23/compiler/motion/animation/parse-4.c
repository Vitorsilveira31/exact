// motion/src/animation/parse.rs
#include "../motion.h"

static bool parse_linked_animations(struct slice text,
                                    struct animations_parser (*pick)(const struct grammars *),
                                    struct animations *out, struct parse_error *error);
static bool parse_linked_keyframes(struct slice text,
                                   struct keyframes_parser (*pick)(const struct grammars *),
                                   struct keyframes *out, struct parse_error *error);

// parse.rs:53-65
// `text` by the grammar `pick` names, on the web once linked.
[[maybe_unused]]
static bool parse_linked_animations(struct slice text,
                                    struct animations_parser (*pick)(const struct grammars *),
                                    struct animations *out, struct parse_error *error) {
#if EXACT_WASM
    if (!PARSE_LINKED.some) {
        *error = (struct parse_error){
            .kind = PARSE_ERROR_BAD_SHAPE,
            .bad_shape = TEXT("CSS animations are not linked into this artifact (LLP 1047 D6)"),
        };
        return false;
    }
    return pick(PARSE_LINKED.value).call(text, out, error);
#else
    return pick(&GRAMMARS).call(text, out, error);
#endif
}

// parse.rs:53-65
// `text` by the grammar `pick` names, on the web once linked.
[[maybe_unused]]
static bool parse_linked_keyframes(struct slice text,
                                   struct keyframes_parser (*pick)(const struct grammars *),
                                   struct keyframes *out, struct parse_error *error) {
#if EXACT_WASM
    if (!PARSE_LINKED.some) {
        *error = (struct parse_error){
            .kind = PARSE_ERROR_BAD_SHAPE,
            .bad_shape = TEXT("CSS animations are not linked into this artifact (LLP 1047 D6)"),
        };
        return false;
    }
    return pick(PARSE_LINKED.value).call(text, out, error);
#else
    return pick(&GRAMMARS).call(text, out, error);
#endif
}
