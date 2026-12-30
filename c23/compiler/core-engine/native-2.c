// engine/core-engine/src/native.rs
#include "core-engine.h"

#if EXACT_NATIVE
static struct scene_delta_text_option native_close_id(const struct properties_properties *props);

// The side of a scene table, which `publication_side` and `publication_insert` take with each row.
static const struct side *dialogs_side(uint32_t table) {
    EACH_SIDE(side) {
        if (side->table == table)
            return side;
    }
    UNREACHABLE("scene table without a side");
}

#if EXACT_INVOKERS
// The scope of a node: the repeated rows around it. A node without a slot has none.
static struct slice_list dialogs_scope(const struct core_session *core, const struct node_numbers *numbers,
                                       uint32_t node) {
    struct slot_id_option slot = node_numbers_id(numbers, node);
    return slot.some ? native_tables_invocation_scope(core, slot.value) : (struct slice_list){};
}

static bool dialogs_starts_with(struct slice_list list, struct slice_list prefix) {
    if (prefix.count > list.count)
        return false;
    for (uint32_t i = 0; i < prefix.count; i++) {
        if (!slice_equal(list.at[i], prefix.at[i]))
            return false;
    }
    return true;
}

// A node that carries a name, in the scope of its slot. Of the nodes that share a name and a scope the
// first in tree order wins: the smaller index, then the smaller node.
struct named_target {
    struct slice id;
    struct slice_list scope;
    struct size_option index;
    uint32_t node;
};
LIST(named_target_list, struct named_target);

static bool named_target_less(const struct named_target *a, const struct named_target *b) {
    if (a->index.some != b->index.some)
        return !a->index.some;
    if (a->index.some && a->index.value != b->index.value)
        return a->index.value < b->index.value;
    return a->node < b->node;
}

static void named_targets_add(struct named_target_list *targets, struct named_target candidate) {
    EACH (target, *targets) {
        if (slice_equal(target->id, candidate.id) && slice_list_equal(target->scope, candidate.scope)) {
            if (named_target_less(&candidate, target))
                *target = candidate;
            return;
        }
    }
    PUSH(targets, candidate);
}

// The target of `id` for a scope: the one with the longest scope that is a prefix of `path`.
static bool named_targets_find(const struct named_target_list *targets, struct slice_list path,
                               struct slice id, uint32_t *node) {
    for (uint32_t len = path.count + 1; len-- > 0;) {
        struct slice_list prefix = {path.at, len, len};
        EACH (target, *targets) {
            if (slice_equal(target->id, id) && slice_list_equal(target->scope, prefix)) {
                *node = target->node;
                return true;
            }
        }
    }
    return false;
}
#endif

struct dialog_publish {
    const struct dialogs *self;
    struct scene_tables *tables;
    const struct node_numbers *numbers;
    const struct published_rows *rows;
    const struct reader_projection *reader;
    const struct core_session *core;
    struct menus_menus menus;
#if EXACT_INVOKERS
    struct named_target_list targets;
#endif
};

#if EXACT_INVOKERS
// `find(node, id)`: a node without a slot finds nothing.
static bool dialogs_find(const struct dialog_publish *p, uint32_t node, struct slice id, uint32_t *target) {
    struct slot_id_option slot = node_numbers_id(p->numbers, node);
    if (!slot.some)
        return false;
    return named_targets_find(&p->targets, native_tables_invocation_scope(p->core, slot.value), id, target);
}

// `resolve(node, name, popover)`: the dialog or popover that `name` names, if it takes this kind of command.
static bool dialogs_resolve(const struct dialog_publish *p, uint32_t node, struct slice name, bool popover,
                            uint32_t *target) {
    uint32_t found = 0;
    if (!dialogs_find(p, node, name, &found))
        return false;
    const struct dialog_root *root = u32_dialog_root_map_get(p->self->roots, found);
    if (!root)
        return false;
    bool valid = (popover && root->popover) || (!popover && root->accepts_modal);
    if (valid)
        *target = found;
    return valid;
}
#endif

// The target and action of a popover trigger, as the Rust's `popover_target_cmd` gives them.
static bool dialogs_popover_command(const struct dialog_publish *p, const struct properties_properties *props,
                                    [[maybe_unused]] uint32_t node, uint32_t *target, struct slice *action) {
    struct set *columns = properties_properties_carried(props);
    if (!columns || columns->get(columns->self, GENERATED_PROP_ID_COMMANDFOR))
        return false;
    const struct columns_value *name = columns->get(columns->self, GENERATED_PROP_ID_POPOVERTARGET);
    if (!name || name->kind != COLUMNS_VALUE_STR)
        return false;
    uint32_t found = 0;
#if EXACT_INVOKERS
    if (!dialogs_resolve(p, node, name->str.value, true, &found))
        return false;
#else
    struct u32_set *nodes = slice_u32_set_map_get(p->self->targets, name->str.value);
    if (!nodes || !nodes->count)
        return false;
    found = nodes->at[0];
#endif
    struct slice mode = TEXT("toggle-popover");
    const struct columns_value *value = columns->get(columns->self, GENERATED_PROP_ID_POPOVERTARGETACTION);
    if (value && value->kind == COLUMNS_VALUE_STR) {
        struct slice lower = slice_ascii_lower(value->str.value);
        if (slice_is(lower, "show"))
            mode = TEXT("show-popover");
        else if (slice_is(lower, "hide"))
            mode = TEXT("hide-popover");
    }
    const struct dialog_root *root = u32_dialog_root_map_get(p->self->roots, found);
    bool alert = root && root->popover && root->kind != 3;
    if (native_tables_uikit_admits_popover_close(false, slice_is(mode, "hide-popover"), alert)) {
        *target = found;
        *action = TEXT("close");
        return true;
    }
    if (!(HOST_POPOVERS || u32_set_has(p->menus.panels, found)))
        return false;
    *target = found;
    *action = mode;
    return true;
}

// native.rs:372-379 <Dialogs>::context_menu
static struct context_menu_option dialogs_context_menu(const struct dialogs *self, uint32_t node,
                                                       const struct properties_properties *props) {
    struct set *columns = properties_properties_carried(props);
    if (!columns)
        return (struct context_menu_option){};
    const struct columns_value *id = columns->get(columns->self, GENERATED_PROP_ID_CONTEXT_POPOVER);
    if (!id || id->kind != COLUMNS_VALUE_STR)
        return (struct context_menu_option){};
    struct u32_set *nodes = slice_u32_set_map_get(self->targets, id->str.value);
    if (!nodes || !nodes->count)
        return (struct context_menu_option){};
    return (struct context_menu_option){true, context_menu_new(node, nodes->at[0], 0)};
}

#if EXACT_INVOKERS
// The text of a node's list of names: the node numbers of the targets, or with `details` the details of
// each. Targets outside the node's scope and those without details are left out.
static struct slice dialogs_named(const struct dialog_publish *p, uint32_t node, struct set *columns,
                                  enum generated_prop_id prop, bool details) {
    const struct columns_value *ids = columns->get(columns->self, prop);
    if (!ids || ids->kind != COLUMNS_VALUE_STR)
        return (struct slice){};
    struct slice_list row = dialogs_scope(p->core, p->numbers, node);
    struct builder b = {};
    bool first = true;
    EACH (word, slice_split_ascii_whitespace(ids->str.value)) {
        uint32_t target = 0;
        if (!dialogs_find(p, node, *word, &target))
            continue;
        if (!dialogs_starts_with(row, dialogs_scope(p->core, p->numbers, target)))
            continue;
        struct slice piece = {};
        if (details) {
            struct slot_id_option slot = node_numbers_id(p->numbers, target);
            if (!slot.some)
                continue;
            piece = details_groups(p->reader, slot.value);
            if (!piece.length)
                continue;
        } else {
            piece = format("{}", target);
        }
        if (!first)
            put(&b, TEXT(" "));
        put(&b, piece);
        first = false;
    }
    return built(&b);
}
#endif

// `item_at(node)`: the published row of a node.
static bool dialogs_item_at(void *context, uint32_t node, const struct scene_item **out,
                            struct slice *error) {
    const struct dialog_publish *p = context;
    struct slot_id_option slot = node_numbers_id(p->numbers, node);
    if (slot.some) {
        struct size_option at = published_rows_index(p->rows, slot.value);
        if (at.some && at.value < p->tables->items.count && p->tables->items.at[at.value].node.node == node) {
            *out = &p->tables->items.at[at.value];
            return true;
        }
    }
    *error = format("dialog node {} has no matching published row", node);
    return false;
}

#if EXACT_POPOVER_ANCHOR
// The dialog or popover that a node is inside, the nearest one above it.
static struct u32_option dialogs_above(void *context, uint32_t node) {
    const struct dialog_publish *p = context;
    struct u32_option up = menus_parent(p->reader, node);
    while (up.some) {
        if (u32_dialog_root_map_has(p->self->roots, up.value))
            return up;
        up = menus_parent(p->reader, up.value);
    }
    return (struct u32_option){};
}

// The popover names of a dialog, in the order of their published rows.
struct dialog_anchor {
    size_t index;
    struct u32_slice_option_x2_ref_slice_list_triple value;
};
LIST(dialog_anchor_list, struct dialog_anchor);

static void dialog_anchors_put(struct dialog_anchor_list *anchors, size_t index,
                               struct u32_slice_option_x2_ref_slice_list_triple value) {
    EACH (anchor, *anchors) {
        if (anchor->index == index) {
            anchor->value = value;
            return;
        }
    }
    struct dialog_anchor anchor = {index, value};
    PUSH(anchors, anchor);
}

static int dialog_anchor_order(const void *a, const void *b) {
    const struct dialog_anchor *x = a, *y = b;
    return x->index < y->index ? -1 : x->index > y->index;
}
#endif

// engine/core-engine/src/native.rs:487-816
bool dialogs_publish(const struct dialogs *self, struct scene_tables *tables,
                     struct native_tables_option links, const struct node_numbers *numbers,
                     const struct published_rows *rows, const struct reader_projection *reader,
                     const struct core_session *_core, struct slice *error) {
    TAKE(&tables->sides.dialogs);
    TAKE(&tables->sides.dialogparts);
    TAKE(&tables->sides.invocations);
    TAKE(&tables->sides.context_menus);
    TAKE(&tables->sides.access_actions);
    TAKE(&tables->sides.access_details);
    struct dialog_publish p = {
        .self = self,
        .tables = tables,
        .numbers = numbers,
        .rows = rows,
        .reader = reader,
        .core = _core,
    };
    if (!HOST_POPOVERS)
        TRY(dialogs_menus(self, reader, &tables->sides, dialogs_item_at, &p, &p.menus, error));
#if EXACT_INVOKERS
    // The empty scope keeps the first match in tree order across all rows.
    EACH (entry, self->ids) {
        struct slot_id_option slot = node_numbers_id(numbers, entry->key);
        if (!slot.some)
            continue;
        struct named_target candidate = {
            .id = entry->value,
            .index = published_rows_index(rows, slot.value),
            .node = entry->key,
        };
        named_targets_add(&p.targets, candidate);
        candidate.scope = native_tables_invocation_scope(_core, slot.value);
        named_targets_add(&p.targets, candidate);
    }
#endif
    EACH (part, self->parts) {
        uint32_t node = part->key;
        const struct properties_properties *props = &part->value.first;
        struct set *columns = properties_properties_carried(props);
#if EXACT_INVOKERS
        if (columns) {
            // A row whose own element is not mounted offers no other row's.
            struct slice targets =
                dialogs_named(&p, node, columns, GENERATED_PROP_ID_ACCESSIBILITY_ACTIONS, false);
            if (targets.length) {
                struct access_actions actions = access_actions_new(node);
                publication_insert(dialogs_side(SCENE_TABLE_ACCESS_ACTIONS), &tables->sides, &actions,
                                   targets);
            }
            struct slice items =
                dialogs_named(&p, node, columns, GENERATED_PROP_ID_ACCESSIBILITY_DETAILS, true);
            if (items.length) {
                struct access_details details = access_details_new(node);
                publication_insert(dialogs_side(SCENE_TABLE_ACCESS_DETAILS), &tables->sides, &details, items);
            }
        }
#endif
        struct context_menu_option context = {};
        if (UIKIT_BAR_MENUS) {
            TRY(menus_menus_resolve(&p.menus, reader, node, props, &context, error));
        } else {
            context = dialogs_context_menu(self, node, props);
        }
        if (context.some)
            publication_side(dialogs_side(SCENE_TABLE_CONTEXT_MENU), &tables->sides, &context.value);
        if (UIKIT_BAR_MENUS) {
            const uint32_t *menu = u32_u32_map_get(p.menus.openers, node);
            if (menu) {
                uint32_t command = 0;
                TRY(scene_native_command(TEXT("toggle-popover"), &command, error));
                struct scene_invocation invocation =
                    scene_invocation_new(node, *menu, command, menus_menu_order(props));
                publication_side(dialogs_side(SCENE_TABLE_INVOCATION), &tables->sides, &invocation);
                continue;
            }
            if (u32_set_has(p.menus.actions, node))
                continue;
        }
        if (!columns)
            continue;
        const struct columns_value *command = columns->get(columns->self, GENERATED_PROP_ID_COMMAND);
        if (command && command->kind != COLUMNS_VALUE_STR)
            command = nullptr;
#if !EXACT_INVOKERS && !HOST_POPOVERS
        if (command && native_tables_is_popover_command(command->str.value)) {
            *error = POPOVER_ERR;
            return false;
        }
#endif
        if (columns->get(columns->self, GENERATED_PROP_ID_POPOVERTARGET)) {
            uint32_t target = 0;
            struct slice action = {};
            if (dialogs_popover_command(&p, props, node, &target, &action)) {
                uint32_t invoked = 0;
                TRY(scene_native_command(action, &invoked, error));
                struct scene_invocation invocation = scene_invocation_new(node, target, invoked, 0);
                publication_side(dialogs_side(SCENE_TABLE_INVOCATION), &tables->sides, &invocation);
            }
#if !EXACT_INVOKERS && !HOST_POPOVERS
            else {
                *error = POPOVER_ERR;
                return false;
            }
#endif
        } else {
            const struct columns_value *commandfor =
                columns->get(columns->self, GENERATED_PROP_ID_COMMANDFOR);
            if (commandfor && commandfor->kind == COLUMNS_VALUE_STR) {
#if EXACT_INVOKERS
                uint32_t target = 0;
                // A target needs a command, so the command is set here.
                bool found =
                    command
                    && dialogs_resolve(&p, node, commandfor->str.value,
                                       native_tables_is_popover_command(command->str.value), &target);
                if (found) {
                    uint32_t invoked = 0;
                    TRY(scene_native_command(command->str.value, &invoked, error));
                    struct scene_invocation invocation = scene_invocation_new(node, target, invoked, 0);
                    publication_side(dialogs_side(SCENE_TABLE_INVOCATION), &tables->sides, &invocation);
                }
#else
                struct u32_set *nodes = slice_u32_set_map_get(self->targets, commandfor->str.value);
                if (!nodes || !nodes->count) {
                    *error = format("commandfor `{}` has no target; give the dialog or popover that id",
                                    commandfor->str.value);
                    return false;
                }
                uint32_t invoked = 0;
                TRY(scene_native_command(command ? command->str.value : TEXT(""), &invoked, error));
                struct scene_invocation invocation = scene_invocation_new(node, nodes->at[0], invoked, 0);
                publication_side(dialogs_side(SCENE_TABLE_INVOCATION), &tables->sides, &invocation);
#endif
            }
        }
#if EXACT_INTEREST
        const struct columns_value *interest_for = columns->get(columns->self, GENERATED_PROP_ID_INTERESTFOR);
        if (interest_for && interest_for->kind == COLUMNS_VALUE_STR) {
            uint32_t interest = 0;
            if (dialogs_resolve(&p, node, interest_for->str.value, true, &interest)) {
                bool fresh = false;
                struct scene_invocation_slice_pair *entry =
                    u64_scene_invocation_slice_pair_map_entry(&tables->sides.invocations, node, &fresh);
                if (fresh)
                    entry->first = scene_invocation_new(node, 0, 0, 0);
                entry->first.interest = interest;
            }
        }
#endif
    }
    EACH (root_entry, self->roots) {
        uint32_t node = root_entry->key;
        const struct dialog_root *root = &root_entry->value;
        struct slice_list lines = {};
        const struct scene_item *item = nullptr;
        TRY(dialogs_item_at(&p, node, &item, error));
        struct u32_list stack = {};
        EACH_BACK (child, item->children)
            PUSH(&stack, *child);
        uint32_t *top = nullptr;
        while ((top = POP(&stack))) {
            uint32_t child = *top;
            if (u32_dialog_root_map_has(self->roots, child))
                continue;
            const struct scene_item *child_item = nullptr;
            TRY(dialogs_item_at(&p, child, &child_item, error));
            const struct properties_properties_bool_pair *authored =
                u32_properties_properties_bool_pair_map_get(self->parts, child);
            struct u32_option read_part = {};
            bool destructive = false;
            if (authored && links.some && links.value.dialog_part) {
                struct u32_option_bool_pair read = {};
                TRY(links.value.dialog_part(&authored->first, &read, error));
                read_part = read.first;
                destructive = read.second;
            }
            bool in_part = child_item->node.kind == SCENE_KIND_BUTTON
                           || u32_u32_map_has(p.menus.openers, child) || u32_set_has(p.menus.actions, child)
                           || u32_set_has(p.menus.dialogs, child);
            if (!in_part && (root->kind == 0 || root->kind == 2) && authored) {
                uint32_t target = 0;
                struct slice action = {};
                in_part = authored->second
                          || (root->popover
                              && dialogs_popover_command(&p, &authored->first, child, &target, &action))
                          || native_close_id(&authored->first).some;
            }
            if (in_part) {
                bool closes = false;
                if (root->popover) {
                    uint32_t target = 0;
                    struct slice action = {};
                    closes =
                        authored && dialogs_popover_command(&p, &authored->first, child, &target, &action)
                        && target == node && (slice_is(action, "close") || slice_is(action, "hide-popover"));
                } else {
                    struct scene_delta_text_option id =
                        authored ? native_close_id(&authored->first) : (struct scene_delta_text_option){};
                    closes = id.some && root->id.some && slice_equal(root->id.value.value, id.value.value);
                }
                uint32_t style = 0;
                if (destructive)
                    style = 2;
                else if (closes && !(authored && authored->second))
                    style = 1;
                bool preferred = root->kind == 0 && authored && native_is_return_default(&authored->first);
                struct dialog_part row = dialog_part_new(child, node, 4, style, preferred ? 1 : 0);
                publication_side(dialogs_side(SCENE_TABLE_DIALOG_PART), &tables->sides, &row);
                continue;
            }
            struct u32_option fallback = {};
            if (child_item->node.kind == SCENE_KIND_TEXT) {
                struct scene_text_slice_pair *text =
                    u64_scene_text_slice_pair_map_get(tables->sides.texts, child);
                if (text && text->second.length) {
                    fallback.some = true;
                    fallback.value = !root->label.some && lines.count == 0 ? 1 : 2;
                    PUSH(&lines, text->second);
                }
            }
            struct u32_option chosen = read_part.some ? read_part : fallback;
            if (chosen.some) {
                struct dialog_part row = dialog_part_new(child, node, chosen.value, 0, 0);
                publication_side(dialogs_side(SCENE_TABLE_DIALOG_PART), &tables->sides, &row);
            }
            EACH_BACK (grandchild, child_item->children)
                PUSH(&stack, *grandchild);
        }
        bool has_detents = (root->kind == 1 || root->kind == 3) && root->detents.length != 0;
        struct slice text = {};
        if (has_detents) {
            text = root->detents;
        } else {
            struct slice_option_slice_option_pair alert = confirmation_alert_text(root->label, lines);
            if (alert.first.some)
                text = alert.first.value;
        }
        struct scene_dialog dialog = scene_dialog_new(node, root->kind, root->accepts_modal || root->popover,
                                                      root->closes, has_detents, root->grabber);
#if EXACT_POPOVER_SIDE
        if (root->side > 4) {
            bool rtl = false;
            if (tables->items.count) {
                struct slot_id_option slot = node_numbers_id(numbers, tables->items.at[0].node.node);
                const struct computed_style *style =
                    slot.some ? core_session_computed_style(_core, slot.value) : nullptr;
                rtl = style && style->direction == VALUE_DIRECTION_RTL;
            }
            dialog.side = paint_physical_side(root->side, rtl);
        } else {
            dialog.side = root->side;
        }
#endif
        publication_insert(dialogs_side(SCENE_TABLE_DIALOG), &tables->sides, &dialog, text);
    }
#if EXACT_POPOVER_ANCHOR
    struct dialog_anchor_list anchors = {};
    EACH (entry, self->names) {
        struct slot_id_option slot = node_numbers_id(numbers, entry->key);
        if (!slot.some)
            continue;
        struct slice_list around = native_tables_invocation_scope(_core, slot.value);
        struct size_option index = published_rows_index(rows, slot.value);
        if (!index.some)
            continue;
        dialog_anchors_put(
            &anchors, index.value,
            (struct u32_slice_option_x2_ref_slice_list_triple){entry->key, &entry->value, around});
    }
    SORT(&anchors, dialog_anchor_order);
    struct u32_slice_option_x2_ref_slice_list_triple_list named = {};
    EACH (anchor, anchors) {
        PUSH(&named, anchor->value);
    }
    struct u32_u32_pair_list anchored = anchors_resolve(named, dialogs_above, &p);
    EACH (pair, anchored) {
        struct dialog_part row = dialog_part_new(pair->first, pair->second, 5, 0, 0);
        publication_side(dialogs_side(SCENE_TABLE_DIALOG_PART), &tables->sides, &row);
    }
#endif
    return true;
}

// native.rs:823-842
bool native_has_dialog_prop(const struct properties_properties *props) {
    struct set *columns = properties_properties_carried(props);
    if (!columns)
        return false;
    const enum generated_prop_id keys[] = {
        GENERATED_PROP_ID_POPOVER,
        GENERATED_PROP_ID_POPOVERTARGET,
        GENERATED_PROP_ID_COMMANDFOR,
        GENERATED_PROP_ID_COMMAND,
        GENERATED_PROP_ID_CONTEXT_POPOVER,
#if EXACT_INVOKERS
        GENERATED_PROP_ID_ACCESSIBILITY_ACTIONS,
        GENERATED_PROP_ID_ACCESSIBILITY_DETAILS,
#endif
#if EXACT_INTEREST
        GENERATED_PROP_ID_INTERESTFOR,
#endif
    };
    for (size_t i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        if (columns->get(columns->self, keys[i]))
            return true;
    }
    return false;
}

// native.rs:844-853
static struct scene_delta_text_option native_close_id(const struct properties_properties *props) {
    struct set *columns = properties_properties_carried(props);
    if (!columns)
        return (struct scene_delta_text_option){};
    const struct columns_value *command = columns->get(columns->self, GENERATED_PROP_ID_COMMAND);
    const struct columns_value *id = columns->get(columns->self, GENERATED_PROP_ID_COMMANDFOR);
    if (command && id && command->kind == COLUMNS_VALUE_STR && id->kind == COLUMNS_VALUE_STR
        && slice_is(command->str.value, "close"))
        return (struct scene_delta_text_option){true, id->str};
    return (struct scene_delta_text_option){};
}

// The side of the gesture table, as `publication_insert` takes it with the row.
static const struct side *gesture_table_side(void) {
    EACH_SIDE(side)
    if (side->table == SCENE_TABLE_GESTURE)
        return side;
    UNREACHABLE("scene table without a side");
}

// native.rs:858-948
void native_record_gesture(struct scene_sides *sides, uint32_t node, const struct text_node *row,
                           const struct computed_style *style, const struct paint_inputs *paint,
                           struct presentation_presentation presentation) {
    struct slice spec = {};
    if (presentation.depth != 0) {
        if (presentation.photo)
            spec = TEXT("photo-transform()");
    } else {
        struct slice_option dataset = carried_owned_text(&row->properties, GENERATED_PROP_ID_DATASET);
        if (!dataset.some)
            return;
        struct slice_option gesture = presentation_gesture_spec(dataset.value);
        if (!gesture.some)
            return;
        spec = gesture.value;
    }
#if EXACT_MAC_SWIPES
    if (!presentation_swipes(spec))
        return;
#endif
    uint32_t mask = 0;
    float tx = 0, ty = 0;
    if (paint && paint->translate.some) {
        mask |= 1 << 0;
        tx = paint->translate.value.at[0];
        ty = paint->translate.value.at[1];
    }
    // The compiler refuses a second factor beside a gesture.
    float scale = 1.0f;
    if (paint && paint->scale.some) {
        mask |= 1 << 1;
        scale = paint->scale.value.at[0];
    }
    float rotate = 0;
    if (paint && paint->rotation.some) {
        struct f32_option degrees = presentation_planar_degrees(rotation_transform(paint->rotation.value));
        if (degrees.some) {
            mask |= 1 << 2;
            rotate = degrees.value;
        }
    }
    float opacity = 1.0f;
    if (paint && paint->opacity.some) {
        mask |= 1 << 3;
        opacity = paint->opacity.value;
    }
    float height = 0;
    if (style) {
        switch (style->height.kind) {
        case VALUE_STYLE_VALUE_LENGTH:
            mask |= 1 << 4;
            height = (float)style->height.length / 64.0f;
            break;
        case VALUE_STYLE_VALUE_POINTS:
            mask |= 1 << 4;
            height = bits_float(style->height.points);
            break;
        default:
            break;
        }
    }
    struct gesture gesture_row =
        gesture_new(node, mask, tx, ty, scale, rotate, opacity, height, presentation.depth);
    publication_insert(gesture_table_side(), sides, &gesture_row, spec);
}
#endif
