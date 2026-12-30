// apple/src/drive.rs
#include "window-entries.h"
#include "session-product.h"

typedef struct loaded_loaded_core_engine_core_engine_callback drive_engine;

// The development bridge uses the externally tagged form of the engine's event and turn records.
static struct json drive_optional_text(struct slice_option text) {
    return text.some ? json_text(text.value) : json_null();
}

static struct json drive_mouse(struct mouse_release release) {
    struct json border = json_null();
    if (release.border.some)
        border = JSON_LIST(json_f64(release.border.value.at[0]), json_f64(release.border.value.at[1]));
    return OBJECT({TEXT("client"), JSON_LIST(json_f64(release.client.at[0]), json_f64(release.client.at[1]))},
                  {TEXT("border"), border}, {TEXT("modifiers"), json_u64(release.modifiers)},
                  {TEXT("detail"), json_u64(release.detail)});
}

static struct json drive_control(struct control_edit edit) {
    switch (edit.kind) {
    case CONTROL_EDIT_TOGGLE:
        return json_text(TEXT("Toggle"));
    case CONTROL_EDIT_ADJUST:
        return OBJECT({TEXT("Adjust"), OBJECT({TEXT("value"), json_f64(edit.adjust.value)},
                                              {TEXT("commit"), json_bool(edit.adjust.commit)})});
    case CONTROL_EDIT_COMMIT:
        return OBJECT({TEXT("Commit"), json_f64(edit.commit)});
    }
    UNREACHABLE("control edit");
}

static struct json drive_field(struct field_action action) {
    switch (action.kind) {
    case FIELD_ACTION_FOCUS:
    case FIELD_ACTION_BLUR: {
        bool focus = action.kind == FIELD_ACTION_FOCUS;
        struct u32_u32_pair_option pair = focus ? action.focus : action.blur;
        struct json value = json_null();
        if (pair.some)
            value = JSON_LIST(json_u64(pair.value.first), json_u64(pair.value.second));
        return OBJECT({focus ? TEXT("Focus") : TEXT("Blur"), value});
    }
    case FIELD_ACTION_CHANGE:
        return OBJECT({TEXT("Change"), json_text(action.change)});
    case FIELD_ACTION_SUBMIT:
        return json_text(TEXT("Submit"));
    case FIELD_ACTION_CONTROL:
        return OBJECT({TEXT("Control"), drive_control(action.control)});
#if ENGINE_API_CONTACT_INPUT
    case FIELD_ACTION_CONTACT: {
        static const struct slice edges[] = {TEXT("Down"), TEXT("Up"), TEXT("Cancel")};
        static const struct slice pointers[] = {TEXT("Mouse"), TEXT("Touch"), TEXT("Pen")};
        const struct contact *contact = action.contact;
        struct json value =
            OBJECT({TEXT("edge"), json_text(edges[contact->edge])}, {TEXT("at"), drive_mouse(contact->at)},
                   {TEXT("pointer"), json_text(pointers[contact->pointer])},
                   {TEXT("pressure"), json_f64(contact->pressure)});
        return OBJECT({TEXT("Contact"), value});
    }
#endif
    case FIELD_ACTION_CHOOSE: {
        const struct field_choice *choice = action.choose;
        struct json value =
            OBJECT({TEXT("node"), json_u64(choice->node)}, {TEXT("generation"), json_u64(choice->generation)},
                   {TEXT("title"), json_text(choice->title)}, {TEXT("value"), json_text(choice->value)},
                   {TEXT("enabled"), json_bool(choice->enabled)});
        return OBJECT({TEXT("Choose"), value});
    }
    case FIELD_ACTION_FILES:
        return OBJECT({TEXT("Files"), json_text(action.files)});
    case FIELD_ACTION_DIALOG: {
        const struct dialog_input *dialog = action.dialog;
        struct json release = dialog->release.some ? drive_mouse(dialog->release.value) : json_null();
        struct json value =
            OBJECT({TEXT("release"), release}, {TEXT("command"), drive_optional_text(dialog->command)},
                   {TEXT("name"), json_text(dialog->name)}, {TEXT("dialog"), json_u64(dialog->dialog)},
                   {TEXT("generation"), json_u64(dialog->generation)},
                   {TEXT("top"), drive_optional_text(dialog->top)});
        return OBJECT({TEXT("Dialog"), value});
    }
    case FIELD_ACTION_HOVER:
        return OBJECT({TEXT("Hover"), json_bool(action.hover)});
#if ENGINE_API_CONTEXT_INPUT
    case FIELD_ACTION_CONTEXT_MENU:
        return json_text(TEXT("ContextMenu"));
#endif
    }
    UNREACHABLE("field action");
}

static struct json drive_motion(struct scroll_motion motion) {
    switch (motion.kind) {
    case SCROLL_MOTION_START:
        return json_text(TEXT("Start"));
    case SCROLL_MOTION_END:
        return json_text(TEXT("End"));
    case SCROLL_MOTION_BY:
        return OBJECT({TEXT("By"), json_f64(motion.by)});
    case SCROLL_MOTION_OFFSET:
        return OBJECT({TEXT("Offset"), json_f64(motion.offset)});
    }
    UNREACHABLE("scroll motion");
}

#if EXACT_NATIVE
static struct json drive_target(struct scene_target target) {
    return OBJECT({TEXT("revision"), json_u64(target.revision)}, {TEXT("node"), json_u64(target.node)},
                  {TEXT("generation"), json_u64(target.generation)});
}

static struct json drive_native_kind(enum native_event event) {
    struct slice spelling = scene_spelling(NATIVE_EVENT_SPELLINGS, event);
    struct builder name = {};
    bool first = true;
    for (uint32_t i = 0; i < spelling.length; i++) {
        char c = spelling.at[i];
        if (c == '-' || c == '_') {
            first = true;
            continue;
        }
        put_byte(&name, first ? (char)ascii_upper(c) : c);
        first = false;
    }
    return json_text(built(&name));
}
#endif

static struct json drive_event(const struct api_event *event) {
    switch (event->kind) {
#if EXACT_NATIVE
    case API_EVENT_NATIVE: {
        struct json native = OBJECT({TEXT("target"), drive_target(event->native.target)},
                                    {TEXT("kind"), drive_native_kind(event->native.kind)},
                                    {TEXT("request"), json_u64(event->native.request)},
                                    {TEXT("value"), json_text(event->native.value)});
        return OBJECT({TEXT("Native"), native});
    }
    case API_EVENT_SUBMIT:
        return OBJECT({TEXT("Submit"), OBJECT({TEXT("target"), drive_target(event->submit.target)})});
#endif
    case API_EVENT_PRESS:
        return OBJECT({TEXT("Press"), OBJECT({TEXT("node"), json_u64(event->press.node)})});
    case API_EVENT_TEXT:
        return OBJECT({TEXT("Text"), OBJECT({TEXT("node"), json_u64(event->text.node)},
                                            {TEXT("text"), json_text(event->text.text)})});
    case API_EVENT_BACK:
        return json_text(TEXT("Back"));
    case API_EVENT_DISMISS_MODAL:
        return OBJECT({TEXT("DismissModal"),
                       OBJECT({TEXT("modal_root_visit"), json_u64(event->dismiss_modal.modal_root_visit)})});
    case API_EVENT_SCROLL: {
        struct json position = json_null();
        if (event->scroll.position.some) {
            struct api_scroll_position p = event->scroll.position.value;
            position = OBJECT({TEXT("offset"), json_f64(p.offset)}, {TEXT("maximum"), json_f64(p.maximum)});
        }
        return OBJECT({TEXT("Scroll"), OBJECT({TEXT("node"), json_u64(event->scroll.node)},
                                              {TEXT("motion"), drive_motion(event->scroll.motion)},
                                              {TEXT("position"), position})});
    }
    case API_EVENT_CLOCK: {
        struct f64_option by = event->clock.by_ms;
        return OBJECT({TEXT("Clock"), OBJECT({TEXT("by_ms"), by.some ? json_f64(by.value) : json_null()})});
    }
    case API_EVENT_OBSERVED: {
        struct scene_observation r = event->observed.record;
        struct json record =
            OBJECT({TEXT("session"), json_u64(r.session)}, {TEXT("revision"), json_u64(r.revision)},
                   {TEXT("generation"), json_u64(r.generation)}, {TEXT("node"), json_u64(r.node)},
                   {TEXT("node_generation"), json_u64(r.node_generation)},
                   {TEXT("interaction"), json_u64(r.interaction)}, {TEXT("kind"), json_u64(r.kind)},
                   {TEXT("phase"), json_u64(r.phase)}, {TEXT("value_offset"), json_u64(r.value_offset)},
                   {TEXT("value_count"), json_u64(r.value_count)});
        struct json_list bytes = {};
        EACH (byte, event->observed.value)
            PUSH(&bytes, json_u64(*byte));
        return OBJECT(
            {TEXT("Observed"), OBJECT({TEXT("record"), record}, {TEXT("value"), json_array(bytes)})});
    }
    case API_EVENT_SHOWN:
        return OBJECT({TEXT("Shown"), OBJECT({TEXT("revision"), json_u64(event->shown.revision)},
                                             {TEXT("generation"), json_u64(event->shown.generation)},
                                             {TEXT("input"), drive_event(event->shown.input)})});
    case API_EVENT_ENTER:
        return OBJECT({TEXT("Enter"), OBJECT({TEXT("node"), json_u64(event->enter.node)})});
    case API_EVENT_CONTEXT_MENU:
        return OBJECT({TEXT("ContextMenu"), OBJECT({TEXT("node"), json_u64(event->context_menu.node)})});
    case API_EVENT_KEYBOARD_HEIGHT: {
        struct f32_option p = event->keyboard_height.points;
        struct json points = p.some ? json_f64(p.value) : json_null();
        return OBJECT({TEXT("KeyboardHeight"), OBJECT({TEXT("points"), points})});
    }
    case API_EVENT_PICK:
        return OBJECT({TEXT("Pick"), OBJECT({TEXT("node"), json_u64(event->pick.node)},
                                            {TEXT("wire"), drive_optional_text(event->pick.wire)})});
    case API_EVENT_FIELD:
        return OBJECT({TEXT("Field"), OBJECT({TEXT("node"), json_u64(event->field.node)},
                                             {TEXT("action"), drive_field(event->field.action)})});
    case API_EVENT_PASTE:
        return OBJECT({TEXT("Paste"), OBJECT({TEXT("node"), json_u64(event->paste.node)},
                                             {TEXT("text"), json_text(event->paste.text)})});
    case API_EVENT_MOUSE_PRESS:
        return OBJECT(
            {TEXT("MousePress"), OBJECT({TEXT("node"), json_u64(event->mouse_press.node)},
                                        {TEXT("release"), drive_mouse(event->mouse_press.release)})});
#if !EXACT_CORE_PRODUCT
    case API_EVENT_KEY:
        return OBJECT({TEXT("Key"), OBJECT({TEXT("node"), json_u64(event->key.node)},
                                           {TEXT("key"), json_text(event->key.key)})});
    case API_EVENT_REVEAL:
        return OBJECT({TEXT("Reveal"), OBJECT({TEXT("node"), json_u64(event->reveal.node)})});
    case API_EVENT_TOUCH: {
        static const struct slice phases[] = {TEXT("Down"), TEXT("Move"), TEXT("Up")};
        const struct touch *t = &event->touch;
        struct json touch =
            OBJECT({TEXT("node"), json_u64(t->node)}, {TEXT("mount"), json_u64(t->mount)},
                   {TEXT("phase"), json_text(phases[t->phase])},
                   {TEXT("offset"), JSON_LIST(json_f64(t->offset.at[0]), json_f64(t->offset.at[1]))},
                   {TEXT("client"), JSON_LIST(json_f64(t->client.at[0]), json_f64(t->client.at[1]))});
        return OBJECT({TEXT("Touch"), touch});
    }
    case API_EVENT_VIEW:
        return OBJECT({TEXT("View"), OBJECT({TEXT("node"), json_u64(event->view.node)},
                                            {TEXT("generation"), json_u64(event->view.generation)},
                                            {TEXT("event"), json_text(event->view.event)},
                                            {TEXT("payload"), drive_optional_text(event->view.payload)})});
#endif
#if EXACT_NATIVE || EXACT_IOS
    case API_EVENT_TRAVERSE: {
        struct acknowledgement ack = event->traverse.shown;
        struct json shown =
            OBJECT({TEXT("session"), json_u64(ack.session)}, {TEXT("revision"), json_u64(ack.revision)},
                   {TEXT("generation"), json_u64(ack.generation)});
        return OBJECT({TEXT("Traverse"),
                       OBJECT({TEXT("shown"), shown}, {TEXT("outlet"), json_u64(event->traverse.outlet)},
                              {TEXT("source"), json_u64(event->traverse.source)},
                              {TEXT("destination"), json_u64(event->traverse.destination)})});
    }
#endif
    }
    UNREACHABLE("event");
}

static void drive_arrival(struct json *record, struct arrival_option arrival) {
    if (!arrival.some)
        return;
    struct json time = json_f64(arrival_ms(arrival.value));
    struct f64_option observed = arrival_observed_ms(arrival.value);
    if (observed.some)
        time = OBJECT({TEXT("ingress_ms"), time}, {TEXT("observed_ms"), json_f64(observed.value)});
    json_set(record, TEXT("arrival"), time);
}

static struct json drive_clock(const struct clock_firing *firing) {
    struct deadline time = firing->arm.time;
    struct construction source = firing->arm.construction;
    struct json deadline =
        OBJECT({TEXT("at_ms"), json_f64(time.at_ms)}, {TEXT("now_ms"), json_f64(time.now_ms)},
               {TEXT("tolerance_ms"), json_f64(time.tolerance_ms)});
    struct json construction =
        OBJECT({TEXT("session"), json_u64(source.session)}, {TEXT("generation"), json_u64(source.generation)},
               {TEXT("stamp"), json_u64(source.stamp.value)});
    struct json arm = OBJECT({TEXT("time"), deadline}, {TEXT("construction"), construction},
                             {TEXT("owner"), json_u64(firing->arm.owner)});
    struct json step = json_null();
    if (firing->step.some) {
        struct f64_option schedule = firing->step.value.scheduled_ms;
        step = OBJECT({TEXT("scheduled_ms"), schedule.some ? json_f64(schedule.value) : json_null()},
                      {TEXT("by_ms"), json_f64(firing->step.value.by_ms)});
    }
    struct json record =
        OBJECT({TEXT("arm"), arm}, {TEXT("now_ms"), json_f64(firing->now_ms)}, {TEXT("step"), step});
    if (firing->live.some) {
        struct live_clock_step live = firing->live.value;
        struct json_list samples = {};
        EACH (sample, live.samples)
            PUSH(&samples, json_f64(*sample));
        struct json value =
            OBJECT({TEXT("cutoff_ms"), json_f64(live.cutoff_ms)}, {TEXT("samples"), json_array(samples)});
        if (live.frame_ms != 0)
            json_set(&value, TEXT("frame_ms"), json_f64(live.frame_ms));
        json_set(&record, TEXT("live"), value);
    }
    drive_arrival(&record, firing->arrival);
    return record;
}

static struct json drive_cause(const struct api_cause *cause) {
    switch (cause->kind) {
    case API_CAUSE_OPEN:
        return OBJECT({TEXT("Open"), json_text(cause->open)});
    case API_CAUSE_EVENT:
        return OBJECT({TEXT("Event"), drive_event(&cause->event)});
    case API_CAUSE_DELIVER:
        return OBJECT({TEXT("Deliver"), json_u64(cause->deliver)});
    case API_CAUSE_EDIT:
        return OBJECT({TEXT("Edit"), json_text(cause->edit)});
    case API_CAUSE_CLOCK_FIRED:
        return OBJECT({TEXT("ClockFired"), drive_clock(cause->clock_fired)});
    }
    UNREACHABLE("turn cause");
}

static struct json drive_tickets(struct u64_list tickets) {
    struct json_list values = {};
    EACH (ticket, tickets)
        PUSH(&values, json_u64(*ticket));
    return json_array(values);
}

static struct json drive_turn(const struct api_turn *turn) {
    static const struct slice kinds[] = {
        [READ_KIND_STATE] = TEXT("State"),       [READ_KIND_DERIVE] = TEXT("Derive"),
        [READ_KIND_RESOURCE] = TEXT("Resource"), [READ_KIND_MUTATION] = TEXT("Mutation"),
        [READ_KIND_PARAM] = TEXT("Param"),
    };
    struct json_list reads = {}, writes = {};
    EACH (read, turn->reads)
        PUSH(&reads, OBJECT({TEXT("kind"), json_text(kinds[read->kind])},
                            {TEXT("name"), json_text(read->name)}, {TEXT("scope"), json_text(read->scope)}));
    EACH (write, turn->writes) {
        struct json source = json_null();
        if (write->source.some) {
            struct protocol_source s = write->source.value;
            source = OBJECT({TEXT("file"), json_u64(s.file)}, {TEXT("start"), json_u64(s.start)},
                            {TEXT("end"), json_u64(s.end)});
        }
        PUSH(&writes, OBJECT({TEXT("slot"), json_text(write->slot)}, {TEXT("value"), json_text(write->value)},
                             {TEXT("source"), source}));
    }
    struct json record =
        OBJECT({TEXT("index"), json_u64(turn->index)}, {TEXT("cause"), drive_cause(&turn->cause)},
               {TEXT("reads"), json_array(reads)}, {TEXT("writes"), json_array(writes)},
               {TEXT("verdict"), json_text(session_verdict_debug(turn->verdict))},
               {TEXT("released"), drive_tickets(turn->released)},
               {TEXT("cancelled"), drive_tickets(turn->cancelled)}, {TEXT("url"), json_text(turn->url)});
    drive_arrival(&record, turn->arrival);
    return record;
}

static bool drive_inspect(struct session_state_core_engine_core_engine *self, struct json *out,
                          struct slice *error) {
    drive_engine *engine = nullptr;
    if (!session_state_core_engine_core_engine_engine(self, &engine, error))
        return false;
    struct slice url = loaded_loaded_core_engine_core_engine_callback_url(engine);
    if (!session_state_core_engine_core_engine_engine(self, &engine, error))
        return false;
    struct json_list turns = {};
    EACH (turn, loaded_loaded_core_engine_core_engine_callback_turns(engine, 0))
        PUSH(&turns, drive_turn(turn));
    *out = OBJECT({TEXT("url"), json_text(url)}, {TEXT("turns"), json_array(turns)});
    return true;
}

static bool drive_site(struct session_state_core_engine_core_engine *self, uint32_t node, struct json *out,
                       struct slice *error) {
    drive_engine *engine = nullptr;
    struct answered answer = {};
    enum verdict refusal = {};
    if (!session_state_core_engine_core_engine_engine(self, &engine, error))
        return false;
    struct api_question site = {.kind = API_QUESTION_SITE, .site = {node}};
    if (!loaded_loaded_core_engine_core_engine_callback_sync(engine, site, &answer, &refusal)) {
        *out = OBJECT({TEXT("refusal"), json_text(session_verdict_debug(refusal))});
        return true;
    }
    if (answer.kind != ANSWERED_SITE) {
        *error = TEXT("site lookup returned no site; rebuild the engine");
        return false;
    }
    struct protocol_source source = answer.site.source;
    if (!session_state_core_engine_core_engine_engine(self, &engine, error))
        return false;
    struct api_question sources = {.kind = API_QUESTION_SOURCES};
    if (!loaded_loaded_core_engine_core_engine_callback_sync(engine, sources, &answer, &refusal)) {
        *error = session_verdict_debug(refusal);
        return false;
    }
    if (answer.kind != ANSWERED_TEXTS || source.file >= answer.texts.count) {
        *error = TEXT("source lookup returned no files; rebuild the engine");
        return false;
    }
    *out = OBJECT({TEXT("file"), json_text(answer.texts.at[source.file])},
                  {TEXT("start"), json_u64(source.start)}, {TEXT("end"), json_u64(source.end)});
    return true;
}

static bool drive_text(const struct json *value, struct slice key, struct slice *text) {
    const struct json *field = json_get(value, key);
    return field && json_is_text(field, text);
}

static bool drive_reply(struct session_state_core_engine_core_engine *self, const struct json *reply,
                        struct json *delivery, struct slice *error) {
    struct slice label = {}, text = {};
    if (!drive_text(reply, TEXT("to"), &label)) {
        *error = TEXT("reply needs a label");
        return false;
    }
    const struct exchange *held = slice_exchange_map_get(self->carried, label);
    if (!held) {
        *error = TEXT("reply has no issued exchange");
        return false;
    }
    struct exchange exchange = exchange_clone(held);
    struct api_reply answer = {};
    if (drive_text(reply, TEXT("failed"), &text)) {
        answer = (struct api_reply){.kind = API_REPLY_FAILED, .failed = {API_FAILURE_KIND_NETWORK, text}};
    } else {
        if (!drive_text(reply, TEXT("bytes"), &text)) {
            *error = TEXT("embed the fixture bytes");
            return false;
        }
        answer = (struct api_reply){.kind = API_REPLY_RESPONSE, .response = {200, {}, bytes_of_text(text)}};
    }
    drive_engine *engine = nullptr;
    if (!session_state_core_engine_core_engine_engine(self, &engine, error))
        return false;
    enum verdict verdict = loaded_loaded_core_engine_core_engine_callback_deliver(engine, &exchange, answer);
    *delivery = json_text(session_verdict_debug(verdict));
    return true;
}

static bool drive_work(struct session_state_core_engine_core_engine *self, const struct json *step,
                       struct slice_list *cancelled, struct slice *error) {
    drive_engine *engine = nullptr;
    if (!session_state_core_engine_core_engine_engine(self, &engine, error))
        return false;
    struct api_work_exchange_list work = loaded_loaded_core_engine_core_engine_callback_take_work(engine);
    struct json expected = json_member(step, TEXT("work"));
    struct json_list wanted = expected.kind == JSON_ARRAY ? expected.array : (struct json_list){};
    if (work.count != wanted.count) {
        *error = format("released {} requests, expected {}; inspect the slice", work.count, wanted.count);
        return false;
    }
    for (uint32_t i = 0; i < work.count; ++i) {
        const struct api_work_exchange *request = &work.at[i];
        const struct json *row = &wanted.at[i];
        struct slice url = {}, method = {}, label = {};
        if (!drive_text(row, TEXT("url"), &url) || !slice_equal(url, request->url)
            || !drive_text(row, TEXT("method"), &method) || !slice_equal(method, request->method)) {
            *error = format("unexpected request {} {}; inspect the slice", request->method, request->url);
            return false;
        }
        if (!drive_text(row, TEXT("label"), &label)) {
            *error = TEXT("work needs a label");
            return false;
        }
        slice_exchange_map_put(&self->carried, slice_copy(label), exchange_clone(&request->capability));
    }
    if (!session_state_core_engine_core_engine_engine(self, &engine, error))
        return false;
    EACH (ticket, loaded_loaded_core_engine_core_engine_callback_take_cancelled(engine)) {
        bool found = false;
        EACH (entry, self->carried) {
            if (exchange_info(&entry->value).ticket == *ticket) {
                PUSH(cancelled, entry->key);
                found = true;
                break;
            }
        }
        if (!found) {
            *error = TEXT("cancellation has no issued identity; retain the exchange label");
            return false;
        }
    }
    SORT(cancelled, slice_order);
    return true;
}

// drive.rs:34-128
bool session_state_core_engine_core_engine_drive(struct session_state_core_engine_core_engine *self,
                                                 const struct json *step, struct json *out,
                                                 struct slice *error) {
    struct json inspect = json_member(step, TEXT("inspect"));
    if (inspect.kind == JSON_BOOL && inspect.boolean)
        return drive_inspect(self, out, error);
    struct json site = json_member(step, TEXT("site"));
    uint64_t node = 0;
    if (json_is_u64(&site, &node))
        return drive_site(self, (uint32_t)node, out, error);
    struct slice url = {}, refusal = {};
    if (drive_text(step, TEXT("open"), &url)) {
        session_state_core_engine_core_engine_open(self, url);
        refusal = TAKE(&self->error);
    }
    struct json delivery = json_null();
    const struct json *reply = json_get(step, TEXT("reply"));
    if (reply && !drive_reply(self, reply, &delivery, error))
        return false;
    struct slice_list cancelled = {};
    if (!drive_work(self, step, &cancelled, error))
        return false;
    static const struct slice ids[] = {
        TEXT("list"),    TEXT("row-1"), TEXT("row-2"), TEXT("title-1"),
        TEXT("title-2"), TEXT("title"), TEXT("save"),  TEXT("error"),
    };
    struct json nodes = json_object();
    EACH (id, LIST_AT(struct slice_list, ids)) {
        drive_engine *engine = nullptr;
        if (!session_state_core_engine_core_engine_engine(self, &engine, error))
            return false;
        struct api_question find = {.kind = API_QUESTION_FIND, .find = {*id}};
        struct answered answer = {};
        enum verdict refused = {};
        if (loaded_loaded_core_engine_core_engine_callback_sync(engine, find, &answer, &refused)
            && answer.kind == ANSWERED_NODE && answer.node.some)
            json_set(&nodes, *id, json_u64(answer.node.value));
    }
    if (!drive_inspect(self, out, error))
        return false;
    json_set(out, TEXT("delivery"), delivery);
    json_set(out, TEXT("cancelled"), json_texts(cancelled));
    json_set(out, TEXT("refusal"), json_text(refusal));
    json_set(out, TEXT("nodes"), nodes);
    return true;
}

// drive.rs:133-142
// # Safety
// `bytes` is readable for `len` bytes.
struct u8_list session_state_core_engine_core_engine_drive_json(
    struct session_state_core_engine_core_engine *self, const uint8_t *bytes, size_t len) {
    struct slice text = {};
    struct slice error = {};
    struct json step = {};
    struct json value = {};
    bool ok = apple_read(bytes, len, &text, &error) && json_parse(text, &step, &error)
              && session_state_core_engine_core_engine_drive(self, &step, &value, &error);
    struct slice printed = ok ? json_print(value) : json_print(OBJECT({TEXT("error"), json_text(error)}));
    return session_state_core_engine_core_engine_output(self, printed);
}

// drive.rs:145-148
struct u8_list session_state_core_engine_core_engine_url_output(
    struct session_state_core_engine_core_engine *self) {
    struct slice url = {};
    if (self->engine.some)
        url = loaded_loaded_core_engine_core_engine_callback_url(&self->engine.value);
    return session_state_core_engine_core_engine_output(self, url);
}

// The value of `key` in a fixture row, which the row loses. An absent or non-text value is an error.
static bool drive_fixture_field(struct json *row, struct slice key, struct slice *out, struct slice *error) {
    struct slice_json_map *object = json_is_object(row);
    struct json value = {};
    if (object && slice_json_map_remove(object, key, &value) && json_is_text(&value, out))
        return true;
    *error = format("fixture needs {}; rebuild its table", key);
    return false;
}

// drive.rs:5-30, parse_fixture_rows: a JSON array of rows with `prefix`, `method` and `body` texts.
static bool drive_fixture_rows(struct slice text, struct faults_row_list *out, struct slice *error) {
    struct json value = {};
    if (!json_parse(text, &value, error))
        return false;
    struct json_list *rows = json_is_array(&value);
    if (!rows) {
        *error = TEXT("invalid type: expected a sequence");
        return false;
    }
    for (uint32_t i = 0; i < rows->count; i++) {
        struct json *row = &rows->at[i];
        struct slice prefix = {}, method = {}, body = {};
        if (!drive_fixture_field(row, TEXT("prefix"), &prefix, error)
            || !drive_fixture_field(row, TEXT("method"), &method, error)
            || !drive_fixture_field(row, TEXT("body"), &body, error))
            return false;
        struct api_reply answer = {.kind = API_REPLY_RESPONSE, .response = {200, {}, bytes_of_text(body)}};
        PUSH(out, ((struct faults_row){
                      .prefix = prefix,
                      .method = {true, method},
                      .action = {.kind = FAULTS_ACTION_ANSWER, .answer = answer},
                  }));
    }
    return true;
}

// drive.rs:162: `|e| { e.settle(0); }`.
static void drive_settle_at_zero(struct loaded_loaded_core_engine_core_engine_callback *engine) {
    loaded_loaded_core_engine_core_engine_callback_settle(engine, 0);
}

// drive.rs:156-163: the rows become the engine's faults, and the engine settles once with them.
static bool drive_install_faults(struct session_state_core_engine_core_engine *self,
                                 struct faults_row_list rows, struct slice *error) {
    struct faults faults = {};
    struct loaded_loaded_core_engine_core_engine_callback *engine = nullptr;
    if (!faults_new(rows, &faults, error)
        || !session_state_core_engine_core_engine_engine(self, &engine, error))
        return false;
    engine->faults = faults;
    self->settle = drive_settle_at_zero;
    if (!session_state_core_engine_core_engine_engine(self, &engine, error))
        return false;
    self->settle(engine);
    return true;
}

// drive.rs:153-166
// # Safety
// `bytes` is readable for `len` bytes.
bool session_state_core_engine_core_engine_install_fixtures(
    struct session_state_core_engine_core_engine *self, const uint8_t *bytes, size_t len) {
    struct slice text = {};
    struct slice error = {};
    struct faults_row_list rows = {};
    bool ok = apple_read(bytes, len, &text, &error) && drive_fixture_rows(text, &rows, &error)
              && drive_install_faults(self, rows, &error);
    struct unit_slice_result result =
        ok ? (struct unit_slice_result){.ok = true} : (struct unit_slice_result){.error = error};
    return session_state_core_engine_core_engine_record(self, result);
}
