// apple/src/../inset_readers.rs
#include "apple.h"


#if !EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC
// inset_readers.rs:20-25
bool inset_readers_grouped_section_top(struct slice value) {
    return slice_in(value, "-exact-grouped-section-top-first", "-exact-grouped-section-top");
}
#endif

// The test of `exact_kernel_style::style::sides::is_padding` (sides.rs:21-23). The C copy in the style
// crate is static and no header declares it, so the same test is kept here.
static bool inset_readers_is_padding(enum generated_style_id id) {
    return id == GENERATED_STYLE_ID_PADDING_TOP || id == GENERATED_STYLE_ID_PADDING_RIGHT
           || id == GENERATED_STYLE_ID_PADDING_BOTTOM || id == GENERATED_STYLE_ID_PADDING_LEFT
           || id == GENERATED_STYLE_ID_PADDING_INLINE_START || id == GENERATED_STYLE_ID_PADDING_INLINE_END;
}

// The state that the style closure of `inset_readers` updates.
struct inset_readers_scan {
    struct inset_readers *result;
    const struct plan *plan;
};

// The closure of `inset_readers.rs:57-73`: one style text, read through its binding id and code.
static bool inset_readers_scan_style(void *context, uint16_t id, struct plan_code code, struct slice text) {
    struct inset_readers_scan *scan = context;
    struct inset_readers *result = scan->result;
    bool region = env_reads_local_region(text);
    bool local = region || inset_readers_reads_local_safe_area(text)
                 || slice_contains(text, TEXT("--exact-keyboard-inset-bottom"));
    result->regions |= region;
    result->controller |=
        local
        || (result->routed
            && (inset_readers_grouped_section_top(text) || slice_is(text, "-exact-grouped-card-inset")));
    if (local || inset_readers_reads_window_safe_area(text)) {
        result->padding = true;
        struct generated_style_id_option style = generated_style_id_from_bit(id);
        if (style.some && inset_readers_is_padding(style.value)) {
            result->scroll_credit = true;
            result->dynamic_padding |= !native_tables_literal_string(scan->plan, code).some;
        }
    }
    return result->regions && result->dynamic_padding;
}

#if !EXACT_CORE_PRODUCT || EXACT_CORE_DYNAMIC
// inset_readers.rs:27-75
struct inset_readers inset_readers(const struct plan *plan) {
    struct geometry_insets geometry = geometry_insets(plan);
    struct inset_readers result = {
        .reserved = geometry.reserved,
        .controller = geometry.reserved || geometry.observations,
        .regions = geometry.regions,
        .keyboard = geometry_reads_resource(plan, TEXT("exactViewport"),
                                            LIST_OF(struct slice_list, TEXT("keyboardHeight"))),
    };
    bool transparent_scroll = false;
    EACH (node, plan->nodes) {
        bool clear = false;
        bool scroll = false;
        EACH (b, sites_node_bindings(plan, node)) {
            if (b->kind != BINDING_KIND_PROP)
                continue;
            result.routed |= bindings_row_is_prop(*b, GENERATED_PROP_ID_NAVIGATION_BACK);
            bool scrolls = false;
            EACH (key, SCROLL_PROPERTIES) {
                if (bindings_row_is_prop(*b, *key)) {
                    scrolls = true;
                    break;
                }
            }
            result.controller |= scrolls;
            result.scroll_credit |= bindings_row_is_prop(*b, GENERATED_PROP_ID_SCROLL_CONTENT_INSET);
            if (bindings_row_is_prop(*b, GENERATED_PROP_ID_NAVIGATION_BAR)) {
                struct slice_option text = bindings_row_direct_text(*b, plan);
                clear = !text.some || slice_is(text.value, "transparent");
            }
            scroll |= bindings_row_is_prop(*b, GENERATED_PROP_ID_NAVIGATION_SCROLL);
        }
        // A transparent bar clears only its own named scroller, even without CSS padding.
        transparent_scroll |= clear && scroll;
    }
    result.routed &= plan->router.some;
    result.scroll_credit |= result.routed && transparent_scroll;
    result.controller |= result.scroll_credit;
    struct inset_readers_scan scan = {&result, plan};
    inset_readers_style_reads(plan, inset_readers_scan_style, &scan);
    return result;
}

// inset_readers.rs:77-79
bool inset_readers_reads_local_safe_area(struct slice text) {
    return slice_contains(text, LOCAL_PREFIX);
}

// inset_readers.rs:81-89
bool inset_readers_reads_window_safe_area(struct slice text) {
    // `split` yields the text before the first `env(` too; `skip(1)` leaves it out.
    struct slice_list parts = slice_split(text, TEXT("env("));
    for (uint32_t i = 1; i < parts.count; i++) {
        struct slice name = slice_trim_start(parts.at[i]);
        if (slice_starts(name, TEXT("safe-area-inset-")))
            return true;
        EACH (region, REGION_ALL) {
            if (slice_starts(name, region_prefix(*region)))
                return true;
        }
    }
    return false;
}

// inset_readers.rs:91-106
bool inset_readers_style_reads(const struct plan *plan,
                                      bool (*reads)(void *context, uint16_t, struct plan_code, struct slice),
                                      void *context) {
    EACH (b, plan->bindings) {
        if (b->kind != BINDING_KIND_STYLE)
            continue;
        struct u8_list code = plan_code_at(plan, b->expr);
        EACH (r, bytecode_instructions_of(code)) {
            if (!r->ok)
                continue;
            struct bytecode_instruction *ins = &r->value;
            struct generated_operand_list operands = opcode_operands(ins->op);
            for (uint32_t k = 0; k < operands.count && k < 3; k++) {
                if (operands.at[k].kind == GENERATED_OPERAND_STR
                    && reads(context, b->id, b->expr,
                             plan_str(plan, (struct str_id){(uint32_t)ins->args.at[k]})))
                    return true;
            }
        }
    }
    return false;
}
#endif
