// engine/core-plan/src/native_tables.rs
#include "core-plan.h"

// native_tables.rs:130-140
bool native_tables_appkit_settings_shortcut(struct slice keys) {
    EACH (token, slice_split_whitespace(keys)) {
        struct slice modifier = {}, key = {};
        if (!slice_split_once(*token, TEXT("+"), &modifier, &key))
            continue;
        bool comma = slice_is(key, ",") || slice_is_ignore_case(key, "comma");
        bool command = slice_is_ignore_case(modifier, "meta") || slice_is_ignore_case(modifier, "cmd")
                       || slice_is_ignore_case(modifier, "command");
        if (comma && command)
            return true;
    }
    return false;
}

// native_tables.rs:143-149
bool native_tables_appkit_window_name(struct slice target) {
    if (target.length == 0 || slice_starts(target, TEXT("_")))
        return false;
    struct slice digits = {};
    if (!slice_strip_prefix(target, TEXT("window-"), &digits) || digits.length == 0)
        return true;
    for (uint32_t i = 0; i < digits.length; i++)
        if (!is_ascii_digit((unsigned char)digits.at[i]))
            return true;
    return false;
}

// native_tables.rs:312-324
bool native_tables_node_has(const struct plan *plan, enum generated_node_type kind,
                            enum generated_prop_id prop) {
    EACH (n, plan->nodes) {
        if (n->node_type != kind)
            continue;
        EACH (b, sites_node_bindings(plan, n)) {
            if (!bindings_row_is_prop(*b, prop))
                continue;
            if (prop == GENERATED_PROP_ID_MARKUP) {
                struct slice_option text = native_tables_literal_string(plan, b->expr);
                if (text.some && slice_is(text.value, "none"))
                    continue;
            }
            if (prop == GENERATED_PROP_ID_MULTIPLE) {
                struct u8_list code = plan_read_code_at(plan, b->expr).first;
                if (code.count == 3 && code.at[0] == OPCODE_BOOL && code.at[1] == 0
                    && code.at[2] == OPCODE_RETURN)
                    continue;
            }
            return true;
        }
    }
    return false;
}
