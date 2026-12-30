// engine/core-plan/src/lib.rs
#include "check-profile.h"

#define RANGE_FRAMES (EXACT_RANGE_FRAMES || !EXACT_CORE_PRODUCT)

static struct support_lower_option found_metadata(void) {
    return (struct support_lower_option){true, {.kind = SUPPORT_LOWER_METADATA}};
}

static struct support_lower_option metadata_if(bool enabled) {
    return enabled ? found_metadata() : (struct support_lower_option){};
}

static bool event_key_listed(struct event_kind_slice_pair_list list, struct slice key) {
    EACH (row, list) {
        if (slice_equal(row->second, key))
            return true;
    }
    return false;
}

// lib.rs:797-803
const struct column_link *core_plan_links_selected_columns(const struct core_plan_links *self) {
    return self->columns;
}

// lib.rs:835-837
bool core_plan_links_uikit_scene(struct core_plan_links self) {
    return native_tables_uikit_scene(core_plan_links_admission_host(self), self.style_column);
}

// lib.rs:840-842
bool core_plan_links_closes_by_intent(struct core_plan_links self) {
    return core_plan_links_uikit_scene(self)
           || admission_host_presenter(core_plan_links_admission_host(self)) == ADMISSION_HOST_ANDROID_CANVAS;
}

// lib.rs:844-851
enum admission_host core_plan_links_admission_host([[maybe_unused]] struct core_plan_links self) {
    // The test runner can select UIKit without a presenter. Linux can select GTK.
#if !EXACT_CORE_PRODUCT || !EXACT_NATIVE || EXACT_LINUX
    if (self.native && self.native->host.some)
        return self.native->host.value;
#endif
    return ADMISSION_HOST_CURRENT;
}

// lib.rs:853-855
struct support_lower_option core_plan_links_lookup(struct core_plan_links self, struct slice arg1) {
    return core_plan_links_target_lookup(self, core_plan_links_admission_host(self), arg1);
}

// lib.rs:857-861
bool core_plan_links_preview(const struct core_plan_links *self, enum admission_host host) {
    return !EXACT_CORE_PRODUCT && host == ADMISSION_HOST_PORTABLE && self->native && self->native->preview;
}

// lib.rs:863-1063, the filter of the lookup: the rules a host refuses for a key it lowers.
static bool rule_fits(const struct support_lower *rule, struct slice key, const struct core_plan_links *self,
                      enum admission_host host, bool uikit, bool appkit, bool canvas_styles, bool terminal,
                      bool spacing) {
    bool writing_mode =
        rule->kind == SUPPORT_LOWER_STYLE && style_prop_id_equal(rule->style, STYLE_PROP_ID_WRITING_MODE);
    bool filter = rule->kind == SUPPORT_LOWER_PAINT && rule->paint == GENERATED_STYLE_ID_FILTER;
    bool text_shadow = rule->kind == SUPPORT_LOWER_PAINT && rule->paint == GENERATED_STYLE_ID_TEXT_SHADOW;
    bool caret_color = rule->kind == SUPPORT_LOWER_PAINT && rule->paint == GENERATED_STYLE_ID_CARET_COLOR;
    bool scroll_spacing = rule->kind == SUPPORT_LOWER_STYLE && style_prop_id_scroll_spacing(rule->style);
    bool rotate = slice_in(key, "style.rotate", "style.rotate_axis");
    bool canvas_rule = canvas_styles || (host == ADMISSION_HOST_GTK && rotate)
                       || !slice_in(key, "style.rotate", "style.rotate_axis", "style.background_image",
                                    "style.layout_transition");
    bool vertical = !writing_mode || (self->native && self->native->vertical_text);
    // A terminal cell has one size.
    bool fits_terminal = !terminal || !slice_is(key, "style.fit");
    bool filter_ok = host == ADMISSION_HOST_UI_KIT || host == ADMISSION_HOST_ANDROID_CANVAS || !filter;
    bool text_shadow_ok = host == ADMISSION_HOST_UI_KIT || !text_shadow;
    bool spacing_ok = host != ADMISSION_HOST_PORTABLE || uikit || spacing || !scroll_spacing;
    bool caret_ok =
        appkit || host == ADMISSION_HOST_GTK || host == ADMISSION_HOST_ANDROID_CANVAS || !caret_color;
    return canvas_rule && vertical && fits_terminal && filter_ok && text_shadow_ok && spacing_ok && caret_ok;
}

// The commands that the host answers by name; the rest of the names are refused.
static bool host_command_admitted(struct slice key, enum admission_host host, bool apple, bool appkit,
                                  bool preview, bool authored) {
    bool android = host == ADMISSION_HOST_ANDROID_CANVAS;
    if (slice_is(key, "command.saveFile.text"))
        return appkit && MAC_TEXT_EXPORT;
    if (slice_is(key, "command.fastSeek"))
        return (apple && AUDIO_REPORTS) || (SEEK_ROWS && android);
    if (slice_is(key, "command.motion"))
        return MOTION_ROWS && android;
    if (slice_is(key, "command.motion.then"))
        return MOTION_RESULTS;
    if (slice_in(key, "command.requestPictureInPicture", "command.exitPictureInPicture"))
        return (apple || android) && VIDEO_PICTURE;
    if (slice_is(key, "command.share"))
        return host == ADMISSION_HOST_UI_KIT || appkit || (SHARE_ROWS && android);
    if (slice_in(key, "command.scrollIntoView.then", "command.setSelectionRange.then"))
        return apple && REVEAL_RESULTS;
    if (slice_in(key, "send.commitTextRange", "completion.commitTextRange"))
        return apple && TEXT_RANGES;
    // A test answers it. No native host can yet.
    if (slice_in(key, "send.@share", "completion.@share"))
        return authored && !EXACT_NATIVE;
    if (slice_is(key, "command.scrollIntoView"))
        return apple || android;
    if (slice_in(key, "command.format", "command.scrollBy", "command.selectText", "command.setRangeText",
                 "command.setSelectionRange"))
        return apple;
    if (slice_in(key, "command.navigate", "command.traverseHistory", "command.stopLoading",
                 "command.replyMessage"))
        return FRAME_ROWS && android;
    if (slice_is(key, "command.openFind"))
        return apple && FIND_ROWS;
    if (slice_is(key, "command.openURL"))
        return core_plan_url_opener(host, apple, preview);
    struct slice name = {};
    return appkit && slice_strip_prefix(key, TEXT("command."), &name) && core_plan_appkit_command(name);
}

// lib.rs:863-1063
struct support_lower_option core_plan_links_target_lookup(struct core_plan_links self,
                                                          enum admission_host host, struct slice arg2) {
    struct slice key = arg2;
    host = admission_host_presenter(host);
    bool preview = core_plan_links_preview(&self, host);
    bool appkit = host == ADMISSION_HOST_APP_KIT;
    bool uikit = native_tables_uikit_scene(host, self.style_column);
    bool apple = appkit || uikit;
    bool android = host == ADMISSION_HOST_ANDROID_CANVAS;
    bool canvas_styles = apple || preview || android;
    bool clipboard_writer = (self.property_mask & CLIPBOARD_WRITER) != 0
                            && (admission_host_supports_clipboard(host)
                                || (host == ADMISSION_HOST_PORTABLE && self.clipboard != nullptr));
    bool players = AUDIO_REPORTS && (apple || android);
    bool image_errors = apple || players || host == ADMISSION_HOST_GTK
                        || (android && (IMAGE_NODES || (self.property_mask & IMAGES) != 0))
                        || (host == ADMISSION_HOST_PORTABLE && (self.property_mask & IMAGE_ERRORS) != 0);
#if EXACT_NATIVE && EXACT_CORE_PRODUCT
    bool authored = false;
#else
    bool authored = host == ADMISSION_HOST_UI_KIT && self.native && self.native->host.some
                    && self.native->host.value == ADMISSION_HOST_UI_KIT;
#endif
    bool desktop = host == ADMISSION_HOST_PORTABLE || host == ADMISSION_HOST_GTK;
    bool routes = appkit || (desktop && !EXACT_CORE_PRODUCT) || !EXACT_NATIVE || EXACT_KEY_ROUTES;
#if EXACT_COMPILER
    // The host tool admits key routes. Inspection checks the handler's event.
    routes = true;
#endif
#if CORE_PLAN_SCROLL_SPACING
    bool spacing = self.native && self.native->scroll_spacing;
#else
    bool spacing = false;
#endif
    uint32_t selected = self.property_mask;

    // A build tool can inspect a UIKit target. A running session needs the reader.
    if (authored && !(EXACT_NATIVE && EXACT_FIELD_DECORATIONS) && slice_is(key, "prop.decorations"))
        return (struct support_lower_option){};
#if !EXACT_CORE_PRODUCT
    if (authored && !(EXACT_NATIVE && EXACT_INLINE_ATOMS) && slice_is(key, "prop.atomFaces"))
        return (struct support_lower_option){};
#endif
    // UIKIT_TEST drives resize and pointer handlers directly and draws nothing. A
    // native presenter still has to implement each capability.
    if (authored
        && (slice_in(key, "handlers.event.resize", "value.style.user_select") || support_drawing_value(key)))
        return found_metadata();
#if !EXACT_CORE_PRODUCT || EXACT_DELIVERY_CHECK
    if (host == ADMISSION_HOST_UI_KIT && slice_equal(key, DELIVERY_CHECK_KEY))
        return found_metadata();
#endif
#if CORE_PLAN_GTK_LIVE
    if (host == ADMISSION_HOST_GTK && self.native && self.native->live_delivery
        && slice_equal(key, DELIVERY_CHECK_KEY))
        return found_metadata();
#endif
    // The GTK desktop selects `hideWindow` for one plan at a time.
    if ((host == ADMISSION_HOST_PORTABLE || host == ADMISSION_HOST_GTK) && self.native
        && native_tables_portable_metadata(self.native, key))
        return found_metadata();
    if (self.decoder.tables.field_defaults
        && slice_in(key, "table.field_defaults", "field_defaults.kind.bool", "field_defaults.kind.number",
                    "field_defaults.kind.string", "field_defaults.kind.option", "field_defaults.kind.list"))
        return found_metadata();
    if (self.decoder.tables.functions && slice_is(key, "table.functions"))
        return found_metadata();
    if (self.decoder.tables.lives && slice_is(key, "table.lives"))
        return found_metadata();
    if (slice_is(key, "table.scalar_counts"))
        return found_metadata();
    if (slice_is(key, "table.send_keys"))
        return found_metadata();
    if (slice_is(key, "table.time_zones"))
        return found_metadata();
    if (slice_is(key, "table.dials")) {
        bool portable = host == ADMISSION_HOST_PORTABLE || host == ADMISSION_HOST_GTK;
        return metadata_if((portable && !uikit && !preview) || authored);
    }
    if (self.decoder.tables.timeouts && slice_is(key, "table.timeouts"))
        return found_metadata();
    bool terminal = self.style_column.some && self.style_column.value == METRICS_COLUMN_TERMINAL;
    if (CORE_PLAN_LOCALIZED && slice_list_has(LOCALIZED, key))
        return metadata_if(STATEFUL != 0);
    if (appkit && slice_list_has(APPKIT_SELECTION, key))
        return metadata_if(!slice_starts(key, TEXT("command.")) || (selected & LINKS_HOST_COMMANDS) != 0);

    struct support_lower_option found = support_lookup_for(key, uikit, host);
    if (found.some
        && !rule_fits(&found.value, key, &self, host, uikit, appkit, canvas_styles, terminal, spacing))
        found = (struct support_lower_option){};
    struct slice command_name = {};
    bool has_command = slice_strip_prefix(key, TEXT("command."), &command_name);
    if (!found.some)
        found = metadata_if(clipboard_writer && slice_is(key, "command.copyText"));
    if (!found.some)
        found = metadata_if((apple || android)
                            && slice_in(key, "handlers.event.pan", "handlers.event.pancancel"));
    if (!found.some)
        found = metadata_if(host == ADMISSION_HOST_GTK && has_command
                            && core_plan_text_method(command_name).some);
    if (!found.some)
        found = support_screen(host, key, self.property_mask);
    if (!found.some)
        found = metadata_if(
            uikit
            && slice_in(key, "handlers.event.selectionchange", "handlers.event.accessibilityfocuschange"));
    if (!found.some)
        found = metadata_if((uikit || android) && slice_is(key, "handlers.event.scrolldragstart"));
    if (!found.some)
        found = metadata_if(
            android && slice_in(key, "handlers.event.scrolldragend", "handlers.event.scrollsnapchange"));
    if (!found.some)
        found =
            metadata_if((apple || android)
                        && slice_in(key, "handlers.event.compositionstart", "handlers.event.compositionend"));
    // A test has no layout and reads `none`.
    if (!found.some)
        found = metadata_if((android || (authored && !EXACT_NATIVE)) && slice_equal(key, VISIBLE_KEYS));
    if (!found.some)
        found = metadata_if(PASTES && apple && slice_is(key, "handlers.event.paste"));
    if (!found.some)
        found = metadata_if(SCROLL_METRICS && apple && slice_is(key, "stdlib.scrollMetrics"));
    if (!found.some)
        found = metadata_if(RANGE_FRAMES && apple && slice_is(key, "stdlib.rangeFrame"));
    if (!found.some)
        found = metadata_if(ATOM_PRESS && (apple || android) && slice_is(key, "handlers.event.atompress"));
    if (!found.some)
        found = metadata_if((apple || android) && support_sound(key));
    if (!found.some)
        found = metadata_if(FRAME_ROWS && android
                            && slice_in(key, "handlers.event.currententrychange",
                                        "handlers.event.navigatesuccess", "handlers.event.navigateerror"));
    if (!found.some)
        found = metadata_if(image_errors && slice_is(key, "handlers.event.error"));
    if (!found.some)
        found = metadata_if(players && event_key_listed(PLAYER_EVENTS, key));
    if (!found.some)
        found = metadata_if((apple || android) && VIDEO_PICTURE && event_key_listed(PICTURE_EVENTS, key));
    if (!found.some)
        found = metadata_if(routes && slice_is(key, "command.stopPropagation"));
    if (!found.some)
        found = metadata_if((appkit || authored)
                            && slice_in(key, "handlers.event.pointerdown", "handlers.event.pointermove",
                                        "handlers.event.pointerup"));
    if (!found.some)
        found = metadata_if(authored && slice_is(key, "handlers.event.pointercancel"));
    // A list with `bind`, which the other hosts refuse, has it.
    if (!found.some)
        found = metadata_if((apple || authored) && slice_is(key, "handlers.event.delete"));
    // A range tells the start and the end of a press. The walk refuses other elements.
    if (!found.some)
        found = metadata_if(host == ADMISSION_HOST_GTK
                            && slice_in(key, "handlers.event.pointerdown", "handlers.event.pointerup",
                                        "handlers.event.pointercancel"));
    if (!found.some)
        found = metadata_if(
            appkit
            && (slice_is(key, "timers.wait.2") || (WHEEL_ROWS && slice_list_has(APPKIT_WHEEL_EVENTS, key))));
    if (!found.some)
        found = metadata_if((selected & LINKS_HOST_COMMANDS) != 0
                            && host_command_admitted(key, host, apple, appkit, preview, authored));
    if (!found.some)
        found = metadata_if((selected & ROOT_FONT) != 0 && slice_equal(key, ROOT_FONT_KEY));
    if (!found.some)
        found = metadata_if(self.decoder.tables.timer_delays && (selected & LINKS_TIMERS) != 0
                            && slice_is(key, "table.timer_delays"));
    if (!found.some)
        found = metadata_if(slice_is(key, "table.refusals") && self.decoder.tables.refusals);
    if (!found.some)
        found = metadata_if(slice_is(key, "table.page_targets") && self.data
                            && source_links_reads_page(self.data));
    if (!found.some)
        found = metadata_if(slice_is(key, "table.mutation_failures") && self.data && self.data->failures);
    if (!found.some)
        found = metadata_if(core_plan_links_admits_pages(&self) && slice_list_has(PAGE_TABLES, key));
    if (!found.some && terminal)
        found = terminal_lookup(key);
    if (!found.some && (selected & LISTS) != 0)
        found = lists_lookup(key);
    if (!found.some)
        found = theme_lookup_extra(self, key);
    if (!found.some)
        found = metadata_if((selected & HIDDEN_TEXT) != 0 && slice_equal(key, VISIBILITY_KEY));
    // A row with no unit is in the table of the links that select it.
    if (!found.some)
        found = metadata_if(support_unread_key(UINT32_MAX, self.property_mask, key));
    if (!found.some)
        found = metadata_if(preview && self.native && self.native->unpainted && support_moves_no_box(key));
    return found;
}

// lib.rs:1136-1148
static struct support_lower_option lookup_for_inspection(void *context, struct slice key) {
    return core_plan_links_lookup(*(const struct core_plan_links *)context, key);
}

static void no_site(void *context, struct admission_site site, struct slice text) {
    (void)context;
    (void)site;
    (void)text;
}

bool core_plan_links_inspect_input(struct core_plan_links self, struct plan_view input,
                                   struct vm_admission *out, struct slice *error) {
    struct code_scan scan = {};
    return admission_support_inspect_selected(input, lookup_for_inspection, &self,
                                              core_plan_links_admission_host(self), &scan, self, no_site,
                                              nullptr, out, error);
}
