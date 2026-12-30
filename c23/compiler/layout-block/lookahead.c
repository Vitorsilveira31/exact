// layout/block/src/lookahead.rs
#include "layout-block.h"

// lookahead.rs:41-44
struct any *lookahead_kept(struct any *held) {
    if (!held->at)
        *held = (struct any){BOX((struct inline_held){}), ANY_INLINE_HELD};
    return &((struct inline_held *)held->at)->lookahead;
}

// Whether the scan answers for `place`: the boxes it passed are met in their order, and the walk
// stops at the first one that is `place`.
static bool look_ahead_meets(struct look_ahead *scan, struct node_key_size_pair place) {
    bool passed = false;
    while (scan->met < scan->passed.count) {
        struct node_key_size_pair next = scan->passed.at[scan->met];
        scan->met += 1;
        passed = node_key_size_pair_equal(next, place);
        if (passed)
            break;
    }
    return passed;
}

// lookahead.rs:60-174
struct bool_option measured_block_frame_inline_follows(struct measured_block_frame *self,
                                                       const struct step_context *ctx) {
    struct node_key_size_pair_list walk = measured_block_frame_walk(self);
    struct node_key_size_pair *last = LAST(walk);
    struct node_key_size_pair asking = last ? *last : (struct node_key_size_pair){ctx->node, self->index};
    struct node_key parent = asking.first;
    size_t i = asking.second;
    bool contents =
        measured_block_frame_applies(self, (struct block_rule){.kind = BLOCK_RULE_INLINE_FOLLOWS_CONTENTS});
    bool inside =
        measured_block_frame_applies(self, (struct block_rule){.kind = BLOCK_RULE_INLINE_INSIDE_CONTENTS});
    bool boxless =
        measured_block_frame_applies(self, (struct block_rule){.kind = BLOCK_RULE_CONTENTS_MAKES_NO_PLACE});
    struct any keeps = TAKE(lookahead_kept(&self->held));
    struct look_ahead *scan = keeps.kind == ANY_LOOK_AHEAD ? (struct look_ahead *)keeps.at : nullptr;

    // A scan that has ended answers for the boxes it passed, met in their order; one that has not is
    // the asking child's own.
    struct node_key_size_pair here = {parent, i};
    bool answers =
        scan
        && (!scan->found.some
            || ((contents || node_key_equal(scan->parent, parent)) && look_ahead_meets(scan, here)));
    if (!answers) {
        struct look_ahead fresh = {
            .level = walk.count,
            .at = i + 1,
            .next_only = self->after_block
                         && measured_block_frame_applies(
                             self, (struct block_rule){.kind = BLOCK_RULE_LAST_PLACE_OPENS_ITS_RUN}),
            .parent = parent,
        };
        keeps = (struct any){BOX(fresh), ANY_LOOK_AHEAD};
    }
    scan = keeps.kind == ANY_LOOK_AHEAD ? (struct look_ahead *)keeps.at : nullptr;
    if (!scan)
        return (struct bool_option){};

    while (!scan->found.some) {
        struct node_key outer = scan->level == 0 ? ctx->node : walk.at[scan->level - 1].first;
        struct node_key_size_pair *top = LAST(scan->entered);
        struct node_key_size_pair entry = top ? *top : (struct node_key_size_pair){outer, scan->at};
        struct node_key node = entry.first;
        size_t at = entry.second;
        struct node_key_list kids = ctx->tree->children(ctx->tree->self, node);
        if (at >= kids.count) {
            if (POP(&scan->entered))
                continue;
            if (scan->level == 0 || !contents) {
                scan->found = (struct bool_option){true, false};
                break;
            }
            // Past the last child of the element the walk is in: what follows that element.
            scan->level -= 1;
            scan->at = scan->level == 0 ? self->index : walk.at[scan->level - 1].second;
            continue;
        }
        struct node_key c = kids.at[at];
        const struct style_box_style *s = ctx->tree->style(ctx->tree->self, c);
        bool none = s->display == STYLE_DISPLAY_NONE;
        bool wrapper = s->display == STYLE_DISPLAY_CONTENTS;
        bool place = !none && geometry_positioned(s) && !(wrapper && boxless);
        bool enters = false;
        if (!none && !place && wrapper && inside) {
            struct bool_option renders = text_scan_step(&scan->text_scan, ctx->tree, c);
            if (!renders.some)
                break;
            enters = !renders.value;
        }
        if (place && scan->next_only) {
            scan->found = (struct bool_option){true, false};
        } else if (!(none || place || enters)) {
            scan->found = (struct bool_option){true, geometry_is_inline(s) || wrapper};
        } else {
            if (place)
                PUSH(&scan->passed, ((struct node_key_size_pair){node, at}));
            struct node_key_size_pair *open = LAST(scan->entered);
            if (open)
                open->second += 1;
            else
                scan->at += 1;
            if (enters)
                PUSH(&scan->entered, ((struct node_key_size_pair){c, 0}));
            // One sibling a frame step.
            break;
        }
    }
    struct bool_option follows = scan->found;
    *lookahead_kept(&self->held) = keeps;
    return follows;
}
