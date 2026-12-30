// contract/cli/src/reminders.rs
#include "driver.h"

static bool reminders_is_time(struct slice text);

struct reminders_check {
    const struct ast_file *file;
    const struct manifest *manifest;
    struct compile_error_list errors;
};

static void reminders_call(void *context, struct slice name, struct expr_list args);
static bool reminders_notifies(const struct ast_file *file, struct slice name);
static void reminders_refuse(struct compile_error_list *errors, struct slice id, struct syntax_span span,
                             struct slice message);

// reminders.rs:10-70
bool reminders_check_manifest(const struct ast_file *file, const struct manifest *manifest,
                              struct compile_error_list *error) {
    struct reminders_check check = {file, manifest, {}};
    modules_calls(file, reminders_call, &check);
    if (check.errors.count) {
        *error = check.errors;
        return false;
    }
    return true;
}

// reminders.rs:12-67
static void reminders_call(void *context, struct slice name, struct expr_list args) {
    struct reminders_check *check = context;
    // The compiler has made one record of the call's options.
    if (args.count != 1 || args.at[0].kind != EXPR_CALL)
        return;
    if (!reminders_notifies(check->file, name))
        return;
    const struct expr_list options = args.at[0].call.args;
    struct compile_error_list *errors = &check->errors;

    const struct expr *summary = reminders_written(options, TEXT("groupSummary"));
    if (summary && !reminders_written(options, TEXT("group")))
        reminders_refuse(
            errors, TEXT("contract-module-argument"), expr_span(summary),
            TEXT("Pass `group` with `groupSummary`: a summary stands for the reminders of its group."));

    const struct expr *daily = reminders_written(options, TEXT("daily"));
    if (reminders_written(options, TEXT("at")) && daily)
        reminders_refuse(errors, TEXT("contract-module-argument"), expr_span(daily),
                         TEXT("Pass `at` for one time or `daily` for every day, not both."));

    struct slice_syntax_span_pair_option daily_text = {};
    if (daily)
        daily_text = reminders_literal(daily);
    if (daily_text.some && !reminders_is_time(daily_text.value.first))
        reminders_refuse(
            errors, TEXT("contract-module-argument"), daily_text.value.second,
            format("Write `daily` as hours and minutes from \"00:00\" to \"23:59\", as in \"08:30\", "
                   "not \"{}\".",
                   daily_text.value.first));

    const struct expr *channel = reminders_written(options, TEXT("channelId"));
    struct slice_syntax_span_pair_option channel_text = {};
    if (channel)
        channel_text = reminders_literal(channel);
    if (!channel_text.some)
        return;
    struct slice id = channel_text.value.first;
    if (!slice_equal(id, DEFAULT) && !slice_list_has(manifest_channel_ids(check->manifest), id))
        reminders_refuse(
            errors, TEXT("contract-module-declared"), channel_text.value.second,
            format("Declare the channel `{}` in `host.android.notificationChannels` of app.json, or pass "
                   "the id of a declared channel.",
                   id));
}

// Whether some notification module of `file` is called `name`.
static bool reminders_notifies(const struct ast_file *file, struct slice name) {
    EACH (m, file->modules) {
        if (slice_equal(m->name, name) && slice_equal(local_provider_interface(m->package), NOTIFICATIONS))
            return true;
    }
    return false;
}

static void reminders_refuse(struct compile_error_list *errors, struct slice id, struct syntax_span span,
                             struct slice message) {
    struct compile_error error = {TEXT("bake"), id, message, span};
    PUSH(errors, error);
}

// reminders.rs:73-77
// Whether the text is a time of day as a time field gives it, without seconds.
static bool reminders_is_time(struct slice text) {
    if (text.length != 5 || text.at[2] != ':')
        return false;
    for (uint32_t i = 0; i < 5; i++) {
        if (i != 2 && !is_ascii_digit((uint8_t)text.at[i]))
            return false;
    }
    bool hours_below_24 = text.at[0] < '2' || (text.at[0] == '2' && text.at[1] < '4');
    return hours_below_24 && text.at[3] < '6';
}

// reminders.rs:80-88
const struct expr *reminders_written(struct expr_list options, struct slice option) {
    EACH (arg, options) {
        if (arg->kind == EXPR_NAMED_ARG && slice_equal(arg->named_arg.name, option)
            && arg->named_arg.value->kind == EXPR_SOME)
            return arg->named_arg.value->some.value;
    }
    return nullptr;
}

// reminders.rs:90-99
struct slice_syntax_span_pair_option reminders_literal(const struct expr *value) {
    if (value->kind == EXPR_STR)
        return (struct slice_syntax_span_pair_option){true, {value->str.text, value->str.span}};
    if (value->kind == EXPR_TEMPLATE && value->template.parts.count == 1
        && value->template.parts.at[0].kind == TEMPLATE_PART_TEXT)
        return (struct slice_syntax_span_pair_option){
            true, {value->template.parts.at[0].text, value->template.span}};
    return (struct slice_syntax_span_pair_option){};
}
