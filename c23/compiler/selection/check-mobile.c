// cli/src/ops/check.rs, cli/src/ops/check_admit.rs and apple/popovers.rs
#include "check-mobile.h"
#include "manifest.h"
#include "../base/file.h"
#include "../driver/fixed-answers.h"
#include "../driver/ios-presenter.h"
#include "../driver/scrolling.h"
#include "../web/decorations.h"

static struct support_lower_option lookup(void *context, struct slice key) {
    const struct core_plan_links_admission_host_pair *target = context;
    return core_plan_links_target_lookup(target->first, target->second, key);
}

MAP(mobile_sites, struct slice, struct admission_site_set, slice_order);

static void collect_site(void *context, struct admission_site site, struct slice key) {
    admission_site_set_add(mobile_sites_entry(context, key, nullptr), site);
}

struct command_match {
    const struct plan *plan;
    struct slice name;
};

static bool matches_command(void *context, struct bytecode_instruction op, struct str_id id) {
    if (op.op != OPCODE_COMMAND)
        return false;
    const struct command_match *match = context;
    struct slice name = match->name;
    struct slice called = plan_str(match->plan, id);
    uint64_t arity = op.args.at[1];
    if (slice_is(name, "scrollBy.page"))
        return slice_is(called, "scrollBy") && arity == 2;
    if (slice_is(name, "requestFullscreen.window"))
        return slice_is(called, "requestFullscreen") && !arity;
    if (slice_is(name, "scrollIntoView.then"))
        return slice_starts(called, REVEAL_THEN);
    if (slice_is(name, "setSelectionRange.then"))
        return slice_starts(called, SELECTION_THEN);
    if (slice_is(name, "motion.then"))
        return slice_starts(called, MOTION_THEN);
    if (slice_is(name, "openURL.reply"))
        return slice_is(called, "openURL") && arity == 2;
    if (slice_is(name, "setSelectionRange.direction"))
        return slice_is(called, "setSelectionRange") && arity == 4;
    return slice_equal(name, called);
}

static void add_site(struct slice_syntax_span_pair_set *ranges, const struct source_map *map,
                     const struct plan *plan, struct admission_site site) {
    struct slice_syntax_span_pair_option source = source_map_admission_source(map, plan, site);
    if (source.some)
        slice_syntax_span_pair_set_add(ranges, source.value);
}

void check_mobile_locations(const struct source_map *map, const struct plan *plan,
                            const struct admission_site_set *sites, struct compile_error *issue) {
    if (!map || !map->sites || !map->sources)
        return;
    struct slice_syntax_span_pair_set ranges = {};
    struct slice name;
    if (sites) {
        EACH (site, *sites) {
            if (site->kind != ADMISSION_SITE_BINDING) {
                add_site(&ranges, map, plan, *site);
                continue;
            }
            // A shared binding may have several declarations in the authored files.
            for (uint32_t i = 0; i < plan->nodes.count; ++i) {
                const struct nodes_row *node = &plan->nodes.at[i];
                if (site->binding - node->bindings.start < node->bindings.len)
                    add_site(&ranges, map, plan, (struct admission_site){.kind = ADMISSION_SITE_NODE_BINDING,
                                                                         .node_binding = {i, site->binding}});
            }
        }
    } else if (slice_strip_prefix(issue->id, TEXT("command."), &name)) {
        struct command_match match = {plan, name};
        struct u32_list actions = {};
        for (uint32_t i = 0; i < plan->actions.count; i++)
            PUSH(&actions, i);
        ranges = source_map_call_sites(map, plan, actions, matches_command, &match);
    } else if (slice_strip_prefix(issue->id, TEXT("handlers.event."), &name)) {
        for (uint32_t i = 0; i < plan->nodes.count; i++)
            EACH (id, handlers_range_iter(plan->nodes.at[i].handlers))
                if (slice_equal_ignore_case(event_kind_name(plan_handler(plan, *id)->event), name))
                    add_site(&ranges, map, plan,
                             (struct admission_site){.kind = ADMISSION_SITE_HANDLER, .handler = {i, *id}});
    }
    EACH (range, ranges) {
        struct slice_option file = {true, range->first};
        if (!issue->file.some) {
            issue->file = file;
            issue->span = range->second;
        } else {
            struct slice note = issue->id.length ? format("Another authored use of `{}`.", issue->id)
                                                 : TEXT("Here too.");
            PUSH(&issue->related, {.file = file, .span = range->second, .note = note});
        }
    }
}

struct slice check_mobile_hint(struct slice key) {
    struct slice name;
    if (slice_is(key, "host.ios.unpresented-popover"))
        return TEXT("Open a panel with a button or showPopover. Give the panel and any named source unique "
                    "constant ids outside loops and conditions. Open a menu from the buttons and routed links "
                    "of its page. Give it an id that nothing else on the page has, and mount it once, wherever "
                    "they are mounted. A menu holds buttons, separators and role=\"group\" sections of them. Each "
                    "button hides the menu and has a press action, or opens a dialog with commandfor and "
                    "command=\"show-modal\". In a loop, put the button and its menu in one box per row and build "
                    "the menu id from fixed text and the row, such as `menu-${id}`. In nested loops, add the "
                    "item or index of every loop to the id, such as `menu-${group}-${id}`.");
    if (slice_strip_prefix(key, TEXT("video."), &name))
        return format("Remove `{}` from the video.{}", name,
                      slice_is(name, "poster") ? TEXT(" Lay an `image` over it, and hide the image when `play` arrives.")
                                               : TEXT(""));
    if (slice_is(key, "node.Audio"))
        return TEXT("Omit audio from this entry. Use audio on the web, on Android or in a standalone iOS app. "
                    "On Android, omit `currentTime`.");
    if (slice_is(key, "handlers.player-target"))
        return TEXT("Put this handler on a `video` or an `audio`.");
    if (slice_in(key, "command.requestPictureInPicture", "command.exitPictureInPicture",
                 "handlers.event.enterpictureinpicture", "handlers.event.leavepictureinpicture",
                 "handlers.event.pictureinpictureerror"))
        return TEXT("Keep the video inline on this host. Remove the picture-in-picture commands and listeners.");
    if (slice_is(key, "prop.audiovisualBackgroundPlaybackPolicy"))
        return TEXT("Remove audiovisualBackgroundPlaybackPolicy from this entry. Background video playback "
                    "requires the web or a standalone iOS or Android app.");
    return (struct slice){};
}

bool check_engine_host(const struct plan *plan, const struct source_map *map, struct slice host,
                       struct slice *error, struct compile_error_list *errors) {
    struct core_plan_links_admission_host_pair target = scrolling_target_links(host, plan);
    struct code_scan scan = {};
    struct vm_admission admission = {};
    struct mobile_sites sites = {};
    TRY(admission_support_inspect_selected((struct plan_view){.plan = plan}, lookup, &target, target.second,
                                          &scan, target.first, collect_site, &sites, &admission, error));
    EACH (row, admission.missing) {
        struct compile_error issue = {.pass = TEXT("admission"), .id = row->key};
        struct slice uses = format("{} occurrence{}", row->value, row->value == 1 ? TEXT("") : TEXT("s"));
        struct slice hint = check_mobile_hint(row->key);
        if (slice_starts(row->key, TEXT("video."))) {
            issue.message = format("The `{}` player cannot apply this setting ({}). {}", host, uses, hint);
        } else {
            issue.message = format("{} host does not admit `{}` ({})", host, row->key, uses);
            if (hint.length)
                issue.message = format("{}; fix: {}", issue.message, hint);
        }
        check_mobile_locations(map, plan, mobile_sites_get(sites, row->key), &issue);
        PUSH(errors, issue);
    }
    return true;
}

static struct bindings_row_option last_prop(const struct plan *plan, const struct nodes_row *node,
                                             enum generated_prop_id prop) {
    for (uint32_t i = node->bindings.len; i > 0; i--) {
        struct bindings_row binding = plan_binding(plan, node->bindings.start + i - 1);
        if (bindings_row_is_prop(binding, prop))
            return (struct bindings_row_option){true, binding};
    }
    return (struct bindings_row_option){};
}

static bool has_prop(const struct plan *plan, const struct nodes_row *node, enum generated_prop_id prop) {
    return last_prop(plan, node, prop).some;
}

struct closed_word {
    struct slice_option first;
    bool differs;
};

static void observe_word(void *context, struct slice word) {
    struct closed_word *words = context;
    if (!words->first.some)
        words->first = (struct slice_option){true, word};
    else if (!slice_equal(words->first.value, word))
        words->differs = true;
}

static struct slice_option constant(const struct plan *plan, struct bindings_row_option binding) {
    struct closed_word words = {};
    if (binding.some && code_closed_string_words(plan, binding.value, observe_word, &words) && !words.differs)
        return words.first;
    return (struct slice_option){};
}

struct word_test {
    bool (*matches)(struct slice);
    bool seen, refused;
};

static void test_word(void *context, struct slice word) {
    struct word_test *test = context;
    test->seen = true;
    test->refused |= !test->matches(word);
}

static bool all_words(const struct plan *plan, struct bindings_row_option binding, bool (*matches)(struct slice)) {
    struct word_test test = {.matches = matches};
    return binding.some && code_closed_string_words(plan, binding.value, test_word, &test)
           && test.seen && !test.refused;
}

struct target_scope {
    uint32_t root;
    struct u32_list arms;
};

static struct target_scope node_scope(const struct plan *plan, uint32_t id) {
    struct target_scope scope = {.root = id};
    struct u32_option parent = {true, id}, arm = {};
    for (size_t i = 0; i <= (size_t)plan->nodes.count + plan->arms.count; i++) {
        if (parent.some) {
            scope.root = parent.value;
            const struct nodes_row *node = &plan->nodes.at[parent.value];
            parent = node->parent;
            arm = node->arm;
        } else if (arm.some) {
            PUSH(&scope.arms, arm.value);
            const struct regions_row *region = plan_region(plan, plan_arm(plan, arm.value)->region);
            parent = region->parent;
            arm = region->arm;
        } else {
            return scope;
        }
    }
    return (struct target_scope){.root = UINT32_MAX};
}

// A dynamic id can shadow a literal target. A zero-length piece represents
// a wildcard. Unsupported control flow leaves the whole id unconstrained.
static bool pattern_arity(const struct bytecode_instruction *ins, size_t *arity) {
    switch (ins->op) {
    case OPCODE_NUMBER:
    case OPCODE_BOOL:
    case OPCODE_UNIT:
    case OPCODE_NONE:
    case OPCODE_LOAD_SLOT:
    case OPCODE_LOAD_DERIVE:
    case OPCODE_LOAD_RESOURCE:
    case OPCODE_LOAD_PARAM:
    case OPCODE_LOAD_ITEM:
    case OPCODE_LOAD_INDEX:
    case OPCODE_LOAD_BOUND:
        *arity = 0;
        return true;
    case OPCODE_FIELD:
    case OPCODE_NEG:
    case OPCODE_NOT:
    case OPCODE_SOME:
        *arity = 1;
        return true;
    case OPCODE_ADD:
    case OPCODE_SUB:
    case OPCODE_MUL:
    case OPCODE_DIV:
    case OPCODE_REM:
    case OPCODE_EQ:
    case OPCODE_NE:
    case OPCODE_LT:
    case OPCODE_LE:
    case OPCODE_GT:
    case OPCODE_GE:
        *arity = 2;
        return true;
    case OPCODE_CALL: {
        if (ins->args.at[0] > UINT8_MAX)
            return false;
        struct stdlib_option fn = stdlib_from_wire(ins->args.at[0]);
        if (!fn.some)
            return false;
        *arity = stdlib_arity(fn.value);
        return true;
    }
    default:
        return false;
    }
}

static bool id_pattern(const struct plan *plan, struct bindings_row binding, struct slice_list *out) {
    size_t bytes = 4096, pieces = 64;
    struct slice_list_list stack = {}, locals = {};
    struct bytecode_instruction_bytecode_decode_error_result_list code =
        bytecode_instructions_of(plan_read_code_at(plan, binding.expr).first);
    EACH (step, code) {
        if (!step->ok)
            return false;
        const struct bytecode_instruction *ins = &step->value;
        switch (ins->op) {
        case OPCODE_STR: {
            struct slice word = plan_str(plan, (struct str_id){(uint32_t)ins->args.at[0]});
            struct slice_list pattern = {};
            if (word.length) {
                if (!pieces || word.length > bytes)
                    return false;
                bytes -= word.length;
                pieces--;
                PUSH(&pattern, word);
            }
            PUSH(&stack, pattern);
            break;
        }
        case OPCODE_CONCAT: {
            if (stack.count < 2)
                return false;
            struct slice_list right = stack.at[--stack.count];
            struct slice_list *left = &stack.at[stack.count - 1];
            if (right.count > pieces)
                return false;
            pieces -= right.count;
            EACH (part, right) {
                if (!left->count || (left->at[left->count - 1].length == 0) != (part->length == 0)) {
                    PUSH(left, *part);
                } else if (part->length) {
                    struct slice *last = &left->at[left->count - 1];
                    if (last->length + part->length > bytes)
                        return false;
                    bytes -= last->length + part->length;
                    *last = format("{}{}", *last, *part);
                }
            }
            break;
        }
        case OPCODE_BIND_LOCAL:
            if (!stack.count)
                return false;
            PUSH(&locals, stack.at[--stack.count]);
            break;
        case OPCODE_LOAD_LOCAL: {
            if (ins->args.at[0] >= locals.count)
                return false;
            struct slice_list pattern = locals.at[ins->args.at[0]];
            if (pattern.count > pieces)
                return false;
            pieces -= pattern.count;
            EACH (part, pattern) {
                if (part->length > bytes)
                    return false;
                bytes -= part->length;
            }
            PUSH(&stack, slice_list_clone(pattern));
            break;
        }
        case OPCODE_DROP_LOCAL:
            if (!locals.count)
                return false;
            locals.count--;
            break;
        case OPCODE_POP:
            if (!stack.count)
                return false;
            stack.count--;
            break;
        case OPCODE_RETURN:
            if (stack.count != 1 || step != &code.at[code.count - 1])
                return false;
            *out = stack.at[0];
            return true;
        default: {
            size_t arity;
            if (!pieces || !pattern_arity(ins, &arity) || arity > stack.count)
                return false;
            stack.count -= arity;
            pieces--;
            struct slice_list any = {};
            PUSH(&any, (struct slice){});
            PUSH(&stack, any);
            break;
        }
        }
    }
    return false;
}

static bool pattern_may_match(struct slice_list pattern, struct slice name) {
    size_t start = 0, end = pattern.count;
    if (start < end && pattern.at[start].length && !slice_strip_prefix(name, pattern.at[start++], &name))
        return false;
    if (start < end && pattern.at[end - 1].length && !slice_strip_suffix(name, pattern.at[--end], &name))
        return false;
    if (start == end)
        return !name.length;
    for (size_t i = start; i < end; i++)
        if (pattern.at[i].length && !slice_split_once(name, pattern.at[i], nullptr, &name))
            return false;
    return true;
}

struct panel_names {
    struct slice_u32_map names;
    struct slice_list_list patterns;
    uint32_t site;
    bool unknown;
};

static void record_name(void *context, struct slice id) {
    struct panel_names *names = context;
    const uint32_t *previous = slice_u32_map_get(names->names, id);
    uint32_t site = previous && *previous != names->site ? UINT32_MAX : names->site;
    slice_u32_map_put(&names->names, id, site);
}

static uint32_t unique_name(const struct panel_names *names, struct slice name) {
    const uint32_t *site = slice_u32_map_get(names->names, name);
    if (!site || *site == UINT32_MAX || names->unknown)
        return UINT32_MAX;
    EACH (pattern, names->patterns)
        if (pattern_may_match(*pattern, name))
            return UINT32_MAX;
    return *site;
}

struct panel_index {
    struct panel_names names;
    struct u32_u32_map owners;
    struct u32_set menus, accepted;
};

static struct panel_index panel_index(const struct plan *plan) {
    struct panel_index index = {};
    for (uint32_t id = 0; id < plan->nodes.count; id++) {
        const struct nodes_row *node = &plan->nodes.at[id];
        struct bindings_row_option name = last_prop(plan, node, GENERATED_PROP_ID_ID);
        if (!name.some)
            continue;
        index.names.site = id;
        bool closed = code_closed_string_words(plan, name.value, record_name, &index.names);
        if (!closed) {
            struct slice_list pattern;
            if (id_pattern(plan, name.value, &pattern))
                PUSH(&index.names.patterns, pattern);
            else
                index.names.unknown = true;
        }
        struct bindings_row_option popover = last_prop(plan, node, GENERATED_PROP_ID_POPOVER);
        if (!popover.some)
            continue;
        struct bindings_row_option role = last_prop(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
        struct slice_option word = constant(plan, role);
        if (word.some && slice_is(word.value, "menu") && node->node_type == GENERATED_NODE_TYPE_VIEW) {
            struct slice_option mode = constant(plan, popover);
            if (mode.some && slice_is(mode.value, "auto"))
                u32_set_add(&index.menus, id);
            continue;
        }
        if (!closed || !all_words(plan, popover, native_tables_uikit_panel_mode)
            || (role.some && !all_words(plan, role, native_tables_uikit_panel_role))
            || has_prop(plan, node, GENERATED_PROP_ID_POPOVERTARGET))
            continue;
        struct slice_option target = constant(plan, name);
        struct target_scope owner = node_scope(plan, id);
        if (target.some && target.value.length && !owner.arms.count && owner.root != UINT32_MAX)
            u32_u32_map_put(&index.owners, id, owner.root);
    }
    return index;
}

static bool panel_calls(const struct plan *plan, struct panel_index *index, struct panel_command_list commands) {
    EACH (command, commands) {
        uint32_t panel = unique_name(&index->names, command->target);
        const uint32_t *owner = u32_u32_map_get(index->owners, panel);
        if (!owner)
            return false;
        if (command->source.some) {
            uint32_t source = unique_name(&index->names, command->source.value);
            if (source == UINT32_MAX || source == panel)
                return false;
            struct target_scope scope = node_scope(plan, source);
            struct bindings_row_option name = last_prop(plan, &plan->nodes.at[source], GENERATED_PROP_ID_ID);
            struct slice_option word = constant(plan, name);
            if (scope.root != *owner || scope.arms.count || !word.some || !word.value.length
                || !slice_equal(word.value, command->source.value))
                return false;
        }
        if (command->opens)
            u32_set_add(&index->accepted, panel);
    }
    return true;
}

static bool button(const struct plan *plan, const struct nodes_row *node) {
    if (node->node_type != GENERATED_NODE_TYPE_CONTROL)
        return false;
    struct slice_option type = constant(plan, last_prop(plan, node, GENERATED_PROP_ID_TYPE));
    return type.some && slice_is(type.value, "button");
}

static bool open_command(struct slice command) {
    return !slice_equal_ignore_case(command, TEXT("hide-popover"));
}

static bool target_action(struct slice action) {
    return slice_in(action, "hide", "show", "toggle");
}

static bool open_action(struct slice action) {
    return !slice_is(action, "hide");
}

static void panel_buttons(const struct plan *plan, struct panel_index *index) {
    struct u32_u32_map controls = {};
    for (uint32_t id = 0; id < plan->nodes.count; id++) {
        const struct nodes_row *node = &plan->nodes.at[id];
        struct bindings_row_option command = last_prop(plan, node, GENERATED_PROP_ID_COMMAND);
        struct bindings_row_option target = last_prop(plan, node, GENERATED_PROP_ID_POPOVERTARGET);
        if ((!command.some && !target.some) || has_prop(plan, node, GENERATED_PROP_ID_CONTEXT_POPOVER)
            || has_prop(plan, node, GENERATED_PROP_ID_POPOVER) || has_prop(plan, node, GENERATED_PROP_ID_HREF))
            continue;
        struct bindings_row_option action = last_prop(plan, node, GENERATED_PROP_ID_POPOVERTARGETACTION);
        bool opens;
        if (command.some) {
            if ((!button(plan, node) && node->node_type != GENERATED_NODE_TYPE_PRESSABLE)
                || action.some || target.some || !all_words(plan, command, native_tables_is_popover_command))
                continue;
            target = last_prop(plan, node, GENERATED_PROP_ID_COMMANDFOR);
            opens = all_words(plan, command, open_command);
        } else {
            if (!button(plan, node) || has_prop(plan, node, GENERATED_PROP_ID_COMMANDFOR)
                || (action.some && !all_words(plan, action, target_action)))
                continue;
            opens = !action.some || all_words(plan, action, open_action);
        }
        struct slice_option name = constant(plan, target);
        if (!name.some || !name.value.length)
            continue;
        uint32_t panel = unique_name(&index->names, name.value);
        const uint32_t *owner = u32_u32_map_get(index->owners, panel);
        if (!owner || node_scope(plan, id).root != *owner)
            continue;
        if (opens)
            u32_set_add(&index->accepted, panel);
        u32_u32_map_put(&controls, id, panel);
    }
    EACH (control, controls)
        if (u32_set_has(index->accepted, control->value))
            u32_set_add(&index->accepted, control->key);
}

static bool context_opener(const struct plan *plan, const struct nodes_row *node) {
    struct slice_option role = constant(plan, last_prop(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE));
    bool face = node->node_type == GENERATED_NODE_TYPE_PRESSABLE;
    bool context = sites_handles(plan, node, EVENT_KIND_CONTEXTMENU);
    if (has_prop(plan, node, GENERATED_PROP_ID_POPOVERTARGET) || has_prop(plan, node, GENERATED_PROP_ID_POPOVER))
        return false;
    if (has_prop(plan, node, GENERATED_PROP_ID_HREF))
        return face && context && role.some && slice_is(role.value, "link");
    if (context || !sites_handles(plan, node, EVENT_KIND_PRESS) || has_prop(plan, node, GENERATED_PROP_ID_COMMAND)
        || has_prop(plan, node, GENERATED_PROP_ID_COMMANDFOR))
        return false;
    if (face)
        return role.some && slice_is(role.value, "button");
    return button(plan, node);
}

static bool non_popover_command(struct slice command) {
    return !native_tables_is_popover_command(command);
}

struct arm_owner {
    struct u32_option def, slot;
};

static struct arm_owner unique_owner(const struct plan *plan, uint32_t arm) {
    struct arm_owner owner = {};
    EACH (frame, plan->component_use_frames) {
        if (!frame->slot_arm.some || frame->slot_arm.value != arm)
            continue;
        if (owner.slot.some)
            return (struct arm_owner){};
        owner.slot = (struct u32_option){true, frame->use_id};
    }
    for (uint32_t i = 0; i < plan->component_defs.count; i++) {
        if (plan->component_defs.at[i].arm != arm)
            continue;
        if (owner.slot.some || owner.def.some)
            return (struct arm_owner){};
        owner.def = (struct u32_option){true, i};
    }
    return owner;
}

static bool single_outlet(const struct plan *plan, struct bool_list components, uint32_t def) {
    uint32_t body = plan_component_def(plan, def)->arm;
    struct arm_owner owner = unique_owner(plan, body);
    if (!owner.def.some || owner.def.value != def)
        return false;
    const struct component_slots_row *outlet = nullptr;
    EACH (slot, plan->component_slots) {
        if (slot->def != def)
            continue;
        if (outlet)
            return false;
        outlet = slot;
    }
    if (!outlet)
        return false;
    struct u32_option parent = outlet->parent, arm = outlet->arm;
    for (size_t i = 0; i <= (size_t)plan->nodes.count + plan->arms.count; i++) {
        if (parent.some) {
            const struct nodes_row *row = &plan->nodes.at[parent.value];
            parent = row->parent;
            arm = row->arm;
        } else if (arm.some) {
            if (arm.value == body)
                return true;
            uint32_t region = plan_arm(plan, arm.value)->region;
            const struct regions_row *row = plan_region(plan, region);
            if (row->kind == REGION_KIND_EACH || components.at[region])
                return false;
            parent = row->parent;
            arm = row->arm;
        } else {
            return false;
        }
    }
    return false;
}

// A literal name can still denote multiple presentations through a repeated
// component body, an each loop or a slot forwarded to more than one outlet.
static bool single_mount(const struct plan *plan, struct bool_list components, uint32_t id,
                         struct target_scope *scope) {
    struct u32_set visited = {};
    struct u32_option parent = {true, id}, arm = {};
    size_t count = (size_t)plan->nodes.count + plan->arms.count + plan->component_uses.count + 1;
    for (size_t i = 0; i <= count; i++) {
        if (parent.some) {
            scope->root = parent.value;
            const struct nodes_row *row = &plan->nodes.at[parent.value];
            parent = row->parent;
            arm = row->arm;
            continue;
        }
        if (!arm.some)
            return true;
        uint32_t region = plan_arm(plan, arm.value)->region;
        const struct regions_row *row = plan_region(plan, region);
        if (row->kind == REGION_KIND_EACH || u32_set_has(visited, arm.value))
            return false;
        u32_set_add(&visited, arm.value);
        if (!components.at[region]) {
            PUSH(&scope->arms, arm.value);
            parent = row->parent;
            arm = row->arm;
            continue;
        }
        struct arm_owner owner = unique_owner(plan, arm.value);
        const struct component_uses_row *use = nullptr;
        if (owner.slot.some) {
            use = plan_component_use(plan, owner.slot.value);
            if (!single_outlet(plan, components, use->def))
                return false;
        } else if (owner.def.some) {
            EACH (candidate, plan->component_uses) {
                if (candidate->def != owner.def.value)
                    continue;
                if (use)
                    return false;
                use = candidate;
            }
        }
        if (!use)
            return false;
        parent = use->parent;
        arm = use->arm;
    }
    return false;
}

static bool exclusive(const struct plan *plan, struct target_scope left, struct target_scope right) {
    if (left.root != right.root)
        return false;
    EACH (a, left.arms) {
        uint32_t region = plan_arm(plan, *a)->region;
        enum region_kind kind = plan_region(plan, region)->kind;
        if (kind != REGION_KIND_WHEN && kind != REGION_KIND_MATCH)
            continue;
        EACH (b, right.arms)
            if (*a != *b && plan_arm(plan, *b)->region == region)
                return true;
    }
    return false;
}

static bool inside_scope(struct target_scope inner, struct target_scope outer) {
    if (inner.root != outer.root || inner.arms.count < outer.arms.count)
        return false;
    size_t offset = inner.arms.count - outer.arms.count;
    for (uint32_t i = 0; i < outer.arms.count; i++)
        if (inner.arms.at[i + offset] != outer.arms.at[i])
            return false;
    return true;
}

struct alert_target {
    struct slice name;
    struct target_scope raw, mount;
};
LIST(alert_target_list, struct alert_target);

static bool any_word(struct slice word) {
    (void)word;
    return true;
}

static struct alert_target_list collect_alerts(const struct plan *plan, const struct panel_names *names) {
    struct alert_target_list candidates = {}, targets = {};
    if (names->unknown)
        return targets;
    struct bool_list components = plan_component_regions(plan);
    struct panel_names shadows = {};
    for (uint32_t id = 0; id < plan->nodes.count; id++) {
        const struct nodes_row *node = &plan->nodes.at[id];
        struct bindings_row_option name = last_prop(plan, node, GENERATED_PROP_ID_ID);
        if (!name.some)
            continue;
        if (all_words(plan, last_prop(plan, node, GENERATED_PROP_ID_POPOVER), any_word)
            && all_words(plan, last_prop(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE),
                         native_tables_is_alertdialog_role)) {
            struct slice_option word = constant(plan, name);
            struct target_scope mount = {};
            if (word.some && word.value.length && single_mount(plan, components, id, &mount)) {
                PUSH(&candidates, {word.value, node_scope(plan, id), mount});
                continue;
            }
        }
        code_closed_string_words(plan, name.value, record_name, &shadows);
    }
    EACH (candidate, candidates) {
        if (slice_u32_map_has(shadows.names, candidate->name))
            continue;
        bool shared = false;
        EACH (pattern, names->patterns)
            shared |= pattern_may_match(*pattern, candidate->name);
        EACH (other, candidates) {
            if (other != candidate && slice_equal(candidate->name, other->name)
                && !exclusive(plan, candidate->mount, other->mount))
                shared = true;
        }
        if (!shared)
            PUSH(&targets, *candidate);
    }
    return targets;
}

struct alert_lookup {
    struct alert_target_list targets;
    struct target_scope scope;
    bool seen, missing;
};

static void find_alert(void *context, struct slice word) {
    struct alert_lookup *lookup = context;
    lookup->seen = true;
    EACH (target, lookup->targets)
        if (slice_equal(target->name, word) && inside_scope(lookup->scope, target->raw))
            return;
    lookup->missing = true;
}

// The button and its menu can be in separate branches with the same guard.
static bool same_guard(const struct plan *plan, struct u32_option a, struct u32_option b) {
    if (u32_option_equal(a, b))
        return true;
    if (!a.some || !b.some)
        return false;
    const struct regions_row *left = plan_region(plan, plan_arm(plan, a.value)->region);
    const struct regions_row *right = plan_region(plan, plan_arm(plan, b.value)->region);
    return left->kind == REGION_KIND_WHEN && right->kind == REGION_KIND_WHEN
           && u32_option_equal(left->arm, right->arm)
           && a.value - left->arms.start == b.value - right->arms.start
           && u8_list_equal(plan_code_at(plan, left->subject), plan_code_at(plan, right->subject));
}

// Equal expressions in two nested loops read the same row only after
// discounting the frames between the reader and the owner's arm.
static bool same_target(const struct plan *plan, const struct nodes_row *invoker, struct bindings_row target,
                        const struct nodes_row *menu) {
    struct bindings_row_option name = last_prop(plan, menu, GENERATED_PROP_ID_ID);
    struct slice_option from = constant(plan, (struct bindings_row_option){true, target});
    struct slice_option to = constant(plan, name);
    if (from.some || to.some)
        return from.some && to.some && from.value.length && slice_equal(from.value, to.value);
    struct u8_list_u32_option_option_pair a = plan_read_code_at(plan, target.expr);
    struct u8_list_u32_option_option_pair b = plan_read_code_at(plan, name.value.expr);
    if (a.first.count != b.first.count)
        return false;
    struct u32_option caller = a.second.some ? a.second.value : invoker->arm;
    struct u32_option owner = b.second.some ? b.second.value : menu->arm;
    if (u32_option_equal(caller, invoker->arm) && same_guard(plan, invoker->arm, menu->arm))
        caller = menu->arm;
    struct u32_option distance = plan_frame_cut(plan, caller, owner);
    if (!distance.some) {
        distance = plan_frame_cut(plan, owner, caller);
        if (!distance.some)
            return false;
        struct u8_list tmp = a.first;
        a.first = b.first;
        b.first = tmp;
    }
    if (!distance.value)
        return u8_list_equal(a.first, b.first);
    struct bytecode_instruction_bytecode_decode_error_result_list left = bytecode_instructions_of(a.first);
    struct bytecode_instruction_bytecode_decode_error_result_list right = bytecode_instructions_of(b.first);
    if (left.count != right.count)
        return false;
    for (uint32_t i = 0; i < left.count; i++) {
        if (!left.at[i].ok || !right.at[i].ok)
            return false;
        struct bytecode_instruction ins = left.at[i].value;
        if (ins.op == OPCODE_LOAD_ITEM || ins.op == OPCODE_LOAD_INDEX || ins.op == OPCODE_LOAD_BOUND) {
            if (ins.args.at[0] < distance.value)
                return false;
            ins.args.at[0] -= distance.value;
        }
        if (!bytecode_instruction_equal(&ins, &right.at[i].value))
            return false;
    }
    return true;
}

static void menu_child(void *context, uint32_t id, uint32_t parent, uint32_t order) {
    (void)order;
    struct u32_list_list *tree = context;
    struct u32_list *siblings = &tree->at[parent];
    if (!siblings->count || siblings->at[siblings->count - 1] != id)
        PUSH(siblings, id);
}

static bool symbol(struct slice word) {
    return buttons_button_symbol(word).some;
}

struct menu_expression {
    struct plan_code code;
    struct u32_option arm;
};
LIST(menu_expression_list, struct menu_expression);

static bool reads_row(const struct plan *plan, struct menu_expression expr, uint32_t arm) {
    struct menu_expression_list pending = {};
    struct u32_set seen = {};
    PUSH(&pending, expr);
    while (pending.count) {
        struct menu_expression reader = pending.at[--pending.count];
        struct u32_option depth = plan_frame_cut(plan, reader.arm, (struct u32_option){true, arm});
        EACH (step, bytecode_instructions_of(plan_code_at(plan, reader.code))) {
            if (!step->ok)
                return false;
            enum opcode op = step->value.op;
            uint64_t arg = step->value.args.at[0];
            if ((op == OPCODE_LOAD_ITEM || op == OPCODE_LOAD_INDEX) && depth.some && arg == depth.value)
                return true;
            if (op == OPCODE_LOAD_DERIVE && !u32_set_has(seen, arg)) {
                u32_set_add(&seen, arg);
                const struct derives_row *derive = plan_unsettled_body(plan, arg);
                if (derive)
                    PUSH(&pending, {derive->body, derive->owner});
            }
        }
    }
    return false;
}

static bool menu_identity(const struct mounts_mounts *mounts, uint32_t id) {
    const struct plan *plan = mounts->plan;
    const struct nodes_row *node = &plan->nodes.at[id];
    struct bindings_row_option name = last_prop(plan, node, GENERATED_PROP_ID_ID);
    struct slice_list pattern;
    if (!name.some || !id_pattern(plan, name.value, &pattern))
        return false;
    bool literal = false;
    EACH (piece, pattern)
        literal |= piece->length != 0;
    if (!literal)
        return false;
    struct u32_option visit = {};
    if (plan->router.some) {
        EACH (parent, mounts_mounts_ancestors(mounts, node)) {
            const struct nodes_row *ancestor = &plan->nodes.at[*parent];
            if (has_prop(plan, ancestor, GENERATED_PROP_ID_NAVIGATION_KEY)) {
                visit = ancestor->arm;
                break;
            }
        }
    }
    struct target_scope scope = node_scope(plan, id);
    EACH (arm, scope.arms) {
        if (visit.some && visit.value == *arm)
            break;
        if (plan_region(plan, plan_arm(plan, *arm)->region)->kind == REGION_KIND_EACH
            && !reads_row(plan, (struct menu_expression){name.value.expr, node->arm}, *arm))
            return false;
    }
    return true;
}

static bool menu_labels(const struct plan *plan, uint32_t id, struct u32_list children, bool opens) {
    size_t labels = 0;
    bool image = false;
    EACH (child, children) {
        const struct nodes_row *node = &plan->nodes.at[*child];
        if (!node->parent.some || node->parent.value != id)
            return false;
        if (node->node_type == GENERATED_NODE_TYPE_IMAGE && !labels && !image) {
            if (!all_words(plan, last_prop(plan, node, GENERATED_PROP_ID_IMAGE_SOURCE), symbol))
                return false;
            image = true;
            continue;
        }
        if (node->node_type != GENERATED_NODE_TYPE_TEXT)
            return false;
        if (opens && labels) {
            struct bindings_row_option hidden = last_prop(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN);
            if (!hidden.some)
                return false;
            struct u8_list code = plan_read_code_at(plan, hidden.value.expr).first;
            if (code.count != 3 || code.at[0] != OPCODE_BOOL || code.at[1] != 1 || code.at[2] != OPCODE_RETURN)
                return false;
        }
        labels++;
    }
    return labels && (opens || labels <= 2);
}

static bool menu_choice(const struct plan *plan, uint32_t id, struct u32_list children,
                        struct panel_index *index, uint32_t root, struct u32_u32_map *submenus) {
    const struct nodes_row *node = &plan->nodes.at[id];
    if ((!button(plan, node) && node->node_type != GENERATED_NODE_TYPE_PRESSABLE)
        || has_prop(plan, node, GENERATED_PROP_ID_CONTEXT_POPOVER)
        || has_prop(plan, node, GENERATED_PROP_ID_POPOVER) || has_prop(plan, node, GENERATED_PROP_ID_HREF))
        return false;
    struct slice_option role = constant(plan, last_prop(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE));
    if (!role.some || !slice_in(role.value, "button", "menuitem", "menuitemradio", "menuitemcheckbox"))
        return false;
    if (slice_is(role.value, "menuitemradio") && !has_prop(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_CHECKED))
        return false;
    struct bindings_row_option target = last_prop(plan, node, GENERATED_PROP_ID_POPOVERTARGET);
    struct bindings_row_option action = last_prop(plan, node, GENERATED_PROP_ID_POPOVERTARGETACTION);
    struct bindings_row_option command = last_prop(plan, node, GENERATED_PROP_ID_COMMAND);
    if (command.some || has_prop(plan, node, GENERATED_PROP_ID_COMMANDFOR)) {
        struct slice_option name = constant(plan, command);
        return name.some && native_tables_is_show_modal_command(name.value) && !target.some && !action.some
               && has_prop(plan, node, GENERATED_PROP_ID_COMMANDFOR) && menu_labels(plan, id, children, false);
    }
    if (!target.some || !menu_labels(plan, id, children, !action.some))
        return false;
    if (action.some) {
        if (!all_words(plan, action, native_tables_is_popover_hide_action)
            || !sites_handles(plan, node, EVENT_KIND_PRESS))
            return false;
        if (!same_target(plan, node, target.value, &plan->nodes.at[root])) {
            const uint32_t *outer = u32_u32_map_get(*submenus, root);
            if (!outer || !same_target(plan, node, target.value, &plan->nodes.at[*outer]))
                return false;
        }
    } else {
        if (node->handlers.len || !slice_in(role.value, "button", "menuitem") || u32_u32_map_has(*submenus, root))
            return false;
        if (same_target(plan, node, target.value, &plan->nodes.at[root]))
            return false;
        struct u32_option match = {};
        EACH (other, index->menus) {
            if (*other == root || !same_target(plan, node, target.value, &plan->nodes.at[*other]))
                continue;
            if (match.some)
                return false;
            match = (struct u32_option){true, *other};
        }
        if (!match.some)
            return false;
        const struct nodes_row *inner = &plan->nodes.at[match.value];
        const struct nodes_row *outer = &plan->nodes.at[root];
        if (!same_guard(plan, node->arm, inner->arm) && !plan_frame_cut(plan, node->arm, inner->arm).some)
            return false;
        if (inner->parent.some && inner->parent.value != root && !u32_option_equal(inner->parent, node->parent)
            && !u32_option_equal(inner->parent, outer->parent))
            return false;
        u32_u32_map_put(submenus, match.value, root);
    }
    u32_set_add(&index->accepted, id);
    return true;
}

static bool check_menus(const struct plan *plan, struct panel_index *index) {
    if (!index->menus.count)
        return true;
    struct component_cache cache = {};
    struct mounts_mounts mounts = mounts_mounts_new(plan, &cache);
    struct u32_list_list tree = {};
    while (tree.count < plan->nodes.count)
        PUSH(&tree, (struct u32_list){});
    mounts_mounts_visit_child_sites(&mounts, menu_child, &tree);
    struct u32_u32_map submenus = {};
    struct u32_set opened = {};
    EACH (root, index->menus) {
        if (ios_inactive_site(plan, *root))
            continue;
        if (!menu_identity(&mounts, *root))
            return false;
        struct u32_list rows = u32_list_clone(tree.at[*root]);
        bool has_items = false;
        for (uint32_t i = 0; i < rows.count; i++) {
            uint32_t child = rows.at[i];
            if (u32_set_has(index->menus, child))
                continue;
            const struct nodes_row *node = &plan->nodes.at[child];
            if (node->node_type == GENERATED_NODE_TYPE_VIEW && !node->handlers.len) {
                struct slice_option role = constant(plan, last_prop(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE));
                struct slice_option tag = constant(plan, last_prop(plan, node, GENERATED_PROP_ID_SEMANTIC_TAG));
                if (!tree.at[child].count && ((role.some && slice_is(role.value, "separator"))
                                             || (!role.some && tag.some && slice_is(tag.value, "hr"))))
                    continue;
                if (role.some && slice_is(role.value, "group") && i < tree.at[*root].count) {
                    struct slice_option title =
                        constant(plan, last_prop(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_LABELLED_BY));
                    EACH (row, tree.at[child]) {
                        const struct nodes_row *item = &plan->nodes.at[*row];
                        struct slice_option label = constant(plan, last_prop(plan, item, GENERATED_PROP_ID_ID));
                        if (title.some && label.some && slice_equal(title.value, label.value)
                            && item->node_type == GENERATED_NODE_TYPE_TEXT)
                            continue;
                        PUSH(&rows, *row);
                    }
                    continue;
                }
            }
            if (!menu_choice(plan, child, tree.at[child], index, *root, &submenus))
                return false;
            has_items = true;
        }
        if (!has_items)
            return false;
    }
    for (uint32_t id = 0; id < plan->nodes.count; id++) {
        if (u32_set_has(index->accepted, id))
            continue;
        const struct nodes_row *node = &plan->nodes.at[id];
        struct bindings_row_option context = last_prop(plan, node, GENERATED_PROP_ID_CONTEXT_POPOVER);
        struct bindings_row_option target = context.some ? context : last_prop(plan, node, GENERATED_PROP_ID_POPOVERTARGET);
        if (!target.some || has_prop(plan, node, GENERATED_PROP_ID_POPOVERTARGETACTION)
            || ios_inactive_site(plan, id))
            continue;
        if (context.some) {
            if (!context_opener(plan, node))
                continue;
        } else if (node->handlers.len || (!button(plan, node) && node->node_type != GENERATED_NODE_TYPE_PRESSABLE)) {
            continue;
        }
        EACH (menu, index->menus) {
            if (u32_u32_map_has(submenus, *menu) || !same_target(plan, node, target.value, &plan->nodes.at[*menu]))
                continue;
            u32_set_add(&index->accepted, id);
            u32_set_add(&opened, *menu);
        }
    }
    EACH (menu, index->menus) {
        const uint32_t *outer = u32_u32_map_get(submenus, *menu);
        if (!u32_set_has(opened, outer ? *outer : *menu) && !ios_inactive_site(plan, *menu))
            return false;
    }
    return true;
}

static bool ios_popovers(const struct plan *plan, struct admission_site_set *refused) {
    struct panel_command_list_option commands = native_tables_panel_commands(plan, false);
    if (!core_plan_binds_property(plan, GENERATED_PROP_ID_POPOVER)
        && !core_plan_binds_property(plan, GENERATED_PROP_ID_POPOVERTARGET)
        && !core_plan_binds_property(plan, GENERATED_PROP_ID_CONTEXT_POPOVER)
        && !core_plan_binds_property(plan, GENERATED_PROP_ID_COMMAND))
        return commands.some && !commands.value.count;
    struct panel_index index = panel_index(plan);
    bool panels = commands.some && panel_calls(plan, &index, commands.value);
    if (panels)
        panel_buttons(plan, &index);
    else
        index.accepted = (struct u32_set){};
    struct u32_set accepted_panels = u32_set_clone(index.accepted);
    bool menus = check_menus(plan, &index);
    if (!menus)
        index.accepted = accepted_panels;
    bool collected = false;
    struct alert_target_list alerts = {};
    for (uint32_t id = 0; id < plan->nodes.count; id++) {
        const struct nodes_row *node = &plan->nodes.at[id];
        bool root = has_prop(plan, node, GENERATED_PROP_ID_POPOVER);
        struct bindings_row_option command = last_prop(plan, node, GENERATED_PROP_ID_COMMAND);
        struct bindings_row_option context = last_prop(plan, node, GENERATED_PROP_ID_CONTEXT_POPOVER);
        struct bindings_row_option target = last_prop(plan, node, GENERATED_PROP_ID_POPOVERTARGET);
        if (!root && !context.some && !command.some && !target.some)
            continue;
        if (ios_inactive_site(plan, id))
            continue;
        bool unsupported = command.some && !all_words(plan, command, non_popover_command);
        struct slice_option named = constant(plan, context);
        bool contextual = context.some && (!named.some || named.value.length);
        if (!contextual && u32_set_has(index.accepted, id) && (!root || !unsupported))
            continue;
        bool bad_root = root && !(menus && u32_set_has(index.menus, id))
                        && !all_words(plan, last_prop(plan, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE),
                                      native_tables_is_alertdialog_role);
        bool bad_target = false;
        if (target.some && !u32_set_has(index.accepted, id)) {
            if (!collected) {
                alerts = collect_alerts(plan, &index.names);
                collected = true;
            }
            bool hide = all_words(plan, last_prop(plan, node, GENERATED_PROP_ID_POPOVERTARGETACTION),
                                  native_tables_is_popover_hide_action);
            struct alert_lookup match = {alerts, node_scope(plan, id), false, false};
            bool found = code_closed_string_words(plan, target.value, find_alert, &match)
                         && match.seen && !match.missing;
            bad_target = !native_tables_uikit_admits_popover_close(
                has_prop(plan, node, GENERATED_PROP_ID_COMMANDFOR), hide, found);
        }
        if (unsupported || bad_root || bad_target || (contextual && !u32_set_has(index.accepted, id)))
            admission_site_set_add(refused, (struct admission_site){.kind = ADMISSION_SITE_NODE, .node = id});
    }
    return panels && menus && !refused->count;
}

struct presenter_commands {
    struct slice frame;
    bool find, seek, picture, options;
};

static bool record_command(void *context, struct slice name, uint64_t arity) {
    struct presenter_commands *commands = context;
    if (!slice_is(name, "reload") && queries_frame_command(name, arity)
        && (!commands->frame.length || slice_compare(name, commands->frame) < 0))
        commands->frame = name;
    commands->find |= slice_is(name, "openFind");
    commands->seek |= slice_is(name, "fastSeek");
    commands->picture |= slice_ends(name, TEXT("PictureInPicture"));
    commands->options |= slice_is(name, "requestPictureInPicture") && arity != 1;
    return false;
}

static bool standalone_ios(const struct plan *plan, const struct source_map *map, const struct manifest *app) {
    if ((map && map->collection) || (app && manifest_rust_drawing_keys(app).count))
        return false;
    if (map && map->sources && map->sources->paths.count) {
        EACH (node, plan->nodes) {
            if (node->node_type != GENERATED_NODE_TYPE_CANVAS)
                continue;
            struct slice root;
            struct compile_error_list errors = {};
            return !driver_app_root(map->sources->paths.at[0], &root, &errors)
                   || !path_is_file(path_join(root, TEXT("data/Cargo.toml")));
        }
    }
    return true;
}

static bool ios_playback(const struct plan *plan, struct json manifest, struct presenter_commands commands,
                         bool standalone, struct slice *error, struct compile_error_list *engine_errors) {
    struct json host = json_member(&manifest, TEXT("host"));
    struct json ios = json_member(&host, TEXT("ios"));
    struct json modes = json_member(&ios, TEXT("backgroundModes"));
    bool mode = false;
    if (modes.kind == JSON_ARRAY)
        EACH (row, modes.array)
            mode |= row->kind == JSON_STRING && slice_is(row->string, "audio");
    if (mode && !standalone) {
        *error = TEXT("Remove audio from host.ios.backgroundModes or build a standalone UIKit app.");
        return false;
    }
    bool audio = select_audio(plan);
    if (commands.seek && !audio && !select_video(plan)) {
        *error = TEXT("Give fastSeek the id of a video or an audio.");
        return false;
    }
    bool policy = select_video_policy(plan);
    bool picture = select_video_picture(plan);
    bool events = false, part = false, continues = false;
    for (uint32_t id = 0; id < plan->nodes.count; id++) {
        const struct nodes_row *node = &plan->nodes.at[id];
        if (node->node_type != GENERATED_NODE_TYPE_VIDEO)
            continue;
        if (media_is_audio(plan, node)) {
            if (standalone && !media_foreground_audio(plan, node)) {
                struct slice hint = TEXT("Use audio without controls. Bind src, paused, autoplay, loop, muted, "
                                         "volume, playbackRate or currentTime, and handle play, pause, ended, "
                                         "error, timeupdate or durationchange.");
                if (engine_errors)
                    PUSH(engine_errors, {.pass = TEXT("admission-note"), .id = TEXT("node.Audio"), .message = hint});
                else
                    *error = hint;
                return false;
            }
            continue;
        }
        if (policy && select_may_continue_video(plan, node) && !ios_inactive_site(plan, id))
            continues = true;
        part |= has_prop(plan, node, GENERATED_PROP_ID_START_TIME) || has_prop(plan, node, GENERATED_PROP_ID_END_TIME);
        EACH (handler, handlers_range_iter(node->handlers)) {
            enum event_kind event = plan_handler(plan, *handler)->event;
            events |= event == EVENT_KIND_ERROR || media_player_event(event);
        }
    }
    if (!standalone) {
        if (policy)
            *error = TEXT("Remove audiovisualBackgroundPlaybackPolicy or build a standalone iOS app.");
        else if (audio)
            *error = TEXT("Omit audio or build a standalone UIKit app.");
        else if (commands.seek)
            *error = TEXT("Build a standalone UIKit app to move a video with fastSeek.");
        else if (events)
            *error = TEXT("Build a standalone UIKit app to receive playback events from a video.");
        else if (part)
            *error = TEXT("Remove `startTime` and `endTime` from the video or build a standalone iOS app.");
        else if (picture)
            *error = TEXT("Build a standalone UIKit app to float a video above other apps.");
        else
            return true;
        return false;
    }
    if (picture && commands.options) {
        *error = TEXT("Pass requestPictureInPicture the id of a video alone. Remove the image window options.");
        return false;
    }
    if (commands.picture && !select_video(plan)) {
        *error = TEXT("Give requestPictureInPicture the id of a video.");
        return false;
    }
    if (picture && !mode) {
        *error = TEXT("A floating video plays on behind other apps. Set \"host\": { \"ios\": { "
                      "\"backgroundModes\": [\"audio\"] } } in app.json.");
        return false;
    }
    struct json session = json_member(&manifest, TEXT("audio_session"));
    bool playback = session.kind == JSON_STRING && slice_in(session.string, "playback", "playback-mix");
    if ((continues || (audio && mode)) && !(mode && playback)) {
        *error = TEXT("For background audio or audiovisualBackgroundPlaybackPolicy set to continuesIfPossible, "
                      "set audio_session to playback or playback-mix and include audio in host.ios.backgroundModes.");
        return false;
    }
    return true;
}

static bool check_commands(const struct plan *plan, bool ios, struct json manifest, bool standalone,
                           struct slice *error, struct compile_error_list *engine_errors) {
    struct presenter_commands commands = {};
    queries_any_command(plan, record_command, &commands);
    if (ios) {
        if (commands.find && !select_frames(plan)) {
            *error = TEXT("On iOS, `openFind` needs an `iframe` in the app.");
            return false;
        }
        return ios_playback(plan, manifest, commands, standalone, error, engine_errors);
    }
    if (commands.frame.length && !select_frames(plan)) {
        *error = format("`{}` needs an `iframe`, and this app has none.", commands.frame);
        return false;
    }
    if (commands.seek && !select_video(plan) && !select_audio(plan)) {
        *error = TEXT("`fastSeek` needs a `video` or an `audio`, and this app has none.");
        return false;
    }
    if (commands.picture && !select_video(plan)) {
        *error = TEXT("Picture in picture needs a `video`, and this app has none.");
        return false;
    }
    if (commands.options) {
        *error = TEXT("Android shows only a video in its small window.");
        return false;
    }
    return true;
}

static bool one_day(void *context, struct plan_value value) {
    struct slice_option word = plan_value_as_str(&value);
    uint32_t days;
    if (!word.some || !slice_u32(word.value, &days) || days != 1)
        return false;
    *(bool *)context = true;
    return true;
}

static bool minute_interval(struct slice_option step, struct slice_option minimum) {
    uint32_t seconds;
    if (!step.some || !slice_u32(step.value, &seconds) || seconds < 60 || seconds >= 3600
        || seconds % 60 || 3600 % seconds || !minimum.some)
        return false;
    struct slice clock;
    if (!slice_rsplit_once(minimum.value, TEXT("T"), nullptr, &clock))
        clock = minimum.value;
    struct u16_option minutes = sites_clock_minutes(clock);
    return minutes.some && minutes.value * 60u % seconds == 0;
}

static bool minute_precision(const struct plan *plan, const struct nodes_row *node, bool local) {
    const enum generated_prop_id fields[] = {GENERATED_PROP_ID_MIN, GENERATED_PROP_ID_MAX,
                                             GENERATED_PROP_ID_VALUE, GENERATED_PROP_ID_START};
    int64_t bounds[2] = {INT64_MIN, INT64_MAX};
    for (uint32_t i = 0; i < 4; i++) {
        struct bindings_row_option binding = last_prop(plan, node, fields[i]);
        if (!binding.some)
            continue;
        struct slice_option word = constant(plan, binding);
        if (!word.some || !word.value.length) {
            if (!local && i < 2)
                return false;
            continue;
        }
        struct slice clock = word.value;
        int64_t day = 0;
        if (local) {
            struct slice date;
            if (!slice_split_once(word.value, TEXT("T"), &date, &clock))
                return false;
            struct i64_option parsed = time_iso_day(date);
            if (!parsed.some)
                return false;
            day = parsed.value;
        }
        struct u16_option minutes = sites_clock_minutes(clock);
        if (!minutes.some)
            return false;
        if (i < 2)
            bounds[i] = day * 1440 + minutes.value;
    }
    return bounds[0] <= bounds[1];
}

static bool picker(const struct plan *plan, const struct nodes_row *node, enum layout_kind kind, bool ios,
                   struct slice *error) {
    struct bindings_row_option step = last_prop(plan, node, GENERATED_PROP_ID_STEP);
    if (kind == LAYOUT_KIND_DATE && step.some) {
        bool daily = false;
        if (!code_binding_closed_values(plan, step.value, one_day, &daily) || !daily) {
            *error = ios ? TEXT("UIKit date inputs offer every day, so they cannot keep a step of days")
                         : TEXT("Android date inputs offer every day, so they cannot keep a step of days.");
            return false;
        }
    }
    if (!ios || (kind != LAYOUT_KIND_TIME && kind != LAYOUT_KIND_DATE_TIME_LOCAL))
        return true;
    if (step.some) {
        struct bindings_row_option min = last_prop(plan, node, GENERATED_PROP_ID_MIN);
        struct slice_option minimum = min.some ? constant(plan, min) : (struct slice_option){true, TEXT("00:00")};
        if (!minute_interval(constant(plan, step), minimum)) {
            *error = TEXT("UIKit inputs with a time count whole minutes from the hour, so they cannot keep this step");
            return false;
        }
    }
    bool local = kind == LAYOUT_KIND_DATE_TIME_LOCAL;
    if (!minute_precision(plan, node, local)) {
        *error = local ? TEXT("UIKit inputs for a date and time use minute precision")
                       : TEXT("UIKit time inputs use minute precision and same-day bounds");
        return false;
    }
    return true;
}

static bool check_controls(const struct plan *plan, bool ios, struct slice *error) {
    bool file = false;
    for (uint32_t id = 0; id < plan->nodes.count; id++) {
        const struct nodes_row *node = &plan->nodes.at[id];
        bool field = node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT;
        if (!field && node->node_type != GENERATED_NODE_TYPE_CONTROL)
            continue;
        if (ios && ios_inactive_site(plan, id))
            continue;
        if (!ios) {
            EACH (binding, sites_node_bindings(plan, node)) {
                if (!bindings_row_is_prop(*binding, GENERATED_PROP_ID_TYPE))
                    continue;
                struct slice_option kind = field ? native_tables_unsupported_field_type(plan, *binding)
                                                : bindings_row_direct_text(*binding, plan);
                if (kind.some && (field || slice_is(kind.value, "radio"))) {
                    *error = format("Android cannot display `input type=\"{}\"`.", kind.value);
                    return false;
                }
            }
        }
        struct layout_kind_option control = sites_form_control(plan, node);
        if (control.some) {
            file |= control.value == LAYOUT_KIND_FILE;
            TRY(picker(plan, node, control.value, ios, error));
        }
    }
    if (!ios && file) {
        *error = TEXT("Android has no document picker for `input type=\"file\"`.");
        return false;
    }
    return true;
}

bool check_mobile_host(struct plan *plan, const struct source_map *map, struct slice host, struct slice *error,
                       struct compile_error_list *errors) {
    bool ios = slice_is(host, "ios");
    if (!ios && !slice_is(host, "android"))
        return true;
    bool origin = map && map->collection;
    if (!origin) {
        if (ios && map)
            TRY(select_fixed_answers(host, plan, map, error));
        select_native_scroll_views(host, plan, map, ios);
    }
    TRY(check_field_decorations(plan, host, error));
    // The linked native walk reports unsupported keyboards as value.prop.type.
    // Android names the actual control the presenter cannot mount.
    if (!ios)
        TRY(check_controls(plan, false, error));
    uint32_t before = errors->count;
    if (!origin)
        TRY(check_engine_host(plan, map, host, error, errors));
    const struct manifest *app =
        map && map->sources && map->sources->manifest.some ? &map->sources->manifest.value : nullptr;
    struct json manifest = app ? app->json : json_null();
    bool standalone = ios && standalone_ios(plan, map, app);
    struct slice answer;
    if (!ios)
        TRY(select_background_playback(plan, manifest, &answer, error));
    else if (app)
        TRY(manifest_admit_data_actor(app, standalone, true, error));
    TRY(select_clipboard_writer(plan, manifest, &answer, error));
    if (ios && !standalone && slice_is(answer, "1") && !plan_account_call(plan).some) {
        *error = TEXT("copyText requires a standalone UIKit product with the clipboard writer linked");
        return false;
    }
    if (ios)
        TRY(check_controls(plan, true, error));
    TRY(check_commands(plan, ios, manifest, standalone, error, errors->count > before ? errors : nullptr));
    struct admission_site_set refused = {};
    if (ios && !ios_popovers(plan, &refused)) {
        struct compile_error issue = {
            .pass = TEXT("admission"),
            .id = TEXT("host.ios.unpresented-popover"),
            .message = TEXT("UIKit needs an unambiguous popover target and a supported opener"),
        };
        check_mobile_locations(map, plan, &refused, &issue);
        PUSH(errors, issue);
        return false;
    }
    return errors->count == before;
}
