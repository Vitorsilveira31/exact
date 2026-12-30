// kernel/schema/src/detents.rs
#include "schema.h"

// detents.rs:20-38
struct detent_option detent_parse(struct slice word) {
    if (slice_is(word, "medium"))
        return (struct detent_option){true, {.kind = DETENT_MEDIUM}};
    if (slice_is(word, "large"))
        return (struct detent_option){true, {.kind = DETENT_LARGE}};
    if (slice_is(word, "fit-content"))
        return (struct detent_option){true, {.kind = DETENT_FIT}};
    struct slice number = word;
    bool percent = slice_strip_suffix(word, TEXT("%"), &number);
    double value = 0;
    if (!slice_f64(number, &value) || !isfinite(value) || value <= 0.0)
        return (struct detent_option){};
    if (!percent)
        return (struct detent_option){true, {.kind = DETENT_POINTS, .points = value}};
    if (value > 100.0)
        return (struct detent_option){};
    return (struct detent_option){true, {.kind = DETENT_PERCENT, .percent = value}};
}

// detents.rs:40-48
struct height detent_height(struct detent self) {
    if (self.kind == DETENT_MEDIUM)
        return (struct height){.kind = HEIGHT_SCALED, .scaled = {DETENTS_UNIT_PERCENT, 50.0}};
    if (self.kind == DETENT_LARGE || (self.kind == DETENT_PERCENT && self.percent == 100.0))
        return (struct height){.kind = HEIGHT_MAXIMUM};
    if (self.kind == DETENT_FIT)
        return (struct height){.kind = HEIGHT_CONTENT};
    if (self.kind == DETENT_PERCENT)
        return (struct height){.kind = HEIGHT_SCALED, .scaled = {DETENTS_UNIT_PERCENT, self.percent}};
    return (struct height){.kind = HEIGHT_SCALED, .scaled = {DETENTS_UNIT_POINTS, self.points}};
}

// detents.rs:66-68
bool detents_detent_word(struct slice word) {
    return detent_parse(word).some;
}

// detents.rs:102-123
struct slice_option detents_detent_out_of_order(struct slice_list words) {
    bool last_set = false;
    enum detents_unit last_unit = DETENTS_UNIT_POINTS;
    double last_height = 0;
    bool large = false;
    EACH (word, words) {
        if (large)
            return (struct slice_option){true, *word};
        struct detent_option parsed = detent_parse(*word);
        if (!parsed.some)
            return (struct slice_option){};
        struct height height = detent_height(parsed.value);
        if (height.kind == HEIGHT_MAXIMUM) {
            large = true;
            continue;
        }
        if (height.kind == HEIGHT_CONTENT)
            continue;
        enum detents_unit unit = height.scaled.unit;
        double share = height.scaled.factor;
        if (last_set && (last_unit != unit || share <= last_height))
            return (struct slice_option){true, *word};
        last_set = true;
        last_unit = unit;
        last_height = share;
    }
    return (struct slice_option){};
}

// detents.rs:126-140
bool detents_validate(struct slice value, struct detents_error *error) {
    struct slice_list words = slice_split(value, TEXT(" "));
    RETAIN(word, &words, word->length > 0);
    EACH (word, words) {
        if (!detents_detent_word(*word)) {
            *error = (struct detents_error){.kind = DETENTS_ERROR_WORD, .word = *word};
            return false;
        }
    }
    if (slice_list_has(words, TEXT("fit-content"))) {
        bool alone = words.count == 1 && slice_is(words.at[0], "fit-content");
        bool with_large =
            words.count == 2 && slice_is(words.at[0], "fit-content") && slice_is(words.at[1], "large");
        if (!alone && !with_large) {
            *error = (struct detents_error){.kind = DETENTS_ERROR_FIT};
            return false;
        }
    }
    struct slice_option order = detents_detent_out_of_order(words);
    if (order.some) {
        *error = (struct detents_error){.kind = DETENTS_ERROR_ORDER, .order = order.value};
        return false;
    }
    return true;
}
