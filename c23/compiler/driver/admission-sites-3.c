// contract/cli/src/admission_sites.rs
#include "driver.h"

static bool source_map_resolve_refusals(const struct source_map *self, struct compile_error_list errors,
                                        struct compile_error_list *error);
static struct generated_style_id_option admission_sites_style_id_by_key(struct slice name);
static struct u16_option admission_sites_prop_id_by_key(struct slice name);
static struct compile_error admission_sites_refusal(struct slice id, struct syntax_span span,
                                                    struct slice message);
static void admission_sites_push_option(struct compile_error_list *errors, struct compile_error_option error);
static bool admission_sites_any_arm([[maybe_unused]] void *context, [[maybe_unused]] uint32_t index);
static bool admission_sites_loads_record(const struct plan *plan, const struct nodes_row *node);
static bool admission_sites_presses(const struct plan *plan, const struct nodes_row *node);

// admission_sites.rs:754-1180
bool source_map_check_host_support(const struct source_map *self, struct slice target,
                                   const struct plan *plan, struct compile_error_list *error) {
    const struct plan *full = plan;
    const struct source_map *map = self;
    const struct plan_source_map_pair *unpruned = source_map_unpruned(self);
    if (unpruned) {
        full = &unpruned->first;
        map = &unpruned->second;
    }
    const struct sites *sites = map->sites;
    struct compile_error_list errors = admission_sites_image_refusals(full, target, map);
    EXTEND(&errors, dials_refusals(full, target, map));
    admission_sites_push_option(&errors, refusals_reminder_refusal(full, target));
    admission_sites_push_option(&errors, refusals_map_user_refusal(full, target, map->sources));
    admission_sites_check_layout_and_press(full, target, map, &errors);
    admission_sites_push_option(&errors, admission_sites_route_result_refusal(full, target, sites));
    EXTEND(&errors, admission_sites_middle_ellipsis_refusals(full, target, map));
    EXTEND(&errors, share_refusals(full, target, map));
    admission_sites_check_node_features(full, target, map, &errors);

    EACH (option, refusals_option_refusals(full, target)) {
        struct syntax_span span = {};
        struct syntax_span_option import = module_targets_import(map->sources, option->first);
        if (import.some)
            span = import.value;
        PUSH(&errors,
             admission_sites_refusal(TEXT("contract-module-target-unsupported"), span, option->second));
    }
    if (sites->return_default.some && !slice_in(target, "ios", "macos"))
        PUSH(&errors, source_map_return_default_error(target, sites->return_default.value));
    if (sites->form_width.some)
        admission_sites_push_option(&errors, refusals_form_width_refusal(target, sites->form_width.value));
    if (sites->split_read.some && !refusals_can_read_split(target))
        PUSH(&errors,
             admission_sites_refusal(TEXT("route-split-target"), sites->split_read.value, PLAN_SPLIT_REMEDY));
    if (sites->pane_choice.some) {
        struct slice name = format("`{}`", sites->pane_choice.value.first);
        admission_sites_push_option(
            &errors, refusals_pane_choice_refusal(target, name, sites->pane_choice.value.second));
    }
    if (sites->list_selection.some && !refusals_can_select_rows(target))
        PUSH(&errors, refusals_list_selection_refusal(target, sites->list_selection.value));
    EACH (look, sites->list_looks)
        admission_sites_push_option(&errors, admission_sites_list_look_error(target, look->key, look->value));
    EACH (only, APPLE_ONLY) {
        struct syntax_span_option span = only->site(sites);
        if (span.some)
            admission_sites_push_option(&errors, apple_only_refusal(only, target, span.value));
    }
    if (sites->dialog_bind.some && !refusals_can_bind_dialog(target))
        PUSH(&errors, refusals_dialog_bind_refusal(target, sites->dialog_bind.value));
    if (sites->access_actions.some)
        admission_sites_push_option(&errors,
                                    refusals_access_actions_refusal(target, sites->access_actions.value));
    if (sites->slider_marks.some)
        admission_sites_push_option(&errors,
                                    refusals_suggestions_refusal(target, true, sites->slider_marks.value));
    if (sites->text_suggestions.some)
        admission_sites_push_option(
            &errors, refusals_suggestions_refusal(target, false, sites->text_suggestions.value));
    if (sites->text_language.some)
        admission_sites_push_option(&errors,
                                    refusals_text_language_refusal(target, sites->text_language.value));
    if (sites->scroll_clip_margin.some)
        admission_sites_push_option(
            &errors, refusals_scroll_clip_margin_refusal(target, sites->scroll_clip_margin.value));
    EXTEND(&errors, refusals_drag_file_refusals(target, sites));
    if (sites->max_zoom.some)
        admission_sites_push_option(&errors, refusals_max_zoom_refusal(target, sites->max_zoom.value));
    // A browser moves its own keyboard, so a shared editor needs no change there.
    if (sites->textarea_dismissal.some && !slice_in(target, "ios", "web"))
        PUSH(&errors,
             admission_sites_refusal(
                 TEXT("lower-attr-tag"), sites->textarea_dismissal.value,
                 format("`{}` cannot dismiss the keyboard by dragging a `textarea`. Omit "
                        "`keyboardDismissMode`. To dismiss explicitly, call `blur()` from a Done button.",
                        target)));
    if (sites->list_action.some)
        admission_sites_push_option(&errors, refusals_list_action_refusal(target, sites->list_action.value));
    if (sites->system_spacing.some)
        admission_sites_push_option(
            &errors, admission_sites_system_spacing_error(target, sites->system_spacing.value));
    if (slice_is(target, "web"))
        return source_map_resolve_refusals(self, errors, error);

    if (slice_in(target, "ios", "macos", "android")) {
        struct syntax_span_set found = {};
        EACH (share, sites->share_files) {
            uint32_t id = share->key.first;
            size_t pc = share->key.second;
            struct u8_list body = plan_code_at(full, plan_action(full, id)->body);
            struct bytecode_instruction_list ops = {};
            EACH (decoded, bytecode_instructions_of(body))
                if (decoded->ok)
                    PUSH(&ops, decoded->value);
            bool at_found = false;
            size_t at = 0;
            for (uint32_t i = 0; i < ops.count && !at_found; i++) {
                if (ops.at[i].pc == pc) {
                    at_found = true;
                    at = i;
                }
            }
            if (!(at_found && page_skips_command(full, ops, at, target))) {
                if (slice_is(target, "android"))
                    syntax_span_set_add(&found, share->value.first);
                else
                    EACH (span, share->value.second)
                        syntax_span_set_add(&found, *span);
            }
        }
        struct slice message =
            slice_is(target, "android")
                ? TEXT("`android` cannot share pictures or files yet. Share text with `text=` or a link with "
                       "`url=`, or share pictures only where the `canSharePictures` field of `exactPage()` "
                       "is true "
                       "and files only where `canShareFiles` is.")
                : format("`{}` cannot share files yet. Share them only where the `canShareFiles` field of "
                         "`exactPage()` is true. It is false here, even with `fs.read`. Share text with "
                         "`text=` or "
                         "a picture with `files=[\"#id\"]`.",
                         target);
        EACH (span, found)
            PUSH(&errors, admission_sites_refusal(TEXT("share-file-target"), *span, message));
    }
    if (sites->block_handles.some && !slice_in(target, "ios", "macos"))
        PUSH(&errors,
             admission_sites_refusal(
                 TEXT("lower-attr-tag"), sites->block_handles.value,
                 format("`{}` cannot draw Markdown block handles. Remove `-exact-block-handles` or target "
                        "web, iOS or macOS.",
                        target)));
    if (sites->pan_start.some) {
        struct slice instead = slice_in(target, "ios", "macos", "android")
                                   ? TEXT(" and put `pan` on a narrow box along that side")
                                   : TEXT("");
        PUSH(&errors,
             admission_sites_refusal(
                 TEXT("lower-attr-tag"), sites->pan_start.value,
                 format("`{}` cannot limit where a `pan` starts. Remove `-exact-pan-start`{}, or target web.",
                        target, instead)));
    }
    // The other hosts refuse every `pan`.
    bool switches = slice_in(target, "ios", "macos", "android");
    if (sites->pan_switch.some && switches)
        PUSH(&errors,
             admission_sites_refusal(
                 TEXT("lower-attr-tag"), sites->pan_switch.value,
                 format("`{}` cannot turn a `pan` off with a condition. Name one action in `pan=`, and draw "
                        "the content in a box without `pan` while the pan is off, or target web.",
                        target)));
    bool android = slice_is(target, "android");
    bool apple_atoms_here = sites->apple_atoms.some && android;
    if (apple_atoms_here)
        PUSH(&errors,
             admission_sites_refusal(
                 TEXT("lower-atom-field"), sites->apple_atoms.value,
                 TEXT("`android` draws inline atoms in a `text` that is not inside another, and not in a "
                      "`textarea`. Move the `text` out, or remove `atoms` and `atomFaces` to show the "
                      "source.")));
    if (slice_in(target, "ios", "macos", "android")) {
        // The atoms that Android refuses above are not refused again as undrawn.
        bool same =
            sites->undrawn_atoms.some == apple_atoms_here
            && (!apple_atoms_here || syntax_span_equal(sites->undrawn_atoms.value, sites->apple_atoms.value));
        if (sites->undrawn_atoms.some && !same)
            PUSH(&errors,
                 admission_sites_refusal(
                     TEXT("lower-atom-field"), sites->undrawn_atoms.value,
                     format("`{}` draws inline atoms only with `atomFaces`. Add it, with `[]` for no faces, "
                            "or remove `atoms` to show the source.",
                            target)));
    } else if (sites->atoms.some) {
        PUSH(
            &errors,
            admission_sites_refusal(
                TEXT("lower-atom-field"), sites->atoms.value,
                format("`{}` cannot draw inline atoms. Remove `atoms` and `atomFaces` to show the source, or "
                       "target web, iOS, macOS or Android.",
                       target)));
    }
    if (sites->input_decorations.some && slice_is(target, "ios"))
        PUSH(
            &errors,
            admission_sites_refusal(
                TEXT("lower-decoration-field"), sites->input_decorations.value,
                TEXT("`ios` paints `decorations` in a plain `textarea`, not in an `input`. Use a `textarea`, "
                     "or remove `decorations` to keep the plain field. The web and Android paint both.")));
    EACH (filter, sites->svg_filters) {
        if (!filter->value.count)
            continue;
        struct syntax_span span = filter->value.at[0];
        struct slice message =
            format("`{}` cannot draw SVG `{}`. Remove the inline filter and its references or "
                   "target web.",
                   target, filter->key);
        struct compile_error svg_error = admission_sites_refusal(TEXT("lower-svg-content"), span, message);
        struct related_location_list related = {};
        for (uint32_t i = 1; i < filter->value.count; i++) {
            struct related_location other = {
                .span = filter->value.at[i],
                .file = {},
                .note = format("Another use of `{}`.", filter->key),
            };
            PUSH(&related, other);
        }
        svg_error.related = related;
        PUSH(&errors, svg_error);
    }
    if (!collection_drags_tiles(target))
        EACH (span, sites->grid_reorder)
            PUSH(&errors, compile_error_from_lower_error(collection_grid_refusal(target, *span)));
    if (!android)
        EACH (span, sites->frame_sizing) {
            struct slice own =
                slice_in(target, "ios", "macos", "linux", "windows")
                    ? TEXT(" Without `height`, a document of the app already sets the height of its "
                           "`iframe` there.")
                    : TEXT("");
            PUSH(&errors,
                 admission_sites_refusal(
                     TEXT("lower-attr-tag"), *span,
                     format("`{}` does not support `frame-sizing`. Omit `frame-sizing` or target web or "
                            "Android.{}",
                            target, own)));
        }
    if (!slice_in(target, "ios", "macos"))
        EACH (span, sites->button_subtitles)
            PUSH(
                &errors,
                admission_sites_refusal(
                    TEXT("lower-button-style-attr"), *span,
                    format("`{}` shows the two `text`s of a native button on one line and cannot stack "
                           "them. Write one `text`, or a custom button (`appearance=\"none\"`) with both, or "
                           "target web, iOS or macOS.",
                           target)));
    bool plays_axes = slice_in(target, "android", "ios", "macos", "linux");
    if (sites->scale_pair.some && !plays_axes)
        PUSH(&errors,
             admission_sites_refusal(
                 TEXT("lower-keyframes"), sites->scale_pair.value,
                 format("`{}` cannot play two-factor `scale` keyframes. Use one factor for both axes or "
                        "target web, iOS, macOS, Android or Linux.",
                        target)));
    if (sites->transform.some && !slice_is(target, "web")) {
        struct syntax_span_slice_option_pair transform = sites->transform.value;
        struct slice drawn = transform.second.some ? format("`{}()` in `transform`", transform.second.value)
                                                   : TEXT("this `transform` list");
        PUSH(&errors,
             admission_sites_refusal(
                 TEXT("lower-attr-tag"), transform.first,
                 format("{} is drawn on the web only. For `{}`, use the `translate`, `rotate` and `scale` "
                        "properties, which `transition` and `keyframes` take by name, or target web.",
                        drawn, target)));
    }
    if (sites->backdrop.some)
        PUSH(&errors,
             admission_sites_refusal(
                 TEXT("lower-attr-tag"), sites->backdrop.value,
                 format("`{}` cannot paint a dialog's `::backdrop`. Omit the part or target web.", target)));
    if (!slice_is(target, "macos"))
        EACH (span, sites->alert_checkboxes)
            PUSH(&errors, admission_sites_alert_checkbox_refusal(target, *span));

    const struct event_field *detail =
        slice_event_field_map_get(sites->event_fields, TEXT("MouseEvent.detail"));
    if (detail && slice_in(target, "ios", "android")) {
        struct size_slice_pair_option unsupported = press_detail_unsupported(full, detail->actions, target);
        if (unsupported.some)
            PUSH(&errors, admission_sites_refusal(
                              TEXT("mouse-detail-target"), sites->nodes.at[unsupported.value.first].span,
                              format("On `{}` a native {} supplies no pointer count for `press`. Omit "
                                     "`MouseEvent.detail` here or use an ordinary button in the page.",
                                     target, unsupported.value.second)));
    }
    bool counts = slice_in(target, "macos", "ios", "android", "linux", "windows");
    if (detail && !counts)
        PUSH(&errors, admission_sites_refusal(
                          TEXT("mouse-detail-target"), detail->first,
                          format("`{}` cannot distinguish clicks from keyboard or assistive presses. Omit "
                                 "`MouseEvent.detail` or use a web or native window target.",
                                 target)));
    static const struct slice OFFSET_FIELDS[] = {TEXT("MouseEvent.offsetX"), TEXT("MouseEvent.offsetY")};
    for (size_t i = 0; i < 2; i++) {
        struct slice field = OFFSET_FIELDS[i];
        const struct event_field *read = slice_event_field_map_get(sites->event_fields, field);
        if (!read)
            continue;
        if (slice_in(target, "ios", "android")) {
            struct size_slice_pair_option unsupported = press_detail_unsupported(full, read->actions, target);
            if (unsupported.some)
                PUSH(&errors,
                     admission_sites_refusal(
                         TEXT("mouse-offset-target"), sites->nodes.at[unsupported.value.first].span,
                         format("On `{}` a native {} supplies no press point. Omit `{}` here or use an "
                                "ordinary button in the page.",
                                target, unsupported.value.second, field)));
        } else if (!counts) {
            PUSH(&errors,
                 admission_sites_refusal(
                     TEXT("mouse-offset-target"), read->first,
                     format("`{}` cannot locate a press within its element. Omit `{}` or use a web or native "
                            "window target.",
                            target, field)));
        }
    }
    const struct event_field *character =
        slice_event_field_map_get(sites->event_fields, TEXT("PointerEvent.characterRange"));
    if (character && !slice_in(target, "macos", "ios"))
        PUSH(&errors,
             admission_sites_refusal(
                 TEXT("character-range-target"), character->first,
                 format("`{}` does not report the character under the pointer. Omit `characterRange` or "
                        "target web, macOS or iOS.",
                        target)));
    for (uint32_t at = 0; at < plan->nodes.count; at++) {
        const struct nodes_row *node = &plan->nodes.at[at];
        bool image = node->node_type == GENERATED_NODE_TYPE_IMAGE;
        if (image && admission_sites_loads_record(plan, node))
            PUSH(&errors,
                 admission_sites_refusal(
                     TEXT("image-load-target"), sites->nodes.at[at].span,
                     format("`{}` does not report the size of a loaded image. Omit the `ImageLoadEvent` "
                            "parameter of its `load` action or target web.",
                            target)));
    }
    const struct event_field *within =
        slice_event_field_map_get(sites->event_fields, TEXT("FocusEvent.within"));
    if (within && !slice_in(target, "android", "linux"))
        PUSH(
            &errors,
            admission_sites_refusal(
                TEXT("focus-within-target"), within->first,
                format("`{}` does not say whether the other element of a focus move is inside the listener. "
                       "Comparing whole events also reads `FocusEvent.within`. Target web, Android or Linux. "
                       "On macOS you can compare the `relatedTarget` of `blur` or `focusout`, and on every "
                       "host the `target` of `focus`.",
                       target)));
    if (sites->section_reorder.some)
        admission_sites_push_option(
            &errors, admission_sites_section_reorder_error(target, sites->section_reorder.value));
    if (sites->interest.some && !slice_in(target, "macos", "linux", "windows"))
        PUSH(&errors,
             admission_sites_refusal(
                 TEXT("lower-attr-tag"), sites->interest.value,
                 format("`interestfor` needs hover and keyboard tooltip presentation on `{}`. Use "
                        "`aria-describedby` for help text or an explicit `showPopover` on hosts with "
                        "popovers.",
                        target)));

    // The focus events of a non-field control (a form observes its fields instead).
    if (!slice_is(target, "macos")) {
        bool focus_handlers = false;
        EACH (handler, plan->handlers)
            if (handler->event == EVENT_KIND_FOCUSIN || handler->event == EVENT_KIND_FOCUSOUT) {
                focus_handlers = true;
                break;
            }
        if (focus_handlers) {
            struct component_cache cache = {};
            struct mounts_mounts mounts = mounts_mounts_new(plan, &cache);
            struct u32_set owners = {};
            struct u32_set forms = {};
            for (uint32_t index = 0; index < plan->nodes.count; index++) {
                const struct nodes_row *node = &plan->nodes.at[index];
                // A form can observe its fields even when it also has a submit button.
                if (node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT) {
                    EACH (ancestor, mounts_mounts_ancestors(&mounts, node))
                        u32_set_add(&forms, *ancestor);
                    continue;
                }
                struct generated_node_type_option kind = generated_node_type_from_wire(node->node_type);
                bool control = kind.some
                               && (kind.value == GENERATED_NODE_TYPE_CONTROL
                                   || kind.value == GENERATED_NODE_TYPE_PRESSABLE);
                if (!(control || style_selection_binds_focus_or_link(plan, node)
                      || admission_sites_presses(plan, node)))
                    continue;
                // A shared child can bubble to each call site, including slot fills.
                u32_set_add(&owners, index);
                EACH (ancestor, mounts_mounts_ancestors(&mounts, node))
                    u32_set_add(&owners, *ancestor);
            }
            for (uint32_t i = 0; i < owners.count; i++) {
                uint32_t owner = owners.at[i];
                if (u32_set_has(forms, owner))
                    continue;
                EACH (id, handlers_range_iter(plan_node(plan, owner).handlers)) {
                    enum event_kind event = plan_handler(plan, *id)->event;
                    struct slice name;
                    if (event == EVENT_KIND_FOCUSIN)
                        name = TEXT("focusin");
                    else if (event == EVENT_KIND_FOCUSOUT)
                        name = TEXT("focusout");
                    else
                        continue;
                    struct syntax_span_option span = {};
                    struct slice_syntax_span_pair_option handler_source =
                        source_map_handler_source(self, owner, event);
                    if (handler_source.some) {
                        span = (struct syntax_span_option){true, handler_source.value.second};
                    } else {
                        struct slice_syntax_span_syntax_span_pair_pair_option located =
                            source_map_node(self, owner);
                        if (located.some)
                            span = (struct syntax_span_option){true, located.value.second.first};
                    }
                    if (span.some)
                        PUSH(&errors,
                             admission_sites_refusal(
                                 TEXT("lower-attr-tag"), span.value,
                                 format("`{}` cannot deliver `{}` from a non-field control. Select the pane "
                                        "explicitly with `press` or target macOS or web.",
                                        target, name)));
                }
            }
        }
    }
    return source_map_resolve_refusals(self, errors, error);
}

// admission_sites.rs:1182-1190
static bool source_map_resolve_refusals(const struct source_map *self, struct compile_error_list errors,
                                        struct compile_error_list *error) {
    if (!errors.count)
        return true;
    struct compile_error_list resolved = {};
    EACH (e, errors)
        PUSH(&resolved, sources_sources_resolve(self->sources, *e));
    *error = resolved;
    return false;
}

// admission_sites.rs:1194-1200
struct slice_syntax_span_pair_option source_map_named_binding_source(const struct source_map *self,
                                                                     size_t index, struct slice name) {
    enum binding_kind kind = BINDING_KIND_STYLE;
    uint16_t id = 0;
    struct generated_style_id_option style = admission_sites_style_id_by_key(name);
    if (style.some) {
        id = (uint16_t)style.value;
    } else {
        struct u16_option prop = admission_sites_prop_id_by_key(name);
        if (!prop.some)
            return (struct slice_syntax_span_pair_option){};
        kind = BINDING_KIND_PROP;
        id = prop.value;
    }
    struct slice_syntax_span_pair_option found = source_map_binding_source(self, index, kind, id);
    if (found.some)
        return found;
    struct slice_syntax_span_syntax_span_pair_pair_option node = source_map_node(self, index);
    if (!node.some)
        return (struct slice_syntax_span_pair_option){};
    return (struct slice_syntax_span_pair_option){
        .some = true,
        .value = {.first = node.value.first, .second = node.value.second.first},
    };
}

// admission_sites.rs:1276-1297
struct slice_syntax_span_pair_set source_map_call_sites(
    const struct source_map *self, const struct plan *plan, struct u32_list actions,
    bool (*matches)(void *context, struct bytecode_instruction, struct str_id), void *context) {
    struct slice_syntax_span_pair_set sites = {};
    EACH (id, actions) {
        struct u8_list body = plan_code_at(plan, plan_action(plan, *id)->body);
        EACH (decoded, bytecode_instructions_of(body)) {
            if (!decoded->ok)
                continue;
            struct bytecode_instruction op = decoded->value;
            uint64_t name;
            if (op.op == OPCODE_COMMAND)
                name = op.args.at[0];
            else if (op.op == OPCODE_SEND)
                name = op.args.at[1];
            else
                continue;
            if (!matches(context, op, (struct str_id){(uint32_t)name}))
                continue;
            struct slice_syntax_span_pair_option command = source_map_command(self, *id, op.pc);
            if (command.some)
                slice_syntax_span_pair_set_add(&sites, command.value);
        }
    }
    return sites;
}

// admission_sites.rs:1377-1383
static struct generated_style_id_option admission_sites_style_id_by_key(struct slice name) {
    struct slice kebab = slice_replace(name, TEXT("_"), TEXT("-"));
    EACH (id, GENERATED_STYLE_ID_ALL) {
        struct slice text = generated_style_id_name(*id);
        struct slice trimmed = text;
        while (trimmed.length && trimmed.at[0] == '-')
            trimmed = slice_from(trimmed, 1);
        if (slice_equal(text, name) || slice_equal(text, kebab) || slice_equal(trimmed, kebab))
            return (struct generated_style_id_option){true, *id};
    }
    return (struct generated_style_id_option){};
}

// admission_sites.rs:1385-1390
static struct u16_option admission_sites_prop_id_by_key(struct slice name) {
    EACH (id, GENERATED_PROP_ID_ALL)
        if (slice_equal_ignore_case(generated_prop_id_name(*id), name))
            return (struct u16_option){true, (uint16_t)*id};
    return (struct u16_option){};
}

// The refusal of the lowering pass, with its stable id.
static struct compile_error admission_sites_refusal(struct slice id, struct syntax_span span,
                                                    struct slice message) {
    return compile_error_from_lower_error((struct lower_error){id, message, span});
}

static void admission_sites_push_option(struct compile_error_list *errors,
                                        struct compile_error_option error) {
    if (error.some)
        PUSH(errors, error.value);
}

// A closure that accepts every arm of a choice.
static bool admission_sites_any_arm([[maybe_unused]] void *context, [[maybe_unused]] uint32_t index) {
    return true;
}

// Whether a `load` action of the node reads the size of the image.
static bool admission_sites_loads_record(const struct plan *plan, const struct nodes_row *node) {
    EACH (id, handlers_range_iter(node->handlers)) {
        const struct handlers_row *h = plan_handler(plan, *id);
        if (h->event != EVENT_KIND_LOAD)
            continue;
        struct handlers_row_ref_list once = {};
        PUSH(&once, h);
        if (plan_takes_record(plan, once, 0, admission_sites_any_arm, NULL))
            return true;
    }
    return false;
}

static bool admission_sites_presses(const struct plan *plan, const struct nodes_row *node) {
    EACH (id, handlers_range_iter(node->handlers))
        if (plan_handler(plan, *id)->event == EVENT_KIND_PRESS)
            return true;
    return false;
}
