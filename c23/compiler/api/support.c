// Copies, equality and order of the types of api.h.
#include "api.h"

struct draw_stamp draw_stamp_clone(const struct draw_stamp *x) {
    struct draw_stamp copy = *x;
    copy.value = SHARE(copy.value);
    return copy;
}
int draw_stamp_compare(const struct draw_stamp *a, const struct draw_stamp *b) {
    return (!a->value || !b->value ? !!a->value - !!b->value : 0);
}
struct draw_incarnation draw_incarnation_clone(const struct draw_incarnation *x) {
    struct draw_incarnation copy = *x;
    copy.stamp = draw_stamp_clone(&copy.stamp);
    return copy;
}
bool draw_incarnation_equal(const struct draw_incarnation *a, const struct draw_incarnation *b) {
    return a->session == b->session && draw_stamp_equal(&a->stamp, &b->stamp);
}
int draw_incarnation_compare(const struct draw_incarnation *a, const struct draw_incarnation *b) {
    int order = (a->session > b->session) - (a->session < b->session);
    return order ? order : draw_stamp_compare(&a->stamp, &b->stamp);
}
struct draw_identity draw_identity_clone(const struct draw_identity *x) {
    struct draw_identity copy = *x;
    copy.incarnation = draw_stamp_clone(&copy.incarnation);
    return copy;
}
bool draw_identity_equal(const struct draw_identity *a, const struct draw_identity *b) {
    return a->session == b->session && draw_stamp_equal(&a->incarnation, &b->incarnation) && a->node == b->node && a->generation == b->generation && a->version == b->version;
}
int draw_identity_compare(const struct draw_identity *a, const struct draw_identity *b) {
    int order = (a->session > b->session) - (a->session < b->session);
    if (!order) order = draw_stamp_compare(&a->incarnation, &b->incarnation);
    if (!order) order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    return order ? order : (a->version > b->version) - (a->version < b->version);
}
struct draw_box draw_box_clone(struct draw_box x) {
    return x;
}
bool draw_box_equal(struct draw_box a, struct draw_box b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}
int draw_box_compare(struct draw_box a, struct draw_box b) {
    int order = (a.x > b.x) - (a.x < b.x);
    if (!order) order = (a.y > b.y) - (a.y < b.y);
    if (!order) order = (a.width > b.width) - (a.width < b.width);
    return order ? order : (a.height > b.height) - (a.height < b.height);
}
struct draw_environment draw_environment_clone(struct draw_environment x) {
    return x;
}
bool draw_environment_equal(struct draw_environment a, struct draw_environment b) {
    return u8_x4_option_equal(a.current_color, b.current_color) && a.rtl == b.rtl && a.p3 == b.p3;
}
int draw_environment_compare(struct draw_environment a, struct draw_environment b) {
    int order = u8_x4_option_compare(a.current_color, b.current_color);
    if (!order) order = (a.rtl > b.rtl) - (a.rtl < b.rtl);
    return order ? order : (a.p3 > b.p3) - (a.p3 < b.p3);
}
struct draw_list draw_list_clone(const struct draw_list *x) {
    struct draw_list copy = *x;
    copy.lists = u8_list_list_clone(copy.lists);
    return copy;
}
bool draw_list_equal(const struct draw_list *a, const struct draw_list *b) {
    return u8_list_list_equal(a->lists, b->lists) && a->wants_frame == b->wants_frame;
}
int draw_list_compare(const struct draw_list *a, const struct draw_list *b) {
    int order = u8_list_list_compare(a->lists, b->lists);
    return order ? order : (a->wants_frame > b->wants_frame) - (a->wants_frame < b->wants_frame);
}
struct draw_failure draw_failure_clone(const struct draw_failure *x) {
    return *x;
}
bool draw_failure_equal(const struct draw_failure *a, const struct draw_failure *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DRAW_FAILURE_UNKNOWN_SURFACE:
        return slice_equal(a->unknown_surface, b->unknown_surface);
    case DRAW_FAILURE_DRAWER:
        return slice_equal(a->drawer, b->drawer);
    case DRAW_FAILURE_UNAVAILABLE:
        return slice_equal(a->unavailable, b->unavailable);
    default:
        return true;
    }
}
int draw_failure_compare(const struct draw_failure *a, const struct draw_failure *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DRAW_FAILURE_UNKNOWN_SURFACE: {
        return slice_compare(a->unknown_surface, b->unknown_surface);
    }
    case DRAW_FAILURE_DRAWER: {
        return slice_compare(a->drawer, b->drawer);
    }
    case DRAW_FAILURE_UNAVAILABLE: {
        return slice_compare(a->unavailable, b->unavailable);
    }
    default:
        return 0;
    }
}
struct canvas_acknowledgement canvas_acknowledgement_clone(const struct canvas_acknowledgement *x) {
    struct canvas_acknowledgement copy = *x;
    copy.incarnation = draw_stamp_clone(&copy.incarnation);
    return copy;
}
bool canvas_acknowledgement_equal(const struct canvas_acknowledgement *a, const struct canvas_acknowledgement *b) {
    return draw_stamp_equal(&a->incarnation, &b->incarnation) && acknowledgement_equal(a->shown, b->shown);
}
int canvas_acknowledgement_compare(const struct canvas_acknowledgement *a, const struct canvas_acknowledgement *b) {
    int order = draw_stamp_compare(&a->incarnation, &b->incarnation);
    return order ? order : acknowledgement_compare(a->shown, b->shown);
}
struct api_viewport api_viewport_clone(struct api_viewport x) {
    return x;
}
bool api_viewport_equal(struct api_viewport a, struct api_viewport b) {
    return a.width == b.width && a.height == b.height && a.font == b.font;
}
int api_viewport_compare(struct api_viewport a, struct api_viewport b) {
    int order = (a.width > b.width) - (a.width < b.width);
    if (!order) order = (a.height > b.height) - (a.height < b.height);
    return order ? order : (a.font > b.font) - (a.font < b.font);
}
struct window_intent window_intent_clone(const struct window_intent *x) {
    return *x;
}
bool window_intent_equal(const struct window_intent *a, const struct window_intent *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case WINDOW_INTENT_OPEN:
        return slice_equal(a->open.url, b->open.url) && slice_option_equal(a->open.target_id, b->open.target_id) && a->open.reuse == b->open.reuse && a->open.issued_epoch == b->open.issued_epoch;
    case WINDOW_INTENT_CLOSE:
        return a->close.force == b->close.force && a->close.issued_epoch == b->close.issued_epoch;
    default:
        return true;
    }
}
int window_intent_compare(const struct window_intent *a, const struct window_intent *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case WINDOW_INTENT_OPEN: {
        int order = slice_compare(a->open.url, b->open.url);
        if (!order) order = slice_option_compare(a->open.target_id, b->open.target_id);
        if (!order) order = (a->open.reuse > b->open.reuse) - (a->open.reuse < b->open.reuse);
        return order ? order : (a->open.issued_epoch > b->open.issued_epoch) - (a->open.issued_epoch < b->open.issued_epoch);
    }
    case WINDOW_INTENT_CLOSE: {
        int order = (a->close.force > b->close.force) - (a->close.force < b->close.force);
        return order ? order : (a->close.issued_epoch > b->close.issued_epoch) - (a->close.issued_epoch < b->close.issued_epoch);
    }
    default:
        return 0;
    }
}
struct scroll_motion scroll_motion_clone(struct scroll_motion x) {
    return x;
}
bool scroll_motion_equal(struct scroll_motion a, struct scroll_motion b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case SCROLL_MOTION_BY:
        return a.by == b.by;
    case SCROLL_MOTION_OFFSET:
        return a.offset == b.offset;
    default:
        return true;
    }
}
int scroll_motion_compare(struct scroll_motion a, struct scroll_motion b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case SCROLL_MOTION_BY: {
        return (a.by > b.by) - (a.by < b.by);
    }
    case SCROLL_MOTION_OFFSET: {
        return (a.offset > b.offset) - (a.offset < b.offset);
    }
    default:
        return 0;
    }
}
struct api_scroll_position api_scroll_position_clone(struct api_scroll_position x) {
    return x;
}
bool api_scroll_position_equal(struct api_scroll_position a, struct api_scroll_position b) {
    return a.offset == b.offset && a.maximum == b.maximum;
}
int api_scroll_position_compare(struct api_scroll_position a, struct api_scroll_position b) {
    int order = (a.offset > b.offset) - (a.offset < b.offset);
    return order ? order : (a.maximum > b.maximum) - (a.maximum < b.maximum);
}
struct api_scroll_position_option api_scroll_position_option_clone(struct api_scroll_position_option x) {
    return x;
}
bool api_scroll_position_option_equal(struct api_scroll_position_option a, struct api_scroll_position_option b) {
    return a.some == b.some && (!a.some || api_scroll_position_equal(a.value, b.value));
}
int api_scroll_position_option_compare(struct api_scroll_position_option a, struct api_scroll_position_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return api_scroll_position_compare(a.value, b.value);
}
struct control_edit control_edit_clone(struct control_edit x) {
    return x;
}
bool control_edit_equal(struct control_edit a, struct control_edit b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case CONTROL_EDIT_ADJUST:
        return a.adjust.value == b.adjust.value && a.adjust.commit == b.adjust.commit;
    case CONTROL_EDIT_COMMIT:
        return a.commit == b.commit;
    default:
        return true;
    }
}
int control_edit_compare(struct control_edit a, struct control_edit b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case CONTROL_EDIT_ADJUST: {
        int order = (a.adjust.value > b.adjust.value) - (a.adjust.value < b.adjust.value);
        return order ? order : (a.adjust.commit > b.adjust.commit) - (a.adjust.commit < b.adjust.commit);
    }
    case CONTROL_EDIT_COMMIT: {
        return (a.commit > b.commit) - (a.commit < b.commit);
    }
    default:
        return 0;
    }
}
struct field_action field_action_clone(const struct field_action *x) {
    struct field_action copy = *x;
    switch (copy.kind) {
#if ENGINE_API_CONTACT_INPUT
    case FIELD_ACTION_CONTACT:
        copy.contact = copy.contact ? BOX(*copy.contact) : nullptr;
        break;
#endif
    case FIELD_ACTION_CHOOSE:
        copy.choose = copy.choose ? BOX(*copy.choose) : nullptr;
        break;
    case FIELD_ACTION_DIALOG:
        copy.dialog = copy.dialog ? BOX(*copy.dialog) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool field_action_equal(const struct field_action *a, const struct field_action *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case FIELD_ACTION_FOCUS:
        return u32_u32_pair_option_equal(a->focus, b->focus);
    case FIELD_ACTION_CHANGE:
        return slice_equal(a->change, b->change);
    case FIELD_ACTION_BLUR:
        return u32_u32_pair_option_equal(a->blur, b->blur);
    case FIELD_ACTION_CONTROL:
        return control_edit_equal(a->control, b->control);
#if ENGINE_API_CONTACT_INPUT
    case FIELD_ACTION_CONTACT:
        return (a->contact == b->contact || (a->contact && b->contact && contact_equal(a->contact, b->contact)));
#endif
    case FIELD_ACTION_CHOOSE:
        return (a->choose == b->choose || (a->choose && b->choose && field_choice_equal(a->choose, b->choose)));
    case FIELD_ACTION_FILES:
        return slice_equal(a->files, b->files);
    case FIELD_ACTION_DIALOG:
        return (a->dialog == b->dialog || (a->dialog && b->dialog && dialog_input_equal(a->dialog, b->dialog)));
    case FIELD_ACTION_HOVER:
        return a->hover == b->hover;
    default:
        return true;
    }
}
int field_action_compare(const struct field_action *a, const struct field_action *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case FIELD_ACTION_FOCUS: {
        return u32_u32_pair_option_compare(a->focus, b->focus);
    }
    case FIELD_ACTION_CHANGE: {
        return slice_compare(a->change, b->change);
    }
    case FIELD_ACTION_BLUR: {
        return u32_u32_pair_option_compare(a->blur, b->blur);
    }
    case FIELD_ACTION_CONTROL: {
        return control_edit_compare(a->control, b->control);
    }
#if ENGINE_API_CONTACT_INPUT
    case FIELD_ACTION_CONTACT: {
        return (!a->contact || !b->contact ? !!a->contact - !!b->contact : contact_compare(a->contact, b->contact));
    }
#endif
    case FIELD_ACTION_CHOOSE: {
        return (!a->choose || !b->choose ? !!a->choose - !!b->choose : field_choice_compare(a->choose, b->choose));
    }
    case FIELD_ACTION_FILES: {
        return slice_compare(a->files, b->files);
    }
    case FIELD_ACTION_DIALOG: {
        return (!a->dialog || !b->dialog ? !!a->dialog - !!b->dialog : dialog_input_compare(a->dialog, b->dialog));
    }
    case FIELD_ACTION_HOVER: {
        return (a->hover > b->hover) - (a->hover < b->hover);
    }
    default:
        return 0;
    }
}
struct mouse_release mouse_release_clone(struct mouse_release x) {
    return x;
}
bool mouse_release_equal(struct mouse_release a, struct mouse_release b) {
    return f32_x2_equal(&a.client, &b.client) && f32_x2_option_equal(a.border, b.border) && a.modifiers == b.modifiers && a.detail == b.detail;
}
int mouse_release_compare(struct mouse_release a, struct mouse_release b) {
    int order = f32_x2_compare(&a.client, &b.client);
    if (!order) order = f32_x2_option_compare(a.border, b.border);
    if (!order) order = (a.modifiers > b.modifiers) - (a.modifiers < b.modifiers);
    return order ? order : (a.detail > b.detail) - (a.detail < b.detail);
}
struct touch touch_clone(const struct touch *x) {
    return *x;
}
bool touch_equal(const struct touch *a, const struct touch *b) {
    return a->node == b->node && a->mount == b->mount && a->phase == b->phase && f64_x2_equal(&a->offset, &b->offset) && f64_x2_equal(&a->client, &b->client);
}
int touch_compare(const struct touch *a, const struct touch *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->mount > b->mount) - (a->mount < b->mount);
    if (!order) order = (a->phase > b->phase) - (a->phase < b->phase);
    if (!order) order = f64_x2_compare(&a->offset, &b->offset);
    return order ? order : f64_x2_compare(&a->client, &b->client);
}
struct view_event view_event_clone(const struct view_event *x) {
    return *x;
}
bool view_event_equal(const struct view_event *a, const struct view_event *b) {
    return a->node == b->node && a->generation == b->generation && slice_equal(a->event, b->event) && slice_option_equal(a->payload, b->payload);
}
int view_event_compare(const struct view_event *a, const struct view_event *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = slice_compare(a->event, b->event);
    return order ? order : slice_option_compare(a->payload, b->payload);
}
struct api_event api_event_clone(const struct api_event *x) {
    struct api_event copy = *x;
    switch (copy.kind) {
    case API_EVENT_OBSERVED:
        copy.observed.value = u8_list_clone(copy.observed.value);
        break;
    case API_EVENT_SHOWN:
        copy.shown.input = copy.shown.input ? BOX(api_event_clone(copy.shown.input)) : nullptr;
        break;
    case API_EVENT_FIELD:
        copy.field.action = field_action_clone(&copy.field.action);
        break;
    default:
        break;
    }
    return copy;
}
bool api_event_equal(const struct api_event *a, const struct api_event *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
#if EXACT_NATIVE
    case API_EVENT_NATIVE:
        return scene_target_equal(a->native.target, b->native.target) && a->native.kind == b->native.kind && a->native.request == b->native.request && slice_equal(a->native.value, b->native.value);
#endif
    case API_EVENT_PRESS:
        return a->press.node == b->press.node;
    case API_EVENT_TEXT:
        return a->text.node == b->text.node && slice_equal(a->text.text, b->text.text);
    case API_EVENT_DISMISS_MODAL:
        return a->dismiss_modal.modal_root_visit == b->dismiss_modal.modal_root_visit;
    case API_EVENT_SCROLL:
        return a->scroll.node == b->scroll.node && scroll_motion_equal(a->scroll.motion, b->scroll.motion) && api_scroll_position_option_equal(a->scroll.position, b->scroll.position);
    case API_EVENT_CLOCK:
        return f64_option_equal(a->clock.by_ms, b->clock.by_ms);
    case API_EVENT_OBSERVED:
        return scene_observation_equal(&a->observed.record, &b->observed.record) && u8_list_equal(a->observed.value, b->observed.value);
    case API_EVENT_SHOWN:
        return a->shown.revision == b->shown.revision && a->shown.generation == b->shown.generation && (a->shown.input == b->shown.input || (a->shown.input && b->shown.input && api_event_equal(a->shown.input, b->shown.input)));
#if EXACT_NATIVE
    case API_EVENT_SUBMIT:
        return scene_target_equal(a->submit.target, b->submit.target);
#endif
    case API_EVENT_ENTER:
        return a->enter.node == b->enter.node;
    case API_EVENT_CONTEXT_MENU:
        return a->context_menu.node == b->context_menu.node;
    case API_EVENT_KEYBOARD_HEIGHT:
        return f32_option_equal(a->keyboard_height.points, b->keyboard_height.points);
    case API_EVENT_PICK:
        return a->pick.node == b->pick.node && slice_option_equal(a->pick.wire, b->pick.wire);
    case API_EVENT_FIELD:
        return a->field.node == b->field.node && field_action_equal(&a->field.action, &b->field.action);
    case API_EVENT_PASTE:
        return a->paste.node == b->paste.node && slice_equal(a->paste.text, b->paste.text);
    case API_EVENT_MOUSE_PRESS:
        return a->mouse_press.node == b->mouse_press.node && mouse_release_equal(a->mouse_press.release, b->mouse_press.release);
#if !EXACT_CORE_PRODUCT
    case API_EVENT_KEY:
        return a->key.node == b->key.node && slice_equal(a->key.key, b->key.key);
    case API_EVENT_REVEAL:
        return a->reveal.node == b->reveal.node;
    case API_EVENT_TOUCH:
        return touch_equal(&a->touch, &b->touch);
    case API_EVENT_VIEW:
        return view_event_equal(&a->view, &b->view);
#endif
#if EXACT_NATIVE || EXACT_IOS
    case API_EVENT_TRAVERSE:
        return acknowledgement_equal(a->traverse.shown, b->traverse.shown) && a->traverse.outlet == b->traverse.outlet && a->traverse.source == b->traverse.source && a->traverse.destination == b->traverse.destination;
#endif
    default:
        return true;
    }
}
int api_event_compare(const struct api_event *a, const struct api_event *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
#if EXACT_NATIVE
    case API_EVENT_NATIVE: {
        int order = scene_target_compare(a->native.target, b->native.target);
        if (!order) order = (a->native.kind > b->native.kind) - (a->native.kind < b->native.kind);
        if (!order) order = (a->native.request > b->native.request) - (a->native.request < b->native.request);
        return order ? order : slice_compare(a->native.value, b->native.value);
    }
#endif
    case API_EVENT_PRESS: {
        return (a->press.node > b->press.node) - (a->press.node < b->press.node);
    }
    case API_EVENT_TEXT: {
        int order = (a->text.node > b->text.node) - (a->text.node < b->text.node);
        return order ? order : slice_compare(a->text.text, b->text.text);
    }
    case API_EVENT_DISMISS_MODAL: {
        return (a->dismiss_modal.modal_root_visit > b->dismiss_modal.modal_root_visit) - (a->dismiss_modal.modal_root_visit < b->dismiss_modal.modal_root_visit);
    }
    case API_EVENT_SCROLL: {
        int order = (a->scroll.node > b->scroll.node) - (a->scroll.node < b->scroll.node);
        if (!order) order = scroll_motion_compare(a->scroll.motion, b->scroll.motion);
        return order ? order : api_scroll_position_option_compare(a->scroll.position, b->scroll.position);
    }
    case API_EVENT_CLOCK: {
        return f64_option_compare(a->clock.by_ms, b->clock.by_ms);
    }
    case API_EVENT_OBSERVED: {
        int order = scene_observation_compare(&a->observed.record, &b->observed.record);
        return order ? order : u8_list_compare(a->observed.value, b->observed.value);
    }
    case API_EVENT_SHOWN: {
        int order = (a->shown.revision > b->shown.revision) - (a->shown.revision < b->shown.revision);
        if (!order) order = (a->shown.generation > b->shown.generation) - (a->shown.generation < b->shown.generation);
        return order ? order : (!a->shown.input || !b->shown.input ? !!a->shown.input - !!b->shown.input : api_event_compare(a->shown.input, b->shown.input));
    }
#if EXACT_NATIVE
    case API_EVENT_SUBMIT: {
        return scene_target_compare(a->submit.target, b->submit.target);
    }
#endif
    case API_EVENT_ENTER: {
        return (a->enter.node > b->enter.node) - (a->enter.node < b->enter.node);
    }
    case API_EVENT_CONTEXT_MENU: {
        return (a->context_menu.node > b->context_menu.node) - (a->context_menu.node < b->context_menu.node);
    }
    case API_EVENT_KEYBOARD_HEIGHT: {
        return f32_option_compare(a->keyboard_height.points, b->keyboard_height.points);
    }
    case API_EVENT_PICK: {
        int order = (a->pick.node > b->pick.node) - (a->pick.node < b->pick.node);
        return order ? order : slice_option_compare(a->pick.wire, b->pick.wire);
    }
    case API_EVENT_FIELD: {
        int order = (a->field.node > b->field.node) - (a->field.node < b->field.node);
        return order ? order : field_action_compare(&a->field.action, &b->field.action);
    }
    case API_EVENT_PASTE: {
        int order = (a->paste.node > b->paste.node) - (a->paste.node < b->paste.node);
        return order ? order : slice_compare(a->paste.text, b->paste.text);
    }
    case API_EVENT_MOUSE_PRESS: {
        int order = (a->mouse_press.node > b->mouse_press.node) - (a->mouse_press.node < b->mouse_press.node);
        return order ? order : mouse_release_compare(a->mouse_press.release, b->mouse_press.release);
    }
#if !EXACT_CORE_PRODUCT
    case API_EVENT_KEY: {
        int order = (a->key.node > b->key.node) - (a->key.node < b->key.node);
        return order ? order : slice_compare(a->key.key, b->key.key);
    }
    case API_EVENT_REVEAL: {
        return (a->reveal.node > b->reveal.node) - (a->reveal.node < b->reveal.node);
    }
    case API_EVENT_TOUCH: {
        return touch_compare(&a->touch, &b->touch);
    }
    case API_EVENT_VIEW: {
        return view_event_compare(&a->view, &b->view);
    }
#endif
#if EXACT_NATIVE || EXACT_IOS
    case API_EVENT_TRAVERSE: {
        int order = acknowledgement_compare(a->traverse.shown, b->traverse.shown);
        if (!order) order = (a->traverse.outlet > b->traverse.outlet) - (a->traverse.outlet < b->traverse.outlet);
        if (!order) order = (a->traverse.source > b->traverse.source) - (a->traverse.source < b->traverse.source);
        return order ? order : (a->traverse.destination > b->traverse.destination) - (a->traverse.destination < b->traverse.destination);
    }
#endif
    default:
        return 0;
    }
}
struct contact contact_clone(const struct contact *x) {
    return *x;
}
bool contact_equal(const struct contact *a, const struct contact *b) {
    return a->edge == b->edge && mouse_release_equal(a->at, b->at) && a->pointer == b->pointer && a->pressure == b->pressure;
}
int contact_compare(const struct contact *a, const struct contact *b) {
    int order = (a->edge > b->edge) - (a->edge < b->edge);
    if (!order) order = mouse_release_compare(a->at, b->at);
    if (!order) order = (a->pointer > b->pointer) - (a->pointer < b->pointer);
    return order ? order : (a->pressure > b->pressure) - (a->pressure < b->pressure);
}
struct mouse_release_option mouse_release_option_clone(struct mouse_release_option x) {
    return x;
}
bool mouse_release_option_equal(struct mouse_release_option a, struct mouse_release_option b) {
    return a.some == b.some && (!a.some || mouse_release_equal(a.value, b.value));
}
int mouse_release_option_compare(struct mouse_release_option a, struct mouse_release_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return mouse_release_compare(a.value, b.value);
}
struct dialog_input dialog_input_clone(const struct dialog_input *x) {
    return *x;
}
bool dialog_input_equal(const struct dialog_input *a, const struct dialog_input *b) {
    return mouse_release_option_equal(a->release, b->release) && slice_option_equal(a->command, b->command) && slice_equal(a->name, b->name) && a->dialog == b->dialog && a->generation == b->generation && slice_option_equal(a->top, b->top);
}
int dialog_input_compare(const struct dialog_input *a, const struct dialog_input *b) {
    int order = mouse_release_option_compare(a->release, b->release);
    if (!order) order = slice_option_compare(a->command, b->command);
    if (!order) order = slice_compare(a->name, b->name);
    if (!order) order = (a->dialog > b->dialog) - (a->dialog < b->dialog);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    return order ? order : slice_option_compare(a->top, b->top);
}
struct field_choice field_choice_clone(const struct field_choice *x) {
    return *x;
}
bool field_choice_equal(const struct field_choice *a, const struct field_choice *b) {
    return a->node == b->node && a->generation == b->generation && slice_equal(a->title, b->title) && slice_equal(a->value, b->value) && a->enabled == b->enabled;
}
int field_choice_compare(const struct field_choice *a, const struct field_choice *b) {
    int order = (a->node > b->node) - (a->node < b->node);
    if (!order) order = (a->generation > b->generation) - (a->generation < b->generation);
    if (!order) order = slice_compare(a->title, b->title);
    if (!order) order = slice_compare(a->value, b->value);
    return order ? order : (a->enabled > b->enabled) - (a->enabled < b->enabled);
}
struct arrival arrival_clone(struct arrival x) {
    return x;
}
int arrival_compare(struct arrival a, struct arrival b) {
    int order = (a.ingress_bits > b.ingress_bits) - (a.ingress_bits < b.ingress_bits);
    return order ? order : (a.observed_ms > b.observed_ms) - (a.observed_ms < b.observed_ms);
}
struct arrival_record arrival_record_clone(const struct arrival_record *x) {
    return *x;
}
bool arrival_record_equal(const struct arrival_record *a, const struct arrival_record *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ARRIVAL_RECORD_INGRESS:
        return a->ingress == b->ingress;
    case ARRIVAL_RECORD_OBSERVED:
        return a->observed.ingress_ms == b->observed.ingress_ms && a->observed.observed_ms == b->observed.observed_ms;
    default:
        return true;
    }
}
int arrival_record_compare(const struct arrival_record *a, const struct arrival_record *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ARRIVAL_RECORD_INGRESS: {
        return (a->ingress > b->ingress) - (a->ingress < b->ingress);
    }
    case ARRIVAL_RECORD_OBSERVED: {
        int order = (a->observed.ingress_ms > b->observed.ingress_ms) - (a->observed.ingress_ms < b->observed.ingress_ms);
        return order ? order : (a->observed.observed_ms > b->observed.observed_ms) - (a->observed.observed_ms < b->observed.observed_ms);
    }
    default:
        return 0;
    }
}
struct api_question api_question_clone(const struct api_question *x) {
    return *x;
}
bool api_question_equal(const struct api_question *a, const struct api_question *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case API_QUESTION_FIND:
        return slice_equal(a->find.test_id, b->find.test_id);
    case API_QUESTION_TEXT:
        return a->text.node == b->text.node;
    case API_QUESTION_SITE:
        return a->site.node == b->site.node;
    case API_QUESTION_SET_TOKEN:
        return slice_equal(a->set_token.name, b->set_token.name) && slice_equal(a->set_token.value, b->set_token.value);
    case API_QUESTION_DISABLED:
        return slice_equal(a->disabled.test_id, b->disabled.test_id);
    default:
        return true;
    }
}
int api_question_compare(const struct api_question *a, const struct api_question *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case API_QUESTION_FIND: {
        return slice_compare(a->find.test_id, b->find.test_id);
    }
    case API_QUESTION_TEXT: {
        return (a->text.node > b->text.node) - (a->text.node < b->text.node);
    }
    case API_QUESTION_SITE: {
        return (a->site.node > b->site.node) - (a->site.node < b->site.node);
    }
    case API_QUESTION_SET_TOKEN: {
        int order = slice_compare(a->set_token.name, b->set_token.name);
        return order ? order : slice_compare(a->set_token.value, b->set_token.value);
    }
    case API_QUESTION_DISABLED: {
        return slice_compare(a->disabled.test_id, b->disabled.test_id);
    }
    default:
        return 0;
    }
}
struct component_use_source component_use_source_clone(const struct component_use_source *x) {
    return *x;
}
bool component_use_source_equal(const struct component_use_source *a, const struct component_use_source *b) {
    return a->use_id == b->use_id && protocol_source_equal(a->source, b->source) && slice_option_equal(a->file, b->file);
}
int component_use_source_compare(const struct component_use_source *a, const struct component_use_source *b) {
    int order = (a->use_id > b->use_id) - (a->use_id < b->use_id);
    if (!order) order = protocol_source_compare(a->source, b->source);
    return order ? order : slice_option_compare(a->file, b->file);
}
struct component_use_source_option component_use_source_option_clone(struct component_use_source_option x) {
    return x;
}
bool component_use_source_option_equal(struct component_use_source_option a, struct component_use_source_option b) {
    return a.some == b.some && (!a.some || component_use_source_equal(&a.value, &b.value));
}
int component_use_source_option_compare(struct component_use_source_option a, struct component_use_source_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return component_use_source_compare(&a.value, &b.value);
}
struct presenter presenter_clone(struct presenter x) {
    return x;
}
bool presenter_equal(struct presenter a, struct presenter b) {
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case PRESENTER_LABELS:
        return a.labels.count == b.labels.count && a.labels.accessibility == b.labels.accessibility;
    case PRESENTER_NAVIGATION_BAR:
        return a.navigation_bar.accessibility == b.navigation_bar.accessibility;
    default:
        return true;
    }
}
int presenter_compare(struct presenter a, struct presenter b) {
    if (a.kind != b.kind) return a.kind < b.kind ? -1 : 1;
    switch (a.kind) {
    case PRESENTER_LABELS: {
        int order = (a.labels.count > b.labels.count) - (a.labels.count < b.labels.count);
        return order ? order : (a.labels.accessibility > b.labels.accessibility) - (a.labels.accessibility < b.labels.accessibility);
    }
    case PRESENTER_NAVIGATION_BAR: {
        return (a.navigation_bar.accessibility > b.navigation_bar.accessibility) - (a.navigation_bar.accessibility < b.navigation_bar.accessibility);
    }
    default:
        return 0;
    }
}
struct presenter_option presenter_option_clone(struct presenter_option x) {
    return x;
}
bool presenter_option_equal(struct presenter_option a, struct presenter_option b) {
    return a.some == b.some && (!a.some || presenter_equal(a.value, b.value));
}
int presenter_option_compare(struct presenter_option a, struct presenter_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return presenter_compare(a.value, b.value);
}
struct api_site api_site_clone(const struct api_site *x) {
    struct api_site copy = *x;
    copy.tokens = slice_slice_pair_list_clone(copy.tokens);
    return copy;
}
bool api_site_equal(const struct api_site *a, const struct api_site *b) {
    return u32_option_equal(a->declaration, b->declaration)
        && protocol_source_equal(a->source, b->source)
        && slice_slice_pair_list_equal(a->tokens, b->tokens)
        && slice_option_equal(a->contract_revision, b->contract_revision)
        && component_use_source_option_equal(a->instance, b->instance)
#if !EXACT_CORE_PRODUCT
        && unit_u32_slice_pair_result_option_equal(a->header, b->header)
        && presenter_option_equal(a->presenter, b->presenter)
#endif
        ;
}
int api_site_compare(const struct api_site *a, const struct api_site *b) {
    int order = 0;
    if (!order) order = u32_option_compare(a->declaration, b->declaration);
    if (!order) order = protocol_source_compare(a->source, b->source);
    if (!order) order = slice_slice_pair_list_compare(a->tokens, b->tokens);
    if (!order) order = slice_option_compare(a->contract_revision, b->contract_revision);
    if (!order) order = component_use_source_option_compare(a->instance, b->instance);
#if !EXACT_CORE_PRODUCT
    if (!order) order = unit_u32_slice_pair_result_option_compare(a->header, b->header);
    if (!order) order = presenter_option_compare(a->presenter, b->presenter);
#endif
    return order;
}
struct wakelock wakelock_clone(struct wakelock x) {
    return x;
}
bool wakelock_equal(struct wakelock a, struct wakelock b) {
    return a.incarnation == b.incarnation && a.revision == b.revision && a.held == b.held;
}
int wakelock_compare(struct wakelock a, struct wakelock b) {
    int order = (a.incarnation > b.incarnation) - (a.incarnation < b.incarnation);
    if (!order) order = (a.revision > b.revision) - (a.revision < b.revision);
    return order ? order : (a.held > b.held) - (a.held < b.held);
}
struct answered answered_clone(const struct answered *x) {
    struct answered copy = *x;
    switch (copy.kind) {
    case ANSWERED_TEXTS:
        copy.texts = slice_list_clone(copy.texts);
        break;
    case ANSWERED_SITE:
        copy.site = api_site_clone(&copy.site);
        break;
    default:
        break;
    }
    return copy;
}
bool answered_equal(const struct answered *a, const struct answered *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case ANSWERED_NODE:
        return u32_option_equal(a->node, b->node);
    case ANSWERED_TEXTS:
        return slice_list_equal(a->texts, b->texts);
    case ANSWERED_SITE:
        return api_site_equal(&a->site, &b->site);
    case ANSWERED_WAKELOCK:
        return wakelock_equal(a->wakelock, b->wakelock);
    case ANSWERED_DISABLED:
        return bool_option_equal(a->disabled, b->disabled);
    default:
        return true;
    }
}
int answered_compare(const struct answered *a, const struct answered *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case ANSWERED_NODE: {
        return u32_option_compare(a->node, b->node);
    }
    case ANSWERED_TEXTS: {
        return slice_list_compare(a->texts, b->texts);
    }
    case ANSWERED_SITE: {
        return api_site_compare(&a->site, &b->site);
    }
    case ANSWERED_WAKELOCK: {
        return wakelock_compare(a->wakelock, b->wakelock);
    }
    case ANSWERED_DISABLED: {
        return bool_option_compare(a->disabled, b->disabled);
    }
    default:
        return 0;
    }
}
struct api_work_unit api_work_unit_clone(const struct api_work_unit *x) {
    struct api_work_unit copy = *x;
    copy.headers = slice_slice_pair_list_clone(copy.headers);
    copy.body = u8_list_clone(copy.body);
    return copy;
}
bool api_work_unit_equal(const struct api_work_unit *a, const struct api_work_unit *b) {
    return slice_equal(a->target, b->target) && slice_equal(a->method, b->method) && slice_equal(a->url, b->url) && slice_slice_pair_list_equal(a->headers, b->headers) && u8_list_equal(a->body, b->body) && a->forced == b->forced && a->cacheable == b->cacheable;
}
int api_work_unit_compare(const struct api_work_unit *a, const struct api_work_unit *b) {
    int order = slice_compare(a->target, b->target);
    if (!order) order = slice_compare(a->method, b->method);
    if (!order) order = slice_compare(a->url, b->url);
    if (!order) order = slice_slice_pair_list_compare(a->headers, b->headers);
    if (!order) order = u8_list_compare(a->body, b->body);
    if (!order) order = (a->forced > b->forced) - (a->forced < b->forced);
    return order ? order : (a->cacheable > b->cacheable) - (a->cacheable < b->cacheable);
}
struct api_call_failure api_call_failure_clone(const struct api_call_failure *x) {
    return *x;
}
bool api_call_failure_equal(const struct api_call_failure *a, const struct api_call_failure *b) {
    return a->kind == b->kind && slice_equal(a->message, b->message) && slice_option_equal(a->source_code, b->source_code);
}
int api_call_failure_compare(const struct api_call_failure *a, const struct api_call_failure *b) {
    int order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = slice_compare(a->message, b->message);
    return order ? order : slice_option_compare(a->source_code, b->source_code);
}
struct u8_list_api_call_failure_result u8_list_api_call_failure_result_clone(const struct u8_list_api_call_failure_result *x) {
    struct u8_list_api_call_failure_result copy = *x;
    if (copy.ok) copy.value = u8_list_clone(copy.value);
    return copy;
}
bool u8_list_api_call_failure_result_equal(const struct u8_list_api_call_failure_result *a, const struct u8_list_api_call_failure_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? u8_list_equal(a->value, b->value) : api_call_failure_equal(&a->error, &b->error);
}
int u8_list_api_call_failure_result_compare(const struct u8_list_api_call_failure_result *a, const struct u8_list_api_call_failure_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? u8_list_compare(a->value, b->value) : api_call_failure_compare(&a->error, &b->error);
}
struct durable_failure durable_failure_clone(const struct durable_failure *x) {
    return *x;
}
bool durable_failure_equal(const struct durable_failure *a, const struct durable_failure *b) {
    return a->kind == b->kind && slice_equal(a->message, b->message);
}
int durable_failure_compare(const struct durable_failure *a, const struct durable_failure *b) {
    int order = (a->kind > b->kind) - (a->kind < b->kind);
    return order ? order : slice_compare(a->message, b->message);
}
struct u8_list_durable_failure_result u8_list_durable_failure_result_clone(const struct u8_list_durable_failure_result *x) {
    struct u8_list_durable_failure_result copy = *x;
    if (copy.ok) copy.value = u8_list_clone(copy.value);
    return copy;
}
bool u8_list_durable_failure_result_equal(const struct u8_list_durable_failure_result *a, const struct u8_list_durable_failure_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? u8_list_equal(a->value, b->value) : durable_failure_equal(&a->error, &b->error);
}
int u8_list_durable_failure_result_compare(const struct u8_list_durable_failure_result *a, const struct u8_list_durable_failure_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? u8_list_compare(a->value, b->value) : durable_failure_compare(&a->error, &b->error);
}
struct durable_completion durable_completion_clone(const struct durable_completion *x) {
    struct durable_completion copy = *x;
    copy.outcome = u8_list_durable_failure_result_clone(&copy.outcome);
    return copy;
}
bool durable_completion_equal(const struct durable_completion *a, const struct durable_completion *b) {
    return a->operation == b->operation && a->attempt == b->attempt && a->recovery == b->recovery && u8_list_durable_failure_result_equal(&a->outcome, &b->outcome);
}
int durable_completion_compare(const struct durable_completion *a, const struct durable_completion *b) {
    int order = (a->operation > b->operation) - (a->operation < b->operation);
    if (!order) order = (a->attempt > b->attempt) - (a->attempt < b->attempt);
    if (!order) order = (a->recovery > b->recovery) - (a->recovery < b->recovery);
    return order ? order : u8_list_durable_failure_result_compare(&a->outcome, &b->outcome);
}
struct draw_list_draw_failure_result draw_list_draw_failure_result_clone(const struct draw_list_draw_failure_result *x) {
    struct draw_list_draw_failure_result copy = *x;
    if (copy.ok) copy.value = draw_list_clone(&copy.value);
    return copy;
}
bool draw_list_draw_failure_result_equal(const struct draw_list_draw_failure_result *a, const struct draw_list_draw_failure_result *b) {
    if (a->ok != b->ok) return false;
    return a->ok ? draw_list_equal(&a->value, &b->value) : draw_failure_equal(&a->error, &b->error);
}
int draw_list_draw_failure_result_compare(const struct draw_list_draw_failure_result *a, const struct draw_list_draw_failure_result *b) {
    if (a->ok != b->ok) return b->ok - a->ok;
    return a->ok ? draw_list_compare(&a->value, &b->value) : draw_failure_compare(&a->error, &b->error);
}
struct api_reply api_reply_clone(const struct api_reply *x) {
    struct api_reply copy = *x;
    switch (copy.kind) {
    case API_REPLY_RESPONSE:
        copy.response.headers = slice_slice_pair_list_clone(copy.response.headers);
        copy.response.body = u8_list_clone(copy.response.body);
        break;
    case API_REPLY_CALLED:
        copy.called = u8_list_api_call_failure_result_clone(&copy.called);
        break;
    case API_REPLY_DURABLE:
        copy.durable = durable_completion_clone(&copy.durable);
        break;
#if EXACT_CANVAS_DRAW
    case API_REPLY_DRAWN:
        copy.drawn = draw_list_draw_failure_result_clone(&copy.drawn);
        break;
#endif
    default:
        break;
    }
    return copy;
}
bool api_reply_equal(const struct api_reply *a, const struct api_reply *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case API_REPLY_RESPONSE:
        return a->response.status == b->response.status && slice_slice_pair_list_equal(a->response.headers, b->response.headers) && u8_list_equal(a->response.body, b->response.body);
    case API_REPLY_FAILED:
        return a->failed.kind == b->failed.kind && slice_equal(a->failed.message, b->failed.message);
    case API_REPLY_CALLED:
        return u8_list_api_call_failure_result_equal(&a->called, &b->called);
    case API_REPLY_DURABLE:
        return durable_completion_equal(&a->durable, &b->durable);
#if EXACT_CANVAS_DRAW
    case API_REPLY_DRAWN:
        return draw_list_draw_failure_result_equal(&a->drawn, &b->drawn);
#endif
    default:
        return true;
    }
}
int api_reply_compare(const struct api_reply *a, const struct api_reply *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case API_REPLY_RESPONSE: {
        int order = (a->response.status > b->response.status) - (a->response.status < b->response.status);
        if (!order) order = slice_slice_pair_list_compare(a->response.headers, b->response.headers);
        return order ? order : u8_list_compare(a->response.body, b->response.body);
    }
    case API_REPLY_FAILED: {
        int order = (a->failed.kind > b->failed.kind) - (a->failed.kind < b->failed.kind);
        return order ? order : slice_compare(a->failed.message, b->failed.message);
    }
    case API_REPLY_CALLED: {
        return u8_list_api_call_failure_result_compare(&a->called, &b->called);
    }
    case API_REPLY_DURABLE: {
        return durable_completion_compare(&a->durable, &b->durable);
    }
#if EXACT_CANVAS_DRAW
    case API_REPLY_DRAWN: {
        return draw_list_draw_failure_result_compare(&a->drawn, &b->drawn);
    }
#endif
    default:
        return 0;
    }
}
struct api_cause api_cause_clone(const struct api_cause *x) {
    struct api_cause copy = *x;
    switch (copy.kind) {
    case API_CAUSE_EVENT:
        copy.event = api_event_clone(&copy.event);
        break;
    case API_CAUSE_CLOCK_FIRED:
        copy.clock_fired = copy.clock_fired ? BOX(clock_firing_clone(copy.clock_fired)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool api_cause_equal(const struct api_cause *a, const struct api_cause *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case API_CAUSE_OPEN:
        return slice_equal(a->open, b->open);
    case API_CAUSE_EVENT:
        return api_event_equal(&a->event, &b->event);
    case API_CAUSE_DELIVER:
        return a->deliver == b->deliver;
    case API_CAUSE_EDIT:
        return slice_equal(a->edit, b->edit);
    case API_CAUSE_CLOCK_FIRED:
        return (a->clock_fired == b->clock_fired || (a->clock_fired && b->clock_fired && clock_firing_equal(a->clock_fired, b->clock_fired)));
    default:
        return true;
    }
}
int api_cause_compare(const struct api_cause *a, const struct api_cause *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case API_CAUSE_OPEN: {
        return slice_compare(a->open, b->open);
    }
    case API_CAUSE_EVENT: {
        return api_event_compare(&a->event, &b->event);
    }
    case API_CAUSE_DELIVER: {
        return (a->deliver > b->deliver) - (a->deliver < b->deliver);
    }
    case API_CAUSE_EDIT: {
        return slice_compare(a->edit, b->edit);
    }
    case API_CAUSE_CLOCK_FIRED: {
        return (!a->clock_fired || !b->clock_fired ? !!a->clock_fired - !!b->clock_fired : clock_firing_compare(a->clock_fired, b->clock_fired));
    }
    default:
        return 0;
    }
}
struct api_write api_write_clone(const struct api_write *x) {
    return *x;
}
bool api_write_equal(const struct api_write *a, const struct api_write *b) {
    return slice_equal(a->slot, b->slot) && slice_equal(a->value, b->value) && protocol_source_option_equal(a->source, b->source);
}
int api_write_compare(const struct api_write *a, const struct api_write *b) {
    int order = slice_compare(a->slot, b->slot);
    if (!order) order = slice_compare(a->value, b->value);
    return order ? order : protocol_source_option_compare(a->source, b->source);
}
struct api_read api_read_clone(const struct api_read *x) {
    return *x;
}
bool api_read_equal(const struct api_read *a, const struct api_read *b) {
    return a->kind == b->kind && slice_equal(a->name, b->name) && slice_equal(a->scope, b->scope);
}
int api_read_compare(const struct api_read *a, const struct api_read *b) {
    int order = (a->kind > b->kind) - (a->kind < b->kind);
    if (!order) order = slice_compare(a->name, b->name);
    return order ? order : slice_compare(a->scope, b->scope);
}
struct api_read_list api_read_list_clone(struct api_read_list x) {
    struct api_read_list copy = COPY(x);
    return copy;
}
bool api_read_list_equal(struct api_read_list a, struct api_read_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(api_read_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int api_read_list_compare(struct api_read_list a, struct api_read_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = api_read_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct api_write_list api_write_list_clone(struct api_write_list x) {
    struct api_write_list copy = COPY(x);
    return copy;
}
bool api_write_list_equal(struct api_write_list a, struct api_write_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(api_write_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int api_write_list_compare(struct api_write_list a, struct api_write_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = api_write_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct arrival_option arrival_option_clone(struct arrival_option x) {
    return x;
}
bool arrival_option_equal(struct arrival_option a, struct arrival_option b) {
    return a.some == b.some && (!a.some || arrival_equal(a.value, b.value));
}
int arrival_option_compare(struct arrival_option a, struct arrival_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return arrival_compare(a.value, b.value);
}
struct api_turn api_turn_clone(const struct api_turn *x) {
    struct api_turn copy = *x;
    copy.cause = api_cause_clone(&copy.cause);
    copy.reads = api_read_list_clone(copy.reads);
    copy.writes = api_write_list_clone(copy.writes);
    copy.released = u64_list_clone(copy.released);
    copy.cancelled = u64_list_clone(copy.cancelled);
    return copy;
}
bool api_turn_equal(const struct api_turn *a, const struct api_turn *b) {
    return a->index == b->index && api_cause_equal(&a->cause, &b->cause) && api_read_list_equal(a->reads, b->reads) && api_write_list_equal(a->writes, b->writes) && a->verdict == b->verdict && u64_list_equal(a->released, b->released) && u64_list_equal(a->cancelled, b->cancelled) && slice_equal(a->url, b->url) && arrival_option_equal(a->arrival, b->arrival);
}
int api_turn_compare(const struct api_turn *a, const struct api_turn *b) {
    int order = (a->index > b->index) - (a->index < b->index);
    if (!order) order = api_cause_compare(&a->cause, &b->cause);
    if (!order) order = api_read_list_compare(a->reads, b->reads);
    if (!order) order = api_write_list_compare(a->writes, b->writes);
    if (!order) order = (a->verdict > b->verdict) - (a->verdict < b->verdict);
    if (!order) order = u64_list_compare(a->released, b->released);
    if (!order) order = u64_list_compare(a->cancelled, b->cancelled);
    if (!order) order = slice_compare(a->url, b->url);
    return order ? order : arrival_option_compare(a->arrival, b->arrival);
}
struct deadline deadline_clone(struct deadline x) {
    return x;
}
bool deadline_equal(struct deadline a, struct deadline b) {
    return a.at_ms == b.at_ms && a.now_ms == b.now_ms && a.tolerance_ms == b.tolerance_ms;
}
int deadline_compare(struct deadline a, struct deadline b) {
    int order = (a.at_ms > b.at_ms) - (a.at_ms < b.at_ms);
    if (!order) order = (a.now_ms > b.now_ms) - (a.now_ms < b.now_ms);
    return order ? order : (a.tolerance_ms > b.tolerance_ms) - (a.tolerance_ms < b.tolerance_ms);
}
struct reply_stamp reply_stamp_clone(struct reply_stamp x) {
    return x;
}
bool reply_stamp_equal(struct reply_stamp a, struct reply_stamp b) {
    return a.value == b.value;
}
int reply_stamp_compare(struct reply_stamp a, struct reply_stamp b) {
    return (a.value > b.value) - (a.value < b.value);
}
struct construction construction_clone(struct construction x) {
    return x;
}
bool construction_equal(struct construction a, struct construction b) {
    return a.session == b.session && a.generation == b.generation && reply_stamp_equal(a.stamp, b.stamp);
}
int construction_compare(struct construction a, struct construction b) {
    int order = (a.session > b.session) - (a.session < b.session);
    if (!order) order = (a.generation > b.generation) - (a.generation < b.generation);
    return order ? order : reply_stamp_compare(a.stamp, b.stamp);
}
struct armed_deadline armed_deadline_clone(const struct armed_deadline *x) {
    return *x;
}
bool armed_deadline_equal(const struct armed_deadline *a, const struct armed_deadline *b) {
    return deadline_equal(a->time, b->time) && construction_equal(a->construction, b->construction) && a->owner == b->owner;
}
int armed_deadline_compare(const struct armed_deadline *a, const struct armed_deadline *b) {
    int order = deadline_compare(a->time, b->time);
    if (!order) order = construction_compare(a->construction, b->construction);
    return order ? order : (a->owner > b->owner) - (a->owner < b->owner);
}
struct clock_step clock_step_clone(struct clock_step x) {
    return x;
}
bool clock_step_equal(struct clock_step a, struct clock_step b) {
    return f64_option_equal(a.scheduled_ms, b.scheduled_ms) && a.by_ms == b.by_ms;
}
int clock_step_compare(struct clock_step a, struct clock_step b) {
    int order = f64_option_compare(a.scheduled_ms, b.scheduled_ms);
    return order ? order : (a.by_ms > b.by_ms) - (a.by_ms < b.by_ms);
}
struct clock_step_option clock_step_option_clone(struct clock_step_option x) {
    return x;
}
bool clock_step_option_equal(struct clock_step_option a, struct clock_step_option b) {
    return a.some == b.some && (!a.some || clock_step_equal(a.value, b.value));
}
int clock_step_option_compare(struct clock_step_option a, struct clock_step_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return clock_step_compare(a.value, b.value);
}
struct live_clock_step live_clock_step_clone(const struct live_clock_step *x) {
    struct live_clock_step copy = *x;
    copy.samples = f64_list_clone(copy.samples);
    return copy;
}
bool live_clock_step_equal(const struct live_clock_step *a, const struct live_clock_step *b) {
    return a->cutoff_ms == b->cutoff_ms && f64_list_equal(a->samples, b->samples) && a->frame_ms == b->frame_ms;
}
int live_clock_step_compare(const struct live_clock_step *a, const struct live_clock_step *b) {
    int order = (a->cutoff_ms > b->cutoff_ms) - (a->cutoff_ms < b->cutoff_ms);
    if (!order) order = f64_list_compare(a->samples, b->samples);
    return order ? order : (a->frame_ms > b->frame_ms) - (a->frame_ms < b->frame_ms);
}
struct live_clock_step_option live_clock_step_option_clone(struct live_clock_step_option x) {
    struct live_clock_step_option copy = x;
    if (copy.some) copy.value = live_clock_step_clone(&copy.value);
    return copy;
}
bool live_clock_step_option_equal(struct live_clock_step_option a, struct live_clock_step_option b) {
    return a.some == b.some && (!a.some || live_clock_step_equal(&a.value, &b.value));
}
int live_clock_step_option_compare(struct live_clock_step_option a, struct live_clock_step_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return live_clock_step_compare(&a.value, &b.value);
}
struct clock_firing clock_firing_clone(const struct clock_firing *x) {
    struct clock_firing copy = *x;
    copy.live = live_clock_step_option_clone(copy.live);
    return copy;
}
bool clock_firing_equal(const struct clock_firing *a, const struct clock_firing *b) {
    return armed_deadline_equal(&a->arm, &b->arm) && a->now_ms == b->now_ms && clock_step_option_equal(a->step, b->step) && live_clock_step_option_equal(a->live, b->live) && arrival_option_equal(a->arrival, b->arrival);
}
int clock_firing_compare(const struct clock_firing *a, const struct clock_firing *b) {
    int order = armed_deadline_compare(&a->arm, &b->arm);
    if (!order) order = (a->now_ms > b->now_ms) - (a->now_ms < b->now_ms);
    if (!order) order = clock_step_option_compare(a->step, b->step);
    if (!order) order = live_clock_step_option_compare(a->live, b->live);
    return order ? order : arrival_option_compare(a->arrival, b->arrival);
}
struct shown_identity shown_identity_clone(struct shown_identity x) {
    return x;
}
bool shown_identity_equal(struct shown_identity a, struct shown_identity b) {
    return construction_equal(a.construction, b.construction);
}
int shown_identity_compare(struct shown_identity a, struct shown_identity b) {
    return construction_compare(a.construction, b.construction);
}
struct shown_input shown_input_clone(const struct shown_input *x) {
    struct shown_input copy = *x;
    copy.event = api_event_clone(&copy.event);
    return copy;
}
bool shown_input_equal(const struct shown_input *a, const struct shown_input *b) {
    return api_event_equal(&a->event, &b->event) && a->secure_at_capture == b->secure_at_capture;
}
int shown_input_compare(const struct shown_input *a, const struct shown_input *b) {
    int order = api_event_compare(&a->event, &b->event);
    return order ? order : (a->secure_at_capture > b->secure_at_capture) - (a->secure_at_capture < b->secure_at_capture);
}
struct safe_area_insets safe_area_insets_clone(struct safe_area_insets x) {
    return x;
}
bool safe_area_insets_equal(struct safe_area_insets a, struct safe_area_insets b) {
    return a.top == b.top && a.right == b.right && a.bottom == b.bottom && a.left == b.left;
}
int safe_area_insets_compare(struct safe_area_insets a, struct safe_area_insets b) {
    int order = (a.top > b.top) - (a.top < b.top);
    if (!order) order = (a.right > b.right) - (a.right < b.right);
    if (!order) order = (a.bottom > b.bottom) - (a.bottom < b.bottom);
    return order ? order : (a.left > b.left) - (a.left < b.left);
}
struct window_frames window_frames_clone(const struct window_frames *x) {
    return *x;
}
bool window_frames_equal(const struct window_frames *a, const struct window_frames *b) {
    return segment_rect_equal(a->session, b->session) && segment_rect_equal(a->content, b->content) && segment_rect_equal(a->display, b->display) && safe_area_insets_equal(a->content_safe, b->content_safe) && a->page_zoom == b->page_zoom && f32_x4_x2_equal(&a->auxiliary, &b->auxiliary) && a->reads_auxiliary == b->reads_auxiliary;
}
int window_frames_compare(const struct window_frames *a, const struct window_frames *b) {
    int order = segment_rect_compare(a->session, b->session);
    if (!order) order = segment_rect_compare(a->content, b->content);
    if (!order) order = segment_rect_compare(a->display, b->display);
    if (!order) order = safe_area_insets_compare(a->content_safe, b->content_safe);
    if (!order) order = (a->page_zoom > b->page_zoom) - (a->page_zoom < b->page_zoom);
    if (!order) order = f32_x4_x2_compare(&a->auxiliary, &b->auxiliary);
    return order ? order : (a->reads_auxiliary > b->reads_auxiliary) - (a->reads_auxiliary < b->reads_auxiliary);
}
struct sheet_geometry sheet_geometry_clone(const struct sheet_geometry *x) {
    return *x;
}
bool sheet_geometry_equal(const struct sheet_geometry *a, const struct sheet_geometry *b) {
    return segment_rect_equal(a->pane, b->pane) && segment_rect_equal(a->presenter, b->presenter) && segment_rect_equal(a->session, b->session) && segment_rect_equal(a->display, b->display) && safe_area_insets_equal(a->pane_safe, b->pane_safe) && safe_area_insets_equal(a->presenter_safe, b->presenter_safe) && safe_area_insets_equal(a->session_safe, b->session_safe) && safe_area_insets_equal(a->content, b->content) && safe_area_insets_equal(a->screen, b->screen) && a->has_screen == b->has_screen && f32_x4_x2_equal(&a->auxiliary, &b->auxiliary) && a->reads_auxiliary == b->reads_auxiliary;
}
int sheet_geometry_compare(const struct sheet_geometry *a, const struct sheet_geometry *b) {
    int order = segment_rect_compare(a->pane, b->pane);
    if (!order) order = segment_rect_compare(a->presenter, b->presenter);
    if (!order) order = segment_rect_compare(a->session, b->session);
    if (!order) order = segment_rect_compare(a->display, b->display);
    if (!order) order = safe_area_insets_compare(a->pane_safe, b->pane_safe);
    if (!order) order = safe_area_insets_compare(a->presenter_safe, b->presenter_safe);
    if (!order) order = safe_area_insets_compare(a->session_safe, b->session_safe);
    if (!order) order = safe_area_insets_compare(a->content, b->content);
    if (!order) order = safe_area_insets_compare(a->screen, b->screen);
    if (!order) order = (a->has_screen > b->has_screen) - (a->has_screen < b->has_screen);
    if (!order) order = f32_x4_x2_compare(&a->auxiliary, &b->auxiliary);
    return order ? order : (a->reads_auxiliary > b->reads_auxiliary) - (a->reads_auxiliary < b->reads_auxiliary);
}
struct safe_area_insets_option safe_area_insets_option_clone(struct safe_area_insets_option x) {
    return x;
}
bool safe_area_insets_option_equal(struct safe_area_insets_option a, struct safe_area_insets_option b) {
    return a.some == b.some && (!a.some || safe_area_insets_equal(a.value, b.value));
}
int safe_area_insets_option_compare(struct safe_area_insets_option a, struct safe_area_insets_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return safe_area_insets_compare(a.value, b.value);
}
struct window_frames_option window_frames_option_clone(struct window_frames_option x) {
    return x;
}
bool window_frames_option_equal(struct window_frames_option a, struct window_frames_option b) {
    return a.some == b.some && (!a.some || window_frames_equal(&a.value, &b.value));
}
int window_frames_option_compare(struct window_frames_option a, struct window_frames_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return window_frames_compare(&a.value, &b.value);
}
struct window_insets window_insets_clone(const struct window_insets *x) {
    return *x;
}
bool window_insets_equal(const struct window_insets *a, const struct window_insets *b) {
    return safe_area_insets_option_equal(a->content, b->content) && safe_area_insets_option_equal(a->screen, b->screen) && window_frames_option_equal(a->frames, b->frames) && bool_option_equal(a->system_dark, b->system_dark) && bool_option_equal(a->screen_reader, b->screen_reader) && bool_option_equal(a->fullscreen, b->fullscreen) && u32_option_equal(a->display, b->display);
}
int window_insets_compare(const struct window_insets *a, const struct window_insets *b) {
    int order = safe_area_insets_option_compare(a->content, b->content);
    if (!order) order = safe_area_insets_option_compare(a->screen, b->screen);
    if (!order) order = window_frames_option_compare(a->frames, b->frames);
    if (!order) order = bool_option_compare(a->system_dark, b->system_dark);
    if (!order) order = bool_option_compare(a->screen_reader, b->screen_reader);
    if (!order) order = bool_option_compare(a->fullscreen, b->fullscreen);
    return order ? order : u32_option_compare(a->display, b->display);
}
struct reply_stamp_option reply_stamp_option_clone(struct reply_stamp_option x) {
    return x;
}
bool reply_stamp_option_equal(struct reply_stamp_option a, struct reply_stamp_option b) {
    return a.some == b.some && (!a.some || reply_stamp_equal(a.value, b.value));
}
int reply_stamp_option_compare(struct reply_stamp_option a, struct reply_stamp_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return reply_stamp_compare(a.value, b.value);
}
struct reply_epoch reply_epoch_clone(const struct reply_epoch *x) {
    return *x;
}
bool reply_epoch_equal(const struct reply_epoch *a, const struct reply_epoch *b) {
    return reply_stamp_option_equal(a->stamp, b->stamp) && a->generation == b->generation;
}
int reply_epoch_compare(const struct reply_epoch *a, const struct reply_epoch *b) {
    int order = reply_stamp_option_compare(a->stamp, b->stamp);
    return order ? order : (a->generation > b->generation) - (a->generation < b->generation);
}
struct content_owner_id content_owner_id_clone(struct content_owner_id x) {
    return x;
}
bool content_owner_id_equal(struct content_owner_id a, struct content_owner_id b) {
    return a.node == b.node && a.generation == b.generation;
}
int content_owner_id_compare(struct content_owner_id a, struct content_owner_id b) {
    int order = (a.node > b.node) - (a.node < b.node);
    return order ? order : (a.generation > b.generation) - (a.generation < b.generation);
}
struct owner_sample owner_sample_clone(struct owner_sample x) {
    return x;
}
bool owner_sample_equal(struct owner_sample a, struct owner_sample b) {
    return a.width == b.width && a.height == b.height && safe_area_insets_equal(a.safe_area, b.safe_area) && a.cover == b.cover;
}
int owner_sample_compare(struct owner_sample a, struct owner_sample b) {
    int order = (a.width > b.width) - (a.width < b.width);
    if (!order) order = (a.height > b.height) - (a.height < b.height);
    if (!order) order = safe_area_insets_compare(a.safe_area, b.safe_area);
    return order ? order : (a.cover > b.cover) - (a.cover < b.cover);
}
struct viewport_controller_margins viewport_controller_margins_clone(struct viewport_controller_margins x) {
    return x;
}
bool viewport_controller_margins_equal(struct viewport_controller_margins a, struct viewport_controller_margins b) {
    return a.left == b.left && a.right == b.right && a.first_section_top == b.first_section_top;
}
int viewport_controller_margins_compare(struct viewport_controller_margins a, struct viewport_controller_margins b) {
    int order = (a.left > b.left) - (a.left < b.left);
    if (!order) order = (a.right > b.right) - (a.right < b.right);
    return order ? order : (a.first_section_top > b.first_section_top) - (a.first_section_top < b.first_section_top);
}
struct scroll_measurement scroll_measurement_clone(const struct scroll_measurement *x) {
    return *x;
}
bool scroll_measurement_equal(const struct scroll_measurement *a, const struct scroll_measurement *b) {
    return safe_area_insets_equal(a->adjusted, b->adjusted) && segment_rect_equal(a->frame, b->frame) && segment_rect_equal(a->content, b->content);
}
int scroll_measurement_compare(const struct scroll_measurement *a, const struct scroll_measurement *b) {
    int order = safe_area_insets_compare(a->adjusted, b->adjusted);
    if (!order) order = segment_rect_compare(a->frame, b->frame);
    return order ? order : segment_rect_compare(a->content, b->content);
}
struct scroll_terms scroll_terms_clone(const struct scroll_terms *x) {
    return *x;
}
bool scroll_terms_equal(const struct scroll_terms *a, const struct scroll_terms *b) {
    return safe_area_insets_equal(a->reach, b->reach) && safe_area_insets_equal(a->overlap, b->overlap) && safe_area_insets_equal(a->keyboard, b->keyboard);
}
int scroll_terms_compare(const struct scroll_terms *a, const struct scroll_terms *b) {
    int order = safe_area_insets_compare(a->reach, b->reach);
    if (!order) order = safe_area_insets_compare(a->overlap, b->overlap);
    return order ? order : safe_area_insets_compare(a->keyboard, b->keyboard);
}
struct scroll_clearance scroll_clearance_clone(struct scroll_clearance x) {
    return x;
}
bool scroll_clearance_equal(struct scroll_clearance a, struct scroll_clearance b) {
    return safe_area_insets_equal(a.padding, b.padding) && safe_area_insets_equal(a.credit, b.credit);
}
int scroll_clearance_compare(struct scroll_clearance a, struct scroll_clearance b) {
    int order = safe_area_insets_compare(a.padding, b.padding);
    return order ? order : safe_area_insets_compare(a.credit, b.credit);
}
struct navigation_clearance navigation_clearance_clone(const struct navigation_clearance *x) {
    return *x;
}
bool navigation_clearance_equal(const struct navigation_clearance *a, const struct navigation_clearance *b) {
    return safe_area_insets_equal(a->padding, b->padding) && safe_area_insets_equal(a->credit, b->credit) && a->edges == b->edges;
}
int navigation_clearance_compare(const struct navigation_clearance *a, const struct navigation_clearance *b) {
    int order = safe_area_insets_compare(a->padding, b->padding);
    if (!order) order = safe_area_insets_compare(a->credit, b->credit);
    return order ? order : (a->edges > b->edges) - (a->edges < b->edges);
}
struct viewport_layout_env viewport_layout_env_clone(const struct viewport_layout_env *x) {
    return *x;
}
bool viewport_layout_env_equal(const struct viewport_layout_env *a, const struct viewport_layout_env *b) {
    return f32_x4_equal(&a->safe_area, &b->safe_area) && f32_x2_equal(&a->viewport, &b->viewport) && layout_regions_equal(&a->regions, &b->regions) && env_viewport_fold_equal(&a->fold, &b->fold) && a->keyboard_height == b->keyboard_height;
}
int viewport_layout_env_compare(const struct viewport_layout_env *a, const struct viewport_layout_env *b) {
    int order = f32_x4_compare(&a->safe_area, &b->safe_area);
    if (!order) order = f32_x2_compare(&a->viewport, &b->viewport);
    if (!order) order = layout_regions_compare(&a->regions, &b->regions);
    if (!order) order = env_viewport_fold_compare(&a->fold, &b->fold);
    return order ? order : (a->keyboard_height > b->keyboard_height) - (a->keyboard_height < b->keyboard_height);
}
struct viewport_layout_env viewport_layout_env_default(void) {
    return (struct viewport_layout_env){.fold = env_viewport_fold_default()};
}
struct viewport_sample viewport_sample_clone(const struct viewport_sample *x) {
    return *x;
}
bool viewport_sample_equal(const struct viewport_sample *a, const struct viewport_sample *b) {
    return a->width == b->width && a->height == b->height && a->font == b->font && safe_area_insets_equal(a->safe_area, b->safe_area) && layout_regions_equal(&a->regions, &b->regions) && a->keyboard_height == b->keyboard_height && env_viewport_fold_equal(&a->fold, &b->fold) && a->preferences == b->preferences;
}
int viewport_sample_compare(const struct viewport_sample *a, const struct viewport_sample *b) {
    int order = (a->width > b->width) - (a->width < b->width);
    if (!order) order = (a->height > b->height) - (a->height < b->height);
    if (!order) order = (a->font > b->font) - (a->font < b->font);
    if (!order) order = safe_area_insets_compare(a->safe_area, b->safe_area);
    if (!order) order = layout_regions_compare(&a->regions, &b->regions);
    if (!order) order = (a->keyboard_height > b->keyboard_height) - (a->keyboard_height < b->keyboard_height);
    if (!order) order = env_viewport_fold_compare(&a->fold, &b->fold);
    return order ? order : (a->preferences > b->preferences) - (a->preferences < b->preferences);
}
struct api_event_bool_pair api_event_bool_pair_clone(const struct api_event_bool_pair *x) {
    struct api_event_bool_pair copy = *x;
    copy.first = api_event_clone(&copy.first);
    return copy;
}
bool api_event_bool_pair_equal(const struct api_event_bool_pair *a, const struct api_event_bool_pair *b) {
    return api_event_equal(&a->first, &b->first) && a->second == b->second;
}
int api_event_bool_pair_compare(const struct api_event_bool_pair *a, const struct api_event_bool_pair *b) {
    int order = api_event_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct capability_info_reply_stamp_pair capability_info_reply_stamp_pair_clone(const struct capability_info_reply_stamp_pair *x) {
    return *x;
}
bool capability_info_reply_stamp_pair_equal(const struct capability_info_reply_stamp_pair *a, const struct capability_info_reply_stamp_pair *b) {
    return capability_info_equal(&a->first, &b->first) && reply_stamp_equal(a->second, b->second);
}
int capability_info_reply_stamp_pair_compare(const struct capability_info_reply_stamp_pair *a, const struct capability_info_reply_stamp_pair *b) {
    int order = capability_info_compare(&a->first, &b->first);
    return order ? order : reply_stamp_compare(a->second, b->second);
}
struct armed_deadline_f64_pair armed_deadline_f64_pair_clone(const struct armed_deadline_f64_pair *x) {
    return *x;
}
bool armed_deadline_f64_pair_equal(const struct armed_deadline_f64_pair *a, const struct armed_deadline_f64_pair *b) {
    return armed_deadline_equal(&a->first, &b->first) && a->second == b->second;
}
int armed_deadline_f64_pair_compare(const struct armed_deadline_f64_pair *a, const struct armed_deadline_f64_pair *b) {
    int order = armed_deadline_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct armed_deadline_f64_pair_option armed_deadline_f64_pair_option_clone(struct armed_deadline_f64_pair_option x) {
    return x;
}
bool armed_deadline_f64_pair_option_equal(struct armed_deadline_f64_pair_option a, struct armed_deadline_f64_pair_option b) {
    return a.some == b.some && (!a.some || armed_deadline_f64_pair_equal(&a.value, &b.value));
}
int armed_deadline_f64_pair_option_compare(struct armed_deadline_f64_pair_option a, struct armed_deadline_f64_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return armed_deadline_f64_pair_compare(&a.value, &b.value);
}
struct reply_epoch_option reply_epoch_option_clone(struct reply_epoch_option x) {
    return x;
}
bool reply_epoch_option_equal(struct reply_epoch_option a, struct reply_epoch_option b) {
    return a.some == b.some && (!a.some || reply_epoch_equal(&a.value, &b.value));
}
int reply_epoch_option_compare(struct reply_epoch_option a, struct reply_epoch_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return reply_epoch_compare(&a.value, &b.value);
}
struct window_intent_list window_intent_list_clone(struct window_intent_list x) {
    struct window_intent_list copy = COPY(x);
    return copy;
}
bool window_intent_list_equal(struct window_intent_list a, struct window_intent_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(window_intent_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int window_intent_list_compare(struct window_intent_list a, struct window_intent_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = window_intent_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct api_turn_list api_turn_list_clone(struct api_turn_list x) {
    struct api_turn_list copy = COPY(x);
    EACH (item, copy) *item = api_turn_clone(item);
    return copy;
}
bool api_turn_list_equal(struct api_turn_list a, struct api_turn_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(api_turn_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int api_turn_list_compare(struct api_turn_list a, struct api_turn_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = api_turn_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_content_owner_id_map u64_content_owner_id_map_clone(struct u64_content_owner_id_map x) {
    struct u64_content_owner_id_map copy = COPY(x);
    return copy;
}
bool u64_content_owner_id_map_equal(struct u64_content_owner_id_map a, struct u64_content_owner_id_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(a.at[i].key == b.at[i].key && content_owner_id_equal(a.at[i].value, b.at[i].value))) return false;
    return true;
}
int u64_content_owner_id_map_compare(struct u64_content_owner_id_map a, struct u64_content_owner_id_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (a.at[i].key > b.at[i].key) - (a.at[i].key < b.at[i].key);
        if (!order) order = content_owner_id_compare(a.at[i].value, b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct api_work_unit_u32_pair_list api_work_unit_u32_pair_list_clone(struct api_work_unit_u32_pair_list x) {
    struct api_work_unit_u32_pair_list copy = COPY(x);
    EACH (item, copy) *item = api_work_unit_u32_pair_clone(item);
    return copy;
}
bool api_work_unit_u32_pair_list_equal(struct api_work_unit_u32_pair_list a, struct api_work_unit_u32_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(api_work_unit_u32_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int api_work_unit_u32_pair_list_compare(struct api_work_unit_u32_pair_list a, struct api_work_unit_u32_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = api_work_unit_u32_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct api_work_unit_u32_pair api_work_unit_u32_pair_clone(const struct api_work_unit_u32_pair *x) {
    struct api_work_unit_u32_pair copy = *x;
    copy.first = api_work_unit_clone(&copy.first);
    return copy;
}
bool api_work_unit_u32_pair_equal(const struct api_work_unit_u32_pair *a, const struct api_work_unit_u32_pair *b) {
    return api_work_unit_equal(&a->first, &b->first) && a->second == b->second;
}
int api_work_unit_u32_pair_compare(const struct api_work_unit_u32_pair *a, const struct api_work_unit_u32_pair *b) {
    int order = api_work_unit_compare(&a->first, &b->first);
    return order ? order : (a->second > b->second) - (a->second < b->second);
}
struct api_work_unit_option api_work_unit_option_clone(struct api_work_unit_option x) {
    struct api_work_unit_option copy = x;
    if (copy.some) copy.value = api_work_unit_clone(&copy.value);
    return copy;
}
bool api_work_unit_option_equal(struct api_work_unit_option a, struct api_work_unit_option b) {
    return a.some == b.some && (!a.some || api_work_unit_equal(&a.value, &b.value));
}
int api_work_unit_option_compare(struct api_work_unit_option a, struct api_work_unit_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return api_work_unit_compare(&a.value, &b.value);
}
struct api_reply_option api_reply_option_clone(struct api_reply_option x) {
    struct api_reply_option copy = x;
    if (copy.some) copy.value = api_reply_clone(&copy.value);
    return copy;
}
bool api_reply_option_equal(struct api_reply_option a, struct api_reply_option b) {
    return a.some == b.some && (!a.some || api_reply_equal(&a.value, &b.value));
}
int api_reply_option_compare(struct api_reply_option a, struct api_reply_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return api_reply_compare(&a.value, &b.value);
}
struct u64_api_turn_pair_list u64_api_turn_pair_list_clone(struct u64_api_turn_pair_list x) {
    struct u64_api_turn_pair_list copy = COPY(x);
    EACH (item, copy) *item = u64_api_turn_pair_clone(item);
    return copy;
}
bool u64_api_turn_pair_list_equal(struct u64_api_turn_pair_list a, struct u64_api_turn_pair_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(u64_api_turn_pair_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int u64_api_turn_pair_list_compare(struct u64_api_turn_pair_list a, struct u64_api_turn_pair_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = u64_api_turn_pair_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u64_api_turn_pair u64_api_turn_pair_clone(const struct u64_api_turn_pair *x) {
    struct u64_api_turn_pair copy = *x;
    copy.second = api_turn_clone(&copy.second);
    return copy;
}
bool u64_api_turn_pair_equal(const struct u64_api_turn_pair *a, const struct u64_api_turn_pair *b) {
    return a->first == b->first && api_turn_equal(&a->second, &b->second);
}
int u64_api_turn_pair_compare(const struct u64_api_turn_pair *a, const struct u64_api_turn_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : api_turn_compare(&a->second, &b->second);
}
struct slice_durable_completion_map slice_durable_completion_map_clone(struct slice_durable_completion_map x) {
    struct slice_durable_completion_map copy = COPY(x);
    EACH (item, copy) {
        item->value = durable_completion_clone(&item->value);
    }
    return copy;
}
bool slice_durable_completion_map_equal(struct slice_durable_completion_map a, struct slice_durable_completion_map b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(slice_equal(a.at[i].key, b.at[i].key) && durable_completion_equal(&a.at[i].value, &b.at[i].value))) return false;
    return true;
}
int slice_durable_completion_map_compare(struct slice_durable_completion_map a, struct slice_durable_completion_map b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = slice_compare(a.at[i].key, b.at[i].key);
        if (!order) order = durable_completion_compare(&a.at[i].value, &b.at[i].value);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct field_choice_option field_choice_option_clone(struct field_choice_option x) {
    return x;
}
bool field_choice_option_equal(struct field_choice_option a, struct field_choice_option b) {
    return a.some == b.some && (!a.some || field_choice_equal(&a.value, &b.value));
}
int field_choice_option_compare(struct field_choice_option a, struct field_choice_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return field_choice_compare(&a.value, &b.value);
}
struct content_owner_id_option content_owner_id_option_clone(struct content_owner_id_option x) {
    return x;
}
bool content_owner_id_option_equal(struct content_owner_id_option a, struct content_owner_id_option b) {
    return a.some == b.some && (!a.some || content_owner_id_equal(a.value, b.value));
}
int content_owner_id_option_compare(struct content_owner_id_option a, struct content_owner_id_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return content_owner_id_compare(a.value, b.value);
}
struct verdict_api_write_list_pair verdict_api_write_list_pair_clone(const struct verdict_api_write_list_pair *x) {
    struct verdict_api_write_list_pair copy = *x;
    copy.second = api_write_list_clone(copy.second);
    return copy;
}
bool verdict_api_write_list_pair_equal(const struct verdict_api_write_list_pair *a, const struct verdict_api_write_list_pair *b) {
    return a->first == b->first && api_write_list_equal(a->second, b->second);
}
int verdict_api_write_list_pair_compare(const struct verdict_api_write_list_pair *a, const struct verdict_api_write_list_pair *b) {
    int order = (a->first > b->first) - (a->first < b->first);
    return order ? order : api_write_list_compare(a->second, b->second);
}
struct content_owner_id_u8_pair content_owner_id_u8_pair_clone(struct content_owner_id_u8_pair x) {
    return x;
}
bool content_owner_id_u8_pair_equal(struct content_owner_id_u8_pair a, struct content_owner_id_u8_pair b) {
    return content_owner_id_equal(a.first, b.first) && a.second == b.second;
}
int content_owner_id_u8_pair_compare(struct content_owner_id_u8_pair a, struct content_owner_id_u8_pair b) {
    int order = content_owner_id_compare(a.first, b.first);
    return order ? order : (a.second > b.second) - (a.second < b.second);
}
struct content_owner_id_u8_pair_option content_owner_id_u8_pair_option_clone(struct content_owner_id_u8_pair_option x) {
    return x;
}
bool content_owner_id_u8_pair_option_equal(struct content_owner_id_u8_pair_option a, struct content_owner_id_u8_pair_option b) {
    return a.some == b.some && (!a.some || content_owner_id_u8_pair_equal(a.value, b.value));
}
int content_owner_id_u8_pair_option_compare(struct content_owner_id_u8_pair_option a, struct content_owner_id_u8_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return content_owner_id_u8_pair_compare(a.value, b.value);
}
struct scroll_measurement_option scroll_measurement_option_clone(struct scroll_measurement_option x) {
    return x;
}
bool scroll_measurement_option_equal(struct scroll_measurement_option a, struct scroll_measurement_option b) {
    return a.some == b.some && (!a.some || scroll_measurement_equal(&a.value, &b.value));
}
int scroll_measurement_option_compare(struct scroll_measurement_option a, struct scroll_measurement_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scroll_measurement_compare(&a.value, &b.value);
}
struct content_owner_id_u8_scroll_measurement_option_triple content_owner_id_u8_scroll_measurement_option_triple_clone(const struct content_owner_id_u8_scroll_measurement_option_triple *x) {
    return *x;
}
bool content_owner_id_u8_scroll_measurement_option_triple_equal(const struct content_owner_id_u8_scroll_measurement_option_triple *a, const struct content_owner_id_u8_scroll_measurement_option_triple *b) {
    return content_owner_id_equal(a->first, b->first) && a->second == b->second && scroll_measurement_option_equal(a->third, b->third);
}
int content_owner_id_u8_scroll_measurement_option_triple_compare(const struct content_owner_id_u8_scroll_measurement_option_triple *a, const struct content_owner_id_u8_scroll_measurement_option_triple *b) {
    int order = content_owner_id_compare(a->first, b->first);
    if (!order) order = (a->second > b->second) - (a->second < b->second);
    return order ? order : scroll_measurement_option_compare(a->third, b->third);
}
struct content_owner_id_u8_scroll_measurement_option_triple_option content_owner_id_u8_scroll_measurement_option_triple_option_clone(struct content_owner_id_u8_scroll_measurement_option_triple_option x) {
    return x;
}
bool content_owner_id_u8_scroll_measurement_option_triple_option_equal(struct content_owner_id_u8_scroll_measurement_option_triple_option a, struct content_owner_id_u8_scroll_measurement_option_triple_option b) {
    return a.some == b.some && (!a.some || content_owner_id_u8_scroll_measurement_option_triple_equal(&a.value, &b.value));
}
int content_owner_id_u8_scroll_measurement_option_triple_option_compare(struct content_owner_id_u8_scroll_measurement_option_triple_option a, struct content_owner_id_u8_scroll_measurement_option_triple_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return content_owner_id_u8_scroll_measurement_option_triple_compare(&a.value, &b.value);
}
struct owner_sample_option owner_sample_option_clone(struct owner_sample_option x) {
    return x;
}
bool owner_sample_option_equal(struct owner_sample_option a, struct owner_sample_option b) {
    return a.some == b.some && (!a.some || owner_sample_equal(a.value, b.value));
}
int owner_sample_option_compare(struct owner_sample_option a, struct owner_sample_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return owner_sample_compare(a.value, b.value);
}
struct viewport_controller_margins_option viewport_controller_margins_option_clone(struct viewport_controller_margins_option x) {
    return x;
}
bool viewport_controller_margins_option_equal(struct viewport_controller_margins_option a, struct viewport_controller_margins_option b) {
    return a.some == b.some && (!a.some || viewport_controller_margins_equal(a.value, b.value));
}
int viewport_controller_margins_option_compare(struct viewport_controller_margins_option a, struct viewport_controller_margins_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return viewport_controller_margins_compare(a.value, b.value);
}
struct armed_deadline_option armed_deadline_option_clone(struct armed_deadline_option x) {
    return x;
}
bool armed_deadline_option_equal(struct armed_deadline_option a, struct armed_deadline_option b) {
    return a.some == b.some && (!a.some || armed_deadline_equal(&a.value, &b.value));
}
int armed_deadline_option_compare(struct armed_deadline_option a, struct armed_deadline_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return armed_deadline_compare(&a.value, &b.value);
}
struct api_site_option api_site_option_clone(struct api_site_option x) {
    struct api_site_option copy = x;
    if (copy.some) copy.value = api_site_clone(&copy.value);
    return copy;
}
bool api_site_option_equal(struct api_site_option a, struct api_site_option b) {
    return a.some == b.some && (!a.some || api_site_equal(&a.value, &b.value));
}
int api_site_option_compare(struct api_site_option a, struct api_site_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return api_site_compare(&a.value, &b.value);
}
struct api_turn_ref_list api_turn_ref_list_clone(struct api_turn_ref_list x) {
    struct api_turn_ref_list copy = COPY(x);
    return copy;
}
bool api_turn_ref_list_equal(struct api_turn_ref_list a, struct api_turn_ref_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!((a.at[i] == b.at[i] || (a.at[i] && b.at[i] && api_turn_equal(a.at[i], b.at[i]))))) return false;
    return true;
}
int api_turn_ref_list_compare(struct api_turn_ref_list a, struct api_turn_ref_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = (!a.at[i] || !b.at[i] ? !!a.at[i] - !!b.at[i] : api_turn_compare(a.at[i], b.at[i]));
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct deadline_option deadline_option_clone(struct deadline_option x) {
    return x;
}
bool deadline_option_equal(struct deadline_option a, struct deadline_option b) {
    return a.some == b.some && (!a.some || deadline_equal(a.value, b.value));
}
int deadline_option_compare(struct deadline_option a, struct deadline_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return deadline_compare(a.value, b.value);
}
struct scroll_clearance_option scroll_clearance_option_clone(struct scroll_clearance_option x) {
    return x;
}
bool scroll_clearance_option_equal(struct scroll_clearance_option a, struct scroll_clearance_option b) {
    return a.some == b.some && (!a.some || scroll_clearance_equal(a.value, b.value));
}
int scroll_clearance_option_compare(struct scroll_clearance_option a, struct scroll_clearance_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scroll_clearance_compare(a.value, b.value);
}
struct navigation_clearance_option navigation_clearance_option_clone(struct navigation_clearance_option x) {
    return x;
}
bool navigation_clearance_option_equal(struct navigation_clearance_option a, struct navigation_clearance_option b) {
    return a.some == b.some && (!a.some || navigation_clearance_equal(&a.value, &b.value));
}
int navigation_clearance_option_compare(struct navigation_clearance_option a, struct navigation_clearance_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return navigation_clearance_compare(&a.value, &b.value);
}
struct scroll_terms_option scroll_terms_option_clone(struct scroll_terms_option x) {
    return x;
}
bool scroll_terms_option_equal(struct scroll_terms_option a, struct scroll_terms_option b) {
    return a.some == b.some && (!a.some || scroll_terms_equal(&a.value, &b.value));
}
int scroll_terms_option_compare(struct scroll_terms_option a, struct scroll_terms_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return scroll_terms_compare(&a.value, &b.value);
}
struct verdict_arrival_option_pair verdict_arrival_option_pair_clone(struct verdict_arrival_option_pair x) {
    return x;
}
bool verdict_arrival_option_pair_equal(struct verdict_arrival_option_pair a, struct verdict_arrival_option_pair b) {
    return a.first == b.first && arrival_option_equal(a.second, b.second);
}
int verdict_arrival_option_pair_compare(struct verdict_arrival_option_pair a, struct verdict_arrival_option_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : arrival_option_compare(a.second, b.second);
}
struct window_insets_option window_insets_option_clone(struct window_insets_option x) {
    return x;
}
bool window_insets_option_equal(struct window_insets_option a, struct window_insets_option b) {
    return a.some == b.some && (!a.some || window_insets_equal(&a.value, &b.value));
}
int window_insets_option_compare(struct window_insets_option a, struct window_insets_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return window_insets_compare(&a.value, &b.value);
}
struct armed_deadline_ref_arrival_option_pair armed_deadline_ref_arrival_option_pair_clone(struct armed_deadline_ref_arrival_option_pair x) {
    return x;
}
bool armed_deadline_ref_arrival_option_pair_equal(struct armed_deadline_ref_arrival_option_pair a, struct armed_deadline_ref_arrival_option_pair b) {
    return (a.first == b.first || (a.first && b.first && armed_deadline_equal(a.first, b.first))) && arrival_option_equal(a.second, b.second);
}
int armed_deadline_ref_arrival_option_pair_compare(struct armed_deadline_ref_arrival_option_pair a, struct armed_deadline_ref_arrival_option_pair b) {
    int order = (!a.first || !b.first ? !!a.first - !!b.first : armed_deadline_compare(a.first, b.first));
    return order ? order : arrival_option_compare(a.second, b.second);
}
struct armed_deadline_ref_arrival_option_pair_option armed_deadline_ref_arrival_option_pair_option_clone(struct armed_deadline_ref_arrival_option_pair_option x) {
    return x;
}
bool armed_deadline_ref_arrival_option_pair_option_equal(struct armed_deadline_ref_arrival_option_pair_option a, struct armed_deadline_ref_arrival_option_pair_option b) {
    return a.some == b.some && (!a.some || armed_deadline_ref_arrival_option_pair_equal(a.value, b.value));
}
int armed_deadline_ref_arrival_option_pair_option_compare(struct armed_deadline_ref_arrival_option_pair_option a, struct armed_deadline_ref_arrival_option_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return armed_deadline_ref_arrival_option_pair_compare(a.value, b.value);
}
struct window_intent_option window_intent_option_clone(struct window_intent_option x) {
    return x;
}
bool window_intent_option_equal(struct window_intent_option a, struct window_intent_option b) {
    return a.some == b.some && (!a.some || window_intent_equal(&a.value, &b.value));
}
int window_intent_option_compare(struct window_intent_option a, struct window_intent_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return window_intent_compare(&a.value, &b.value);
}
struct field_choice_list field_choice_list_clone(struct field_choice_list x) {
    struct field_choice_list copy = COPY(x);
    return copy;
}
bool field_choice_list_equal(struct field_choice_list a, struct field_choice_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(field_choice_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int field_choice_list_compare(struct field_choice_list a, struct field_choice_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = field_choice_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct u8_list_api_call_failure_result_option u8_list_api_call_failure_result_option_clone(struct u8_list_api_call_failure_result_option x) {
    struct u8_list_api_call_failure_result_option copy = x;
    if (copy.some) copy.value = u8_list_api_call_failure_result_clone(&copy.value);
    return copy;
}
bool u8_list_api_call_failure_result_option_equal(struct u8_list_api_call_failure_result_option a, struct u8_list_api_call_failure_result_option b) {
    return a.some == b.some && (!a.some || u8_list_api_call_failure_result_equal(&a.value, &b.value));
}
int u8_list_api_call_failure_result_option_compare(struct u8_list_api_call_failure_result_option a, struct u8_list_api_call_failure_result_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return u8_list_api_call_failure_result_compare(&a.value, &b.value);
}
struct acknowledgement_canvas_acknowledgement_pair acknowledgement_canvas_acknowledgement_pair_clone(const struct acknowledgement_canvas_acknowledgement_pair *x) {
    struct acknowledgement_canvas_acknowledgement_pair copy = *x;
    copy.second = canvas_acknowledgement_clone(&copy.second);
    return copy;
}
bool acknowledgement_canvas_acknowledgement_pair_equal(const struct acknowledgement_canvas_acknowledgement_pair *a, const struct acknowledgement_canvas_acknowledgement_pair *b) {
    return acknowledgement_equal(a->first, b->first) && canvas_acknowledgement_equal(&a->second, &b->second);
}
int acknowledgement_canvas_acknowledgement_pair_compare(const struct acknowledgement_canvas_acknowledgement_pair *a, const struct acknowledgement_canvas_acknowledgement_pair *b) {
    int order = acknowledgement_compare(a->first, b->first);
    return order ? order : canvas_acknowledgement_compare(&a->second, &b->second);
}
struct acknowledgement_canvas_acknowledgement_pair_option acknowledgement_canvas_acknowledgement_pair_option_clone(struct acknowledgement_canvas_acknowledgement_pair_option x) {
    struct acknowledgement_canvas_acknowledgement_pair_option copy = x;
    if (copy.some) copy.value = acknowledgement_canvas_acknowledgement_pair_clone(&copy.value);
    return copy;
}
bool acknowledgement_canvas_acknowledgement_pair_option_equal(struct acknowledgement_canvas_acknowledgement_pair_option a, struct acknowledgement_canvas_acknowledgement_pair_option b) {
    return a.some == b.some && (!a.some || acknowledgement_canvas_acknowledgement_pair_equal(&a.value, &b.value));
}
int acknowledgement_canvas_acknowledgement_pair_option_compare(struct acknowledgement_canvas_acknowledgement_pair_option a, struct acknowledgement_canvas_acknowledgement_pair_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return acknowledgement_canvas_acknowledgement_pair_compare(&a.value, &b.value);
}
struct api_call_failure_kind_slice_pair api_call_failure_kind_slice_pair_clone(struct api_call_failure_kind_slice_pair x) {
    return x;
}
bool api_call_failure_kind_slice_pair_equal(struct api_call_failure_kind_slice_pair a, struct api_call_failure_kind_slice_pair b) {
    return a.first == b.first && slice_equal(a.second, b.second);
}
int api_call_failure_kind_slice_pair_compare(struct api_call_failure_kind_slice_pair a, struct api_call_failure_kind_slice_pair b) {
    int order = (a.first > b.first) - (a.first < b.first);
    return order ? order : slice_compare(a.second, b.second);
}
struct draw_box_option draw_box_option_clone(struct draw_box_option x) {
    return x;
}
bool draw_box_option_equal(struct draw_box_option a, struct draw_box_option b) {
    return a.some == b.some && (!a.some || draw_box_equal(a.value, b.value));
}
int draw_box_option_compare(struct draw_box_option a, struct draw_box_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return draw_box_compare(a.value, b.value);
}
struct draw_list_option draw_list_option_clone(struct draw_list_option x) {
    struct draw_list_option copy = x;
    if (copy.some) copy.value = draw_list_clone(&copy.value);
    return copy;
}
bool draw_list_option_equal(struct draw_list_option a, struct draw_list_option b) {
    return a.some == b.some && (!a.some || draw_list_equal(&a.value, &b.value));
}
int draw_list_option_compare(struct draw_list_option a, struct draw_list_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return draw_list_compare(&a.value, &b.value);
}
struct draw_failure_option draw_failure_option_clone(struct draw_failure_option x) {
    return x;
}
bool draw_failure_option_equal(struct draw_failure_option a, struct draw_failure_option b) {
    return a.some == b.some && (!a.some || draw_failure_equal(&a.value, &b.value));
}
int draw_failure_option_compare(struct draw_failure_option a, struct draw_failure_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return draw_failure_compare(&a.value, &b.value);
}
