// engine/core-engine/src/host_commands.rs
#include "core-engine.h"
#include "publisher.h"

static bool core_engine_core_engine_reveal_insets(struct core_engine_core_engine *self,
                                                  struct slot_id target);

struct command_entry {
    struct slice id;
    struct command_target target;
    bool covered;
};
LIST(command_entry_list, struct command_entry);

// The command targets of the page, made at first use as the Rust `OnceCell` is.
struct command_targets_once {
    bool ready;
    struct slice_command_target_map map;
};

// Whether the node is inert in the page's current scene.
static bool command_covered(struct core_engine_core_engine *self, uint32_t node) {
#if EXACT_NATIVE
    return snapshot_snapshot_inert(producer_snapshot(&self->view.scene), node);
#else
    return snapshot_snapshot_inert(publisher_snapshot(&self->view.scene), node);
#endif
}

static int by_covered(void *context, const void *a, const void *b) {
    (void)context;
    const struct command_entry *x = a, *y = b;
    return (int)x->covered - (int)y->covered;
}

// host_commands.rs:778-808
// Whether the inline axis of the nearest scroll container starts at the right.
static bool core_engine_core_engine_reveal_insets(struct core_engine_core_engine *self,
                                                  struct slot_id target) {
    // Read only the target and its scroll ancestors, from the same scene as the command.
    bool rtl_known = false;
    bool rtl = false;
    if (!self->session.some)
        return false;
    const struct core_session *core = state_session_core(&self->session.value);
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct slot_id_option current = {true, target};
    struct i32_x4 zero = {};
    while (current.some) {
        struct slot_id slot = current.value;
        struct layout_output_option layout = core_session_layout_output(core, slot);
        if (!layout.some)
            break;
        current = layout.value.parent;
        bool margin = slot_id_equal(slot, target);
        if (!margin) {
            struct scene_kind_sites_site_pair_option site =
                publication_sites_site(&self->view.sites, core, slot);
            if (!(site.some && site.value.first == SCENE_KIND_SCROLL))
                continue;
        }
        if (!margin && !rtl_known) {
            rtl_known = true;
            rtl = layout.value.direction == VALUE_DIRECTION_RTL;
        }
        struct i32_x4 edges = native_tables_scroll_edges(core, slot, margin);
        if (!i32_x4_equal(&edges, &zero)) {
            struct u32_option node = node_numbers_held(&self->view.numbers, slot);
            if (!node.some)
                node = reader_projection_number(&reader, slot);
            if (node.some) {
                struct host_command command = {.kind = HOST_COMMAND_REVEAL_INSETS,
                                               .reveal_insets = {node.value, edges}};
                PUSH(&self->window.resolved_host_commands, command);
            }
        }
    }
    return rtl_known && rtl;
}

// host_commands.rs:812-836
// Keep the first mounted match that nothing covers: a screen or tab under the open one
// stays mounted. A match is unique if no other one is as much in the open.
struct slice_command_target_map core_engine_core_engine_command_targets(
    struct core_engine_core_engine *self) {
    struct slice_command_target_map targets = {};
    if (!self->session.some)
        return targets;
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct command_entry_list mounted = {};
    struct slot_id_list slots = core_engine_core_engine_mounted_slots(self, &reader);
    EACH (slot, slots) {
        struct text_node_option row = reader_projection_get(&reader, *slot);
        if (!row.some)
            continue;
        struct slice_option id = {};
        struct core_fault error = {};
        if (!properties_properties_owned(&row.value.properties, STRING_PROPERTY_ID, &id, &error) || !id.some)
            continue;
        struct u32_option node = node_numbers_held(&self->view.numbers, *slot);
        if (!node.some)
            node = reader_projection_number(&reader, *slot);
        if (!node.some)
            continue;
        struct command_target target = {node.value, *slot, true};
        PUSH(&mounted, ((struct command_entry){id.value, target, command_covered(self, node.value)}));
    }
    SORT_WITH(&mounted, by_covered, nullptr);
    EACH (entry, mounted) {
        bool fresh = false;
        struct command_target *target = slice_command_target_map_entry(&targets, entry->id, &fresh);
        if (fresh)
            *target = entry->target;
        else
            target->unique = target->unique && command_covered(self, target->node) != entry->covered;
    }
    return targets;
}

#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_LEVEL
// host_commands.rs:851-865
void core_engine_core_engine_named_elements(struct core_engine_core_engine *self, struct slice id,
                                            void (*each)(void *context, uint32_t), void *context) {
    if (!self->session.some)
        return;
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct slot_id_list slots = core_engine_core_engine_mounted_slots(self, &reader);
    EACH (slot, slots) {
        struct text_node_option row = reader_projection_get(&reader, *slot);
        struct scene_delta_text_option own = {};
        if (row.some)
            own = properties_properties_string(&row.value.properties, STRING_PROPERTY_ID);
        if (own.some && slice_equal(own.value.value, id)) {
            struct u32_option node = node_numbers_held(&self->view.numbers, *slot);
            if (!node.some)
                node = reader_projection_number(&reader, *slot);
            if (node.some)
                each(context, node.value);
        }
    }
}
#endif

// The target of this id, from the page's targets, made at first use.
static const struct command_target *command_target_of(struct core_engine_core_engine *self,
                                                      struct command_targets_once *once, struct slice id) {
    if (!once->ready) {
        once->map = core_engine_core_engine_command_targets(self);
        once->ready = true;
    }
    return slice_command_target_map_get(once->map, id);
}

// The node of the command target with this id, if the page has one.
static struct u32_option command_node_of(struct core_engine_core_engine *self,
                                         struct command_targets_once *once, struct slice id) {
    const struct command_target *target = command_target_of(self, once, id);
    return target ? (struct u32_option){true, target->node} : (struct u32_option){};
}

#if EXACT_NATIVE && EXACT_ANDROID_FRAMES
// `id.parse::<u32>().ok()`: an optional `+`, then decimal digits whose value fits in a u32.
static struct u32_option frame_node_number(struct slice text) {
    uint32_t i = 0;
    if (i < text.length && text.at[i] == '+')
        i++;
    if (i == text.length)
        return (struct u32_option){};
    uint64_t value = 0;
    for (; i < text.length; i++) {
        uint32_t digit = (unsigned char)text.at[i];
        if (!is_ascii_digit(digit))
            return (struct u32_option){};
        value = value * 10 + (digit - '0');
        if (value > UINT32_MAX)
            return (struct u32_option){};
    }
    return (struct u32_option){true, (uint32_t)value};
}

static const struct side *web_view_source_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_WEB_VIEW_SOURCE)
            return side;
    }
    UNREACHABLE("WebViewSource side");
}
#endif

// host_commands.rs:881-1033
void core_engine_core_engine_resolve_host_commands(struct core_engine_core_engine *self) {
    core_engine_core_engine_collect_host_commands(self, (struct slot_id_option){});
#if EXACT_LATER_ROWS
    // A command can name a row that the host does not have yet.
    if (producer_waits(&self->view.scene) && self->window.pending_host_commands.count != 0) {
        producer_hurry(&self->view.scene);
        return;
    }
#endif
    struct host_command_slice_reveal_target_list pending = TAKE(&self->window.pending_host_commands);
#if EXACT_MOTION_RESULTS
    struct u32_u32_pair_list motions = {};
#endif
    struct command_targets_once targets = {};
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    struct u32_option ticket = {};
#endif
    EACH (cmd, pending) {
        struct host_command command = {};
        bool some = false;
        switch (cmd->kind) {
        case HOST_COMMAND_SLICE_REVEAL_TARGET_SET_SCHEME:
            command = (struct host_command){.kind = HOST_COMMAND_SET_SCHEME, .set_scheme = cmd->set_scheme};
            some = true;
            break;
#if EXACT_NATIVE && (EXACT_ANDROID_FRAMES || EXACT_DOCUMENT_COMMANDS)
        case HOST_COMMAND_SLICE_REVEAL_TARGET_FRAME: {
            struct u32_option n = {};
#if EXACT_ANDROID_FRAMES
            if (cmd->frame.second.kind == FRAME_COMMAND_REPLY) {
                n = frame_node_number(cmd->frame.first);
                if (n.some
                    && !snapshot_snapshot_row(web_view_source_side(), producer_snapshot(&self->view.scene),
                                              n.value))
                    n = (struct u32_option){};
            } else
#endif
                n = command_node_of(self, &targets, cmd->frame.first);
            if (n.some) {
                command =
                    (struct host_command){.kind = HOST_COMMAND_FRAME, .frame = {n.value, cmd->frame.second}};
                some = true;
            }
            break;
        }
#endif
        case HOST_COMMAND_SLICE_REVEAL_TARGET_FOCUS: {
            struct u32_option n = command_node_of(self, &targets, cmd->focus);
            command = (struct host_command){.kind = HOST_COMMAND_FOCUS, .focus = n.value};
            some = n.some;
            break;
        }
        case HOST_COMMAND_SLICE_REVEAL_TARGET_SELECT_TEXT: {
            struct u32_option n = command_node_of(self, &targets, cmd->select_text);
            command = (struct host_command){.kind = HOST_COMMAND_SELECT_TEXT, .select_text = n.value};
            some = n.some;
            break;
        }
        case HOST_COMMAND_SLICE_REVEAL_TARGET_REPLACE_TEXT: {
            struct u32_option n = command_node_of(self, &targets, cmd->replace_text.first);
            command = (struct host_command){.kind = HOST_COMMAND_REPLACE_TEXT,
                                            .replace_text = {n.value, cmd->replace_text.second}};
            some = n.some;
            break;
        }
        case HOST_COMMAND_SLICE_REVEAL_TARGET_FORMAT: {
            struct u32_option n = command_node_of(self, &targets, cmd->format.first);
            command =
                (struct host_command){.kind = HOST_COMMAND_FORMAT, .format = {n.value, cmd->format.second}};
            some = n.some;
            break;
        }
        case HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_RANGE: {
            struct text_range range = *cmd->text_range.second;
#if EXACT_NATIVE
            const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
#else
            const struct snapshot_snapshot *scene = publisher_snapshot(&self->view.scene);
#endif
            struct u32_option n = command_node_of(self, &targets, cmd->text_range.first);
            struct u32_u32_pair_option found = {};
            if (n.some) {
                const struct scene_item *item = snapshot_snapshot_item(scene, n.value);
                if (item)
                    found = (struct u32_u32_pair_option){true, {n.value, item->node.generation}};
            }
            // No node has the number 0, so the host finds no field and says so.
            if (!found.some && text_range_ticket(&range) != 0)
                found = (struct u32_u32_pair_option){true, {0, 0}};
            if (found.some) {
                range.generation = found.value.second;
                range.revision = scene->header.revision;
                command = (struct host_command){.kind = HOST_COMMAND_TEXT_RANGE,
                                                .text_range = {found.value.first, BOX(range)}};
                some = true;
            }
            break;
        }
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
        case HOST_COMMAND_SLICE_REVEAL_TARGET_COMMIT_RANGE:
            command =
                (struct host_command){.kind = HOST_COMMAND_COMMIT_RANGE, .commit_range = cmd->commit_range};
            some = true;
            break;
#endif
        case HOST_COMMAND_SLICE_REVEAL_TARGET_REMOVE_ALL_RANGES:
            command = (struct host_command){.kind = HOST_COMMAND_REMOVE_ALL_RANGES};
            some = true;
            break;
        case HOST_COMMAND_SLICE_REVEAL_TARGET_BLUR:
            command = (struct host_command){.kind = HOST_COMMAND_BLUR};
            some = true;
            break;
#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
        case HOST_COMMAND_SLICE_REVEAL_TARGET_BLUR_BEFORE_MODAL: {
            struct u32_option n = command_node_of(self, &targets, cmd->blur_before_modal);
            command = n.some ? (struct host_command){.kind = HOST_COMMAND_BLUR_BEFORE_MODAL,
                                                     .blur_before_modal = n.value}
                             : (struct host_command){.kind = HOST_COMMAND_BLUR};
            some = true;
            break;
        }
#endif
#if EXACT_FIELD_COMMANDS
        case HOST_COMMAND_SLICE_REVEAL_TARGET_BLUR_FIELD: {
            struct u32_option n = command_node_of(self, &targets, cmd->blur_field);
            command = (struct host_command){.kind = HOST_COMMAND_BLUR_FIELD, .blur_field = n.value};
            some = n.some;
            break;
        }
#endif
        case HOST_COMMAND_SLICE_REVEAL_TARGET_FOCUS_WINDOW:
            command = (struct host_command){.kind = HOST_COMMAND_FOCUS_WINDOW};
            some = true;
            break;
        case HOST_COMMAND_SLICE_REVEAL_TARGET_HIDE_WINDOW:
            command = (struct host_command){.kind = HOST_COMMAND_HIDE_WINDOW};
            some = true;
            break;
        case HOST_COMMAND_SLICE_REVEAL_TARGET_CLOSE_WINDOW:
            command = (struct host_command){.kind = HOST_COMMAND_CLOSE_WINDOW};
            some = true;
            break;
        case HOST_COMMAND_SLICE_REVEAL_TARGET_SET_WINDOW_OPACITY:
            command = (struct host_command){.kind = HOST_COMMAND_SET_WINDOW_OPACITY,
                                            .set_window_opacity = cmd->set_window_opacity};
            some = true;
            break;
        case HOST_COMMAND_SLICE_REVEAL_TARGET_SET_PAGE_ZOOM:
            command = (struct host_command){.kind = HOST_COMMAND_SET_PAGE_ZOOM,
                                            .set_page_zoom = cmd->set_page_zoom};
            some = true;
            break;
        case HOST_COMMAND_SLICE_REVEAL_TARGET_FULLSCREEN:
            command = (struct host_command){.kind = HOST_COMMAND_FULLSCREEN, .fullscreen = cmd->fullscreen};
            some = true;
            break;
        case HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL_INSETS:
            UNREACHABLE("insets resolve after projection");
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
        case HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL_TICKET:
            if (cmd->reveal_ticket.second == TICKET_TARGET_MISSING) {
                command =
                    (struct host_command){.kind = HOST_COMMAND_REVEAL_TICKET,
                                          .reveal_ticket = {cmd->reveal_ticket.first, TICKET_TARGET_MISSING}};
                some = true;
            } else {
                ticket = (struct u32_option){true, cmd->reveal_ticket.first};
            }
            break;
#endif
        case HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL: {
            struct u32_option node = {};
            struct slot_id slot = {};
            if (cmd->reveal.first.kind == REVEAL_TARGET_ELEMENT) {
                const struct command_target *target =
                    command_target_of(self, &targets, cmd->reveal.first.element);
                if (target) {
                    node = (struct u32_option){true, target->node};
                    slot = target->slot;
                }
#if EXACT_APPLE && EXACT_CORE_DYNAMIC
                if (!node.some || command_covered(self, node.value))
                    self->window.missed_reveal = (struct slice_option){true, cmd->reveal.first.element};
#endif
            } else if (self->session.some) {
                struct reader_projection reader = state_session_reader(&self->session.value);
                if (reader_projection_get(&reader, cmd->reveal.first.row).some) {
                    struct u32_option found = node_numbers_held(&self->view.numbers, cmd->reveal.first.row);
                    if (!found.some)
                        found = reader_projection_number(&reader, cmd->reveal.first.row);
                    if (found.some) {
                        node = found;
                        slot = cmd->reveal.first.row;
                    }
                }
            }
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
            struct u32_option taken = TAKE(&ticket);
            if (taken.some) {
                enum ticket_target found = TICKET_TARGET_MISSING;
                if (node.some) {
                    found = TICKET_TARGET_SHOWN;
                    if (!self->session.some)
                        UNREACHABLE("open session");
                    state_session_aim_reveal(&self->session.value, taken.value, (struct slot_id_option){});
                }
                PUSH(&self->window.resolved_host_commands,
                     ((struct host_command){.kind = HOST_COMMAND_REVEAL_TICKET,
                                            .reveal_ticket = {taken.value, found}}));
            }
#endif
            if (!node.some)
                break;
            struct reveal_position position = cmd->reveal.second;
            // Hosts align the left edge at the start.
            if (position.kind == REVEAL_POSITION_ALIGN && core_engine_core_engine_reveal_insets(self, slot)
                && position.align.inline_ != 3)
                position.align.inline_ = (uint8_t)(2 - position.align.inline_);
            command = (struct host_command){.kind = HOST_COMMAND_REVEAL, .reveal = {node.value, position}};
            some = true;
            break;
        }
        case HOST_COMMAND_SLICE_REVEAL_TARGET_SHARE: {
            // A refused request still occupies its place in the ordered drain.
            struct share_request_u32 *share = nullptr;
            if (cmd->share) {
                struct u32_list pictures = {};
                bool resolved = true;
                EACH (id, cmd->share->pictures) {
                    const struct command_target *target = command_target_of(self, &targets, *id);
                    if (!target || !target->unique) {
                        resolved = false;
                        break;
                    }
                    PUSH(&pictures, target->node);
                }
                if (resolved)
#if !EXACT_CORE_PRODUCT || EXACT_SHARE_HTML
                    share = BOX((struct share_request_u32){cmd->share->origin, cmd->share->title,
                                                           cmd->share->text, cmd->share->url, pictures,
                                                           cmd->share->html});
#else
                    share = BOX((struct share_request_u32){cmd->share->origin, cmd->share->title,
                                                           cmd->share->text, cmd->share->url, pictures});
#endif
            }
            command = (struct host_command){.kind = HOST_COMMAND_SHARE, .share = share};
            some = true;
            break;
        }
        case HOST_COMMAND_SLICE_REVEAL_TARGET_SCROLL_BY: {
            struct u32_option n = command_node_of(self, &targets, cmd->scroll_by.first);
            command = (struct host_command){.kind = HOST_COMMAND_SCROLL_BY,
                                            .scroll_by = {n.value, cmd->scroll_by.second}};
            some = n.some;
            break;
        }
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_MEDIA_SEEK
        case HOST_COMMAND_SLICE_REVEAL_TARGET_SEEK_MEDIA: {
            struct u32_option n = command_node_of(self, &targets, cmd->seek_media.first);
            command = (struct host_command){.kind = HOST_COMMAND_SEEK_MEDIA,
                                            .seek_media = {n.value, cmd->seek_media.second}};
            some = n.some;
            break;
        }
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
        case HOST_COMMAND_SLICE_REVEAL_TARGET_FLOAT_VIDEO:
            if (!cmd->float_video.some) {
                command = (struct host_command){.kind = HOST_COMMAND_FLOAT_VIDEO};
                some = true;
                break;
            }
            {
                const struct command_target *target =
                    command_target_of(self, &targets, cmd->float_video.value);
                if (target && target->unique) {
                    command = (struct host_command){.kind = HOST_COMMAND_FLOAT_VIDEO,
                                                    .float_video = {true, target->node}};
                    some = true;
                }
            }
            break;
#endif
        case HOST_COMMAND_SLICE_REVEAL_TARGET_OPEN_URL:
            command = (struct host_command){.kind = HOST_COMMAND_OPEN_URL, .open_url = cmd->open_url};
            some = true;
            break;
#if EXACT_MAC_TEXT_EXPORT
        case HOST_COMMAND_SLICE_REVEAL_TARGET_TEXT_EXPORT:
            command = (struct host_command){.kind = HOST_COMMAND_TEXT_EXPORT,
                                            .text_export = {cmd->text_export.first, cmd->text_export.second}};
            some = true;
            break;
#endif
#if EXACT_MOTION_TRANSACTION
        case HOST_COMMAND_SLICE_REVEAL_TARGET_STILL_TRANSITIONS:
            command = (struct host_command){.kind = HOST_COMMAND_STILL_TRANSITIONS};
            some = true;
            break;
#endif
#if EXACT_MOTION_RESULTS
        case HOST_COMMAND_SLICE_REVEAL_TARGET_AWAIT_MOTION: {
            const struct command_target *target = command_target_of(self, &targets, cmd->await_motion.second);
            uint32_t node = target && target->unique ? target->node : 0;
            PUSH(&motions, ((struct u32_u32_pair){cmd->await_motion.first, node}));
            command = (struct host_command){.kind = HOST_COMMAND_AWAIT_MOTION,
                                            .await_motion = {cmd->await_motion.first, node}};
            some = true;
            break;
        }
#endif
        }
        if (some)
            PUSH(&self->window.resolved_host_commands, command);
    }
#if EXACT_MOTION_RESULTS
    core_engine_core_engine_await_motions(self, motions);
#endif
}
