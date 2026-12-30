// engine/core-data/src/host_facts.rs
#include "core-data.h"

#define PRODUCTION TEXT("production")
#define NO_ACTIVITIES                                                                                        \
    TEXT("{\"activities\":[],\"frequentPushesEnabled\":false,\"pushToStartActivities\":[],"                  \
         "\"pushToStartToken\":null}")
#if !EXACT_CORE_PRODUCT || EXACT_DELIVERY_CHECK
static const struct slice DELIVERY_CHECK_STATES_1[] = {TEXT("idle"), TEXT("checking"), TEXT("current"),
                                                       TEXT("selected"), TEXT("failed")};
static const struct slice_list DELIVERY_CHECK_STATES = {(void *)DELIVERY_CHECK_STATES_1, 5, 0};
#endif

static struct slice_option host_facts_literal_target(const struct plan *plan,
                                                     const struct resources_row *row);
static struct plan_value_option host_facts_project_time(const struct plan *plan, uint32_t ty,
                                                        const struct host_facts *facts);
static struct plan_value_option host_facts_project_delivery(const struct plan *plan, uint32_t ty,
                                                            const struct delivery_facts *d);

static struct plan_value_option some_value(struct plan_value value) {
    return (struct plan_value_option){true, value};
}

static struct plan_value number_value(double n) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = n};
}

static struct plan_value bool_value(bool b) {
    return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = b};
}

// The readers that project_record calls for each field name of a record.
struct time_reader {
    const struct plan *plan;
    const struct host_facts *facts;
    struct slice format_locale;
};

static struct plan_value_option read_time_field(void *context, struct slice name, uint32_t) {
    const struct time_reader *r = context;
    const struct host_facts *facts = r->facts;
    if (slice_is(name, "epochAtZero"))
        return some_value(number_value(facts->epoch_at_zero));
    if (slice_is(name, "utcOffset"))
        return some_value(number_value(facts->utc_offset));
    if (slice_is(name, "locale"))
        return some_value(plan_value_str(facts->locale));
    if (slice_is(name, "formatLocale"))
        return some_value(plan_value_str(r->format_locale));
    if (slice_is(name, "firstDayOfWeek"))
        return some_value(number_value(strings_first_day_of_week(r->format_locale)));
    if (slice_is(name, "resolvedLocale"))
        return some_value(plan_value_str(facts->resolved_locale));
    if (slice_is(name, "direction"))
        return some_value(plan_value_str(plan_direction_in(r->plan, facts->resolved_locale)));
    if (slice_is(name, "timeZone"))
        return some_value(plan_value_str(facts->time_zone));
    if (slice_is(name, "seed"))
        return some_value(number_value(facts->seed));
    return (struct plan_value_option){};
}

struct delivery_reader {
    const struct delivery_facts *d;
};

static struct plan_value_option read_delivery_field(void *context, struct slice name, uint32_t) {
    const struct delivery_facts *d = ((const struct delivery_reader *)context)->d;
    if (slice_is(name, "stream"))
        return some_value(plan_value_str(d->stream));
    if (slice_is(name, "seq"))
        return some_value(number_value((double)d->seq));
    if (slice_is(name, "embeddedSeq"))
        return some_value(number_value((double)d->embedded_seq));
    if (slice_is(name, "staged"))
        return some_value(bool_value(d->staged));
    if (slice_equal(name, PRODUCTION)) {
        if (!d->production.some)
            return (struct plan_value_option){};
        return some_value(bool_value(d->production.value));
    }
#if !EXACT_CORE_PRODUCT || EXACT_DELIVERY_CHECK
    if (slice_is(name, "checkStatus")) {
        if (d->check_status >= DELIVERY_CHECK_STATES.count)
            return (struct plan_value_option){};
        return some_value(plan_value_str(DELIVERY_CHECK_STATES.at[d->check_status]));
    }
#endif
    if (slice_is(name, "sunset"))
        return some_value(plan_value_str(d->sunset));
    if (slice_is(name, "interpreted")) {
        struct plan_value_list items = {};
        EACH (text, d->interpreted)
            PUSH(&items, plan_value_str(*text));
        return some_value(plan_value_list(items));
    }
    if (slice_is(name, "compatibilityId"))
        return some_value(plan_value_str(d->compatibility_id));
    if (slice_is(name, "version"))
        return some_value(plan_value_str(d->version));
    if (slice_is(name, "buildNumber"))
        return some_value(plan_value_str(d->build_number));
    return (struct plan_value_option){};
}

struct page_reader {
    const struct plan *plan;
    struct page_page page;
    struct slice window_name;
    bool floats_video;
};

static struct plan_value_option read_page_field(void *context, struct slice name, uint32_t) {
    const struct page_reader *r = context;
    if (slice_is(name, "name"))
        return some_value(plan_value_str(r->window_name));
    if (slice_is(name, "canShare") && NATIVE_SHARE)
        return some_value(bool_value(true));
    if (slice_is(name, "canSharePictures") && NATIVE_SHARE && !EXACT_ANDROID_SHARE)
        return some_value(bool_value(true));
#if EXACT_VIDEO_PICTURE
    if (slice_is(name, "pictureInPictureEnabled"))
        return some_value(bool_value(r->floats_video));
#endif
    if (slice_is(name, "platform")) {
        struct slice_option platform = plan_page_platform(r->plan);
        return some_value(plan_value_str(platform.some ? platform.value : HOST_PLATFORM));
    }
    return page_page_field(r->page, name);
}

// feeds.rs / host_facts.rs:76-90
struct delivery_facts delivery_facts_default(void) {
    return (struct delivery_facts){
        .stream = TEXT("embedded"),
        .production = EXACT_IOS ? (struct bool_option){true, !EXACT_IOS_DEVELOPMENT} : (struct bool_option){},
    };
}

// host_facts.rs:121-142
struct host_facts host_facts_default(void) {
    return (struct host_facts){
        .locale = TEXT("en-US"),
        .resolved_locale = TEXT("en-US"),
        .time_zone = TEXT("UTC"),
        .delivery = delivery_facts_default(),
#if EXACT_VIDEO_PICTURE
        .floats_video = true,
#endif
    };
}

// host_facts.rs:148-153
bool host_facts_is_host_resource(struct slice source) {
    return slice_in(source, "exactTime", "exactDelivery", "exactActivities", "exactSurface", "exactPage");
}

// host_facts.rs:159-163
// The sole string-literal argument of a host reader.
static struct slice_option host_facts_literal_target(const struct plan *plan,
                                                     const struct resources_row *row) {
    if (row->args.len != 1)
        return (struct slice_option){};
    return host_facts_first_string(plan, row);
}

// host_facts.rs:166-172
struct slice_option host_facts_first_string(const struct plan *plan, const struct resources_row *row) {
    if (row->args.len == 0)
        return (struct slice_option){};
    const struct args_row *arg = plan_arg(plan, row->args.start);
    struct u8_list code = plan_code_at(plan, arg->expr);
    if (code.count != 6 || code.at[0] != OPCODE_STR || code.at[5] != OPCODE_RETURN)
        return (struct slice_option){};
    uint32_t id =
        code.at[1] | (uint32_t)code.at[2] << 8 | (uint32_t)code.at[3] << 16 | (uint32_t)code.at[4] << 24;
    return (struct slice_option){true, plan_str(plan, (struct str_id){id})};
}

// host_facts.rs:175-189
struct plan_value_option host_facts_project(const struct plan *plan, const struct resources_row *row,
                                            const struct host_facts *facts) {
    if (row->each.len != 0)
        return (struct plan_value_option){};
    struct slice source = plan_str(plan, row->source);
    if (slice_is(source, "exactTime") && row->args.len == 0)
        return host_facts_project_time(plan, row->ty, facts);
    if (slice_is(source, "exactDelivery") && row->args.len == 0)
        return host_facts_project_delivery(plan, row->ty, &facts->delivery);
    if (slice_is(source, "exactActivities") && row->args.len == 0)
        return host_facts_project_activities(plan, row->ty, facts);
    if (slice_is(source, "exactSurface")) {
        struct slice_option name = host_facts_literal_target(plan, row);
        if (!name.some)
            return (struct plan_value_option){};
        const struct slice *text = slice_slice_map_get(facts->surfaces, name.value);
        return host_facts_project_surface(
            plan, row->ty, text ? (struct slice_option){true, *text} : (struct slice_option){});
    }
    return (struct plan_value_option){};
}

// host_facts.rs:191-213
static struct plan_value_option host_facts_project_time(const struct plan *plan, uint32_t ty,
                                                        const struct host_facts *facts) {
    struct time_reader r = {plan, facts, facts->format_locale.length ? facts->format_locale : facts->locale};
    return viewport_project_record(16, plan, ty, read_time_field, &r);
}

// host_facts.rs:234-247
bool host_facts_reads_window(const struct plan *plan, const struct resources_row *row,
                             struct page_page_page_page_pair_option change) {
    if (!slice_equal(plan_str(plan, row->source), PAGE_SOURCE))
        return false;
    const struct types_row *ty = plan_type(plan, row->ty);
    for (uint32_t k = 0; k < ty->fields.len; k++) {
        const struct fields_row *field = plan_field(plan, ty->fields.start + k);
        struct slice name = plan_str(plan, field->name);
        if (slice_is(name, "hasFocus")
            && (!change.some || change.value.first.has_focus != change.value.second.has_focus))
            return true;
        if (slice_is(name, "visibilityState")
            && (!change.some || change.value.first.hidden != change.value.second.hidden))
            return true;
        if (slice_is(name, "persisted")
            && (!change.some || change.value.first.persisted != change.value.second.persisted))
            return true;
        if (slice_is(name, "restores")
            && (!change.some || change.value.first.restores != change.value.second.restores))
            return true;
    }
    return false;
}

// host_facts.rs:249-254
struct plan_value_option host_facts_project_with_page(const struct plan *plan,
                                                      const struct resources_row *row,
                                                      const struct host_facts *facts) {
    if (!slice_equal(plan_str(plan, row->source), PAGE_SOURCE))
        return host_facts_project(plan, row, facts);
    return host_facts_project_page(plan, row, facts);
}

// host_facts.rs:262-284
struct plan_value_option host_facts_project_page(const struct plan *plan, const struct resources_row *row,
                                                 const struct host_facts *facts) {
    if (!slice_equal(plan_str(plan, row->source), PAGE_SOURCE) || row->args.len != 0 || row->each.len != 0)
        return (struct plan_value_option){};
    struct page_page page = facts->window_page.some ? facts->window_page.value : page_page_default();
    struct slice window_name = EXACT_HOST_APPKIT ? TEXT("main") : TEXT("");
#if EXACT_HOST_APPKIT || !EXACT_CORE_PRODUCT
    if (facts->window_name.some)
        window_name = facts->window_name.value;
#endif
#if EXACT_VIDEO_PICTURE
    struct page_reader r = {plan, page, window_name, facts->floats_video};
#else
    struct page_reader r = {plan, page, window_name, false};
#endif
    return viewport_project_record(16, plan, row->ty, read_page_field, &r);
}

// host_facts.rs:288-306
static struct plan_value_option host_facts_project_delivery(const struct plan *plan, uint32_t ty,
                                                            const struct delivery_facts *d) {
    struct delivery_reader r = {d};
    return viewport_project_record(16, plan, ty, read_delivery_field, &r);
}

// host_facts.rs:331-334
struct plan_value_option host_facts_project_activities(const struct plan *plan, uint32_t ty,
                                                       const struct host_facts *facts) {
    struct slice text = facts->activities_json.some ? facts->activities_json.value : NO_ACTIVITIES;
    return json_reader_run(plan, (struct u32_option){true, ty}, text,
                           (struct bool_option){true, facts->activities_linked}, true);
}

// host_facts.rs:336-344
struct plan_value_option host_facts_project_surface(const struct plan *plan, uint32_t ty,
                                                    struct slice_option text) {
    if (plan_type(plan, ty)->kind != TYPE_KIND_RECORD)
        return (struct plan_value_option){};
    if (!text.some)
        return core_data_zero(plan, ty);
    return json_reader_run(plan, (struct u32_option){true, ty}, text.value, (struct bool_option){}, true);
}

// host_facts.rs:359-383
struct plan_value_option json_reader_run(const struct plan *plan, struct u32_option ty, struct slice text,
                                         struct bool_option linked, bool build) {
    struct json_reader r = {
        .plan = plan, .text = text, .bytes = bytes_of_text(text), .linked = linked, .build = build};
    json_reader_ws(&r);
    struct u8_option c = json_reader_peek(&r);
    if (!c.some || c.value != '{')
        return (struct plan_value_option){};
    struct plan_value_option val = json_reader_value(&r, ty, 0, 0);
    if (!val.some)
        return (struct plan_value_option){};
    json_reader_ws(&r);
    if (r.at != r.bytes.count)
        return (struct plan_value_option){};
    return val;
}

// host_facts.rs:384-390
void json_reader_ws(struct json_reader *self) {
    while (self->at < self->bytes.count
           && (self->bytes.at[self->at] == ' ' || self->bytes.at[self->at] == '\t'
               || self->bytes.at[self->at] == '\n' || self->bytes.at[self->at] == '\r'))
        self->at++;
}

// host_facts.rs:391-393
struct u8_option json_reader_peek(const struct json_reader *self) {
    if (self->at >= self->bytes.count)
        return (struct u8_option){};
    return (struct u8_option){true, self->bytes.at[self->at]};
}

// host_facts.rs:394-398
bool json_reader_lit(struct json_reader *self, struct u8_list s) {
    size_t rest = self->bytes.count - self->at;
    if (s.count > rest)
        return false;
    for (uint32_t i = 0; i < s.count; i++)
        if (self->bytes.at[self->at + i] != s.at[i])
            return false;
    self->at += s.count;
    return true;
}

// host_facts.rs:399-406
struct bool_option json_reader_more(struct json_reader *self, uint8_t close) {
    json_reader_ws(self);
    struct u8_option b = json_reader_peek(self);
    if (!b.some || (b.value != ',' && b.value != close))
        return (struct bool_option){};
    self->at++;
    return (struct bool_option){true, b.value == ','};
}

// host_facts.rs:407-413
struct plan_value json_reader_keep(const struct json_reader *self, struct plan_value (*f)(void *context),
                                   void *context) {
    if (self->build)
        return f(context);
    return (struct plan_value){.kind = PLAN_VALUE_UNIT};
}
