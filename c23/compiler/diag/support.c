// Copies, equality and order of the types of diag.h.
#include "diag.h"

struct fixture_file fixture_file_clone(const struct fixture_file *x) {
    struct fixture_file copy = *x;
    copy.bytes = u8_list_clone(copy.bytes);
    return copy;
}
bool fixture_file_equal(const struct fixture_file *a, const struct fixture_file *b) {
    return slice_equal(a->path, b->path) && u8_list_equal(a->bytes, b->bytes);
}
int fixture_file_compare(const struct fixture_file *a, const struct fixture_file *b) {
    int order = slice_compare(a->path, b->path);
    return order ? order : u8_list_compare(a->bytes, b->bytes);
}
struct id id_clone(const struct id *x) {
    return *x;
}
bool id_equal(const struct id *a, const struct id *b) {
    return slice_equal(a->name, b->name) && a->class == b->class && a->severity == b->severity && slice_equal(a->title, b->title);
}
int id_compare(const struct id *a, const struct id *b) {
    int order = slice_compare(a->name, b->name);
    if (!order) order = (a->class > b->class) - (a->class < b->class);
    if (!order) order = (a->severity > b->severity) - (a->severity < b->severity);
    return order ? order : slice_compare(a->title, b->title);
}
struct fixture_file_list fixture_file_list_clone(struct fixture_file_list x) {
    struct fixture_file_list copy = COPY(x);
    EACH (item, copy) *item = fixture_file_clone(item);
    return copy;
}
bool fixture_file_list_equal(struct fixture_file_list a, struct fixture_file_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(fixture_file_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int fixture_file_list_compare(struct fixture_file_list a, struct fixture_file_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = fixture_file_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct diag_catalog_entry diag_catalog_entry_clone(const struct diag_catalog_entry *x) {
    struct diag_catalog_entry copy = *x;
    copy.input = fixture_file_list_clone(copy.input);
    copy.repaired = fixture_file_list_clone(copy.repaired);
    return copy;
}
bool diag_catalog_entry_equal(const struct diag_catalog_entry *a, const struct diag_catalog_entry *b) {
    return id_equal(&a->id, &b->id) && slice_equal(a->layer, b->layer) && slice_equal(a->rule, b->rule) && fixture_file_list_equal(a->input, b->input) && slice_equal(a->record, b->record) && fixture_file_list_equal(a->repaired, b->repaired);
}
int diag_catalog_entry_compare(const struct diag_catalog_entry *a, const struct diag_catalog_entry *b) {
    int order = id_compare(&a->id, &b->id);
    if (!order) order = slice_compare(a->layer, b->layer);
    if (!order) order = slice_compare(a->rule, b->rule);
    if (!order) order = fixture_file_list_compare(a->input, b->input);
    if (!order) order = slice_compare(a->record, b->record);
    return order ? order : fixture_file_list_compare(a->repaired, b->repaired);
}
struct diag_range diag_range_clone(const struct diag_range *x) {
    return *x;
}
bool diag_range_equal(const struct diag_range *a, const struct diag_range *b) {
    return slice_equal(a->file, b->file) && a->start == b->start && a->end == b->end && a->line == b->line && a->column == b->column;
}
int diag_range_compare(const struct diag_range *a, const struct diag_range *b) {
    int order = slice_compare(a->file, b->file);
    if (!order) order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    if (!order) order = (a->line > b->line) - (a->line < b->line);
    return order ? order : (a->column > b->column) - (a->column < b->column);
}
struct diag_related diag_related_clone(const struct diag_related *x) {
    return *x;
}
bool diag_related_equal(const struct diag_related *a, const struct diag_related *b) {
    return diag_range_equal(&a->range, &b->range) && slice_equal(a->note, b->note);
}
int diag_related_compare(const struct diag_related *a, const struct diag_related *b) {
    int order = diag_range_compare(&a->range, &b->range);
    return order ? order : slice_compare(a->note, b->note);
}
struct host_fact host_fact_clone(const struct host_fact *x) {
    return *x;
}
bool host_fact_equal(const struct host_fact *a, const struct host_fact *b) {
    return slice_equal(a->host, b->host) && slice_equal(a->fact, b->fact);
}
int host_fact_compare(const struct host_fact *a, const struct host_fact *b) {
    int order = slice_compare(a->host, b->host);
    return order ? order : slice_compare(a->fact, b->fact);
}
struct diag_file_edit_list diag_file_edit_list_clone(struct diag_file_edit_list x) {
    struct diag_file_edit_list copy = COPY(x);
    EACH (item, copy) *item = diag_file_edit_clone(item);
    return copy;
}
bool diag_file_edit_list_equal(struct diag_file_edit_list a, struct diag_file_edit_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(diag_file_edit_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int diag_file_edit_list_compare(struct diag_file_edit_list a, struct diag_file_edit_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = diag_file_edit_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct diag_action diag_action_clone(const struct diag_action *x) {
    struct diag_action copy = *x;
    switch (copy.kind) {
    case DIAG_ACTION_EDIT:
        copy.edit.files = diag_file_edit_list_clone(copy.edit.files);
        break;
    case DIAG_ACTION_COMMAND:
        copy.command.argv = slice_list_clone(copy.command.argv);
        break;
    default:
        break;
    }
    return copy;
}
bool diag_action_equal(const struct diag_action *a, const struct diag_action *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case DIAG_ACTION_EDIT:
        return diag_file_edit_list_equal(a->edit.files, b->edit.files);
    case DIAG_ACTION_COMMAND:
        return slice_list_equal(a->command.argv, b->command.argv);
    default:
        return true;
    }
}
int diag_action_compare(const struct diag_action *a, const struct diag_action *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case DIAG_ACTION_EDIT: {
        return diag_file_edit_list_compare(a->edit.files, b->edit.files);
    }
    case DIAG_ACTION_COMMAND: {
        return slice_list_compare(a->command.argv, b->command.argv);
    }
    default:
        return 0;
    }
}
struct diag_fix diag_fix_clone(const struct diag_fix *x) {
    struct diag_fix copy = *x;
    copy.action = diag_action_clone(&copy.action);
    return copy;
}
bool diag_fix_equal(const struct diag_fix *a, const struct diag_fix *b) {
    return slice_equal(a->title, b->title) && a->applicability == b->applicability && diag_action_equal(&a->action, &b->action);
}
int diag_fix_compare(const struct diag_fix *a, const struct diag_fix *b) {
    int order = slice_compare(a->title, b->title);
    if (!order) order = (a->applicability > b->applicability) - (a->applicability < b->applicability);
    return order ? order : diag_action_compare(&a->action, &b->action);
}
struct diag_replacement_list diag_replacement_list_clone(struct diag_replacement_list x) {
    struct diag_replacement_list copy = COPY(x);
    return copy;
}
bool diag_replacement_list_equal(struct diag_replacement_list a, struct diag_replacement_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(diag_replacement_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int diag_replacement_list_compare(struct diag_replacement_list a, struct diag_replacement_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = diag_replacement_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct diag_file_edit diag_file_edit_clone(const struct diag_file_edit *x) {
    struct diag_file_edit copy = *x;
    copy.replacements = diag_replacement_list_clone(copy.replacements);
    return copy;
}
bool diag_file_edit_equal(const struct diag_file_edit *a, const struct diag_file_edit *b) {
    return slice_equal(a->file, b->file) && slice_equal(a->revision, b->revision) && diag_replacement_list_equal(a->replacements, b->replacements);
}
int diag_file_edit_compare(const struct diag_file_edit *a, const struct diag_file_edit *b) {
    int order = slice_compare(a->file, b->file);
    if (!order) order = slice_compare(a->revision, b->revision);
    return order ? order : diag_replacement_list_compare(a->replacements, b->replacements);
}
struct diag_replacement diag_replacement_clone(const struct diag_replacement *x) {
    return *x;
}
bool diag_replacement_equal(const struct diag_replacement *a, const struct diag_replacement *b) {
    return a->start == b->start && a->end == b->end && slice_equal(a->text, b->text);
}
int diag_replacement_compare(const struct diag_replacement *a, const struct diag_replacement *b) {
    int order = (a->start > b->start) - (a->start < b->start);
    if (!order) order = (a->end > b->end) - (a->end < b->end);
    return order ? order : slice_compare(a->text, b->text);
}
struct diag_range_option diag_range_option_clone(struct diag_range_option x) {
    return x;
}
bool diag_range_option_equal(struct diag_range_option a, struct diag_range_option b) {
    return a.some == b.some && (!a.some || diag_range_equal(&a.value, &b.value));
}
int diag_range_option_compare(struct diag_range_option a, struct diag_range_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return diag_range_compare(&a.value, &b.value);
}
struct diag_related_list diag_related_list_clone(struct diag_related_list x) {
    struct diag_related_list copy = COPY(x);
    return copy;
}
bool diag_related_list_equal(struct diag_related_list a, struct diag_related_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(diag_related_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int diag_related_list_compare(struct diag_related_list a, struct diag_related_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = diag_related_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct host_fact_option host_fact_option_clone(struct host_fact_option x) {
    return x;
}
bool host_fact_option_equal(struct host_fact_option a, struct host_fact_option b) {
    return a.some == b.some && (!a.some || host_fact_equal(&a.value, &b.value));
}
int host_fact_option_compare(struct host_fact_option a, struct host_fact_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return host_fact_compare(&a.value, &b.value);
}
struct diag_fix_list diag_fix_list_clone(struct diag_fix_list x) {
    struct diag_fix_list copy = COPY(x);
    EACH (item, copy) *item = diag_fix_clone(item);
    return copy;
}
bool diag_fix_list_equal(struct diag_fix_list a, struct diag_fix_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(diag_fix_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int diag_fix_list_compare(struct diag_fix_list a, struct diag_fix_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = diag_fix_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct diag_diagnostic_list diag_diagnostic_list_clone(struct diag_diagnostic_list x) {
    struct diag_diagnostic_list copy = COPY(x);
    EACH (item, copy) *item = diag_diagnostic_clone(item);
    return copy;
}
bool diag_diagnostic_list_equal(struct diag_diagnostic_list a, struct diag_diagnostic_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(diag_diagnostic_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int diag_diagnostic_list_compare(struct diag_diagnostic_list a, struct diag_diagnostic_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = diag_diagnostic_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct diag_diagnostic diag_diagnostic_clone(const struct diag_diagnostic *x) {
    struct diag_diagnostic copy = *x;
    copy.related = diag_related_list_clone(copy.related);
    copy.fixes = diag_fix_list_clone(copy.fixes);
    copy.consequences = diag_diagnostic_list_clone(copy.consequences);
    return copy;
}
bool diag_diagnostic_equal(const struct diag_diagnostic *a, const struct diag_diagnostic *b) {
    return slice_equal(a->id, b->id) && a->class == b->class && a->severity == b->severity && slice_equal(a->message, b->message) && diag_range_option_equal(a->range, b->range) && slice_option_equal(a->lost, b->lost) && slice_option_equal(a->expected, b->expected) && slice_option_equal(a->actual, b->actual) && diag_related_list_equal(a->related, b->related) && host_fact_option_equal(a->host_fact, b->host_fact) && diag_fix_list_equal(a->fixes, b->fixes) && slice_equal(a->doc, b->doc) && diag_diagnostic_list_equal(a->consequences, b->consequences);
}
int diag_diagnostic_compare(const struct diag_diagnostic *a, const struct diag_diagnostic *b) {
    int order = slice_compare(a->id, b->id);
    if (!order) order = (a->class > b->class) - (a->class < b->class);
    if (!order) order = (a->severity > b->severity) - (a->severity < b->severity);
    if (!order) order = slice_compare(a->message, b->message);
    if (!order) order = diag_range_option_compare(a->range, b->range);
    if (!order) order = slice_option_compare(a->lost, b->lost);
    if (!order) order = slice_option_compare(a->expected, b->expected);
    if (!order) order = slice_option_compare(a->actual, b->actual);
    if (!order) order = diag_related_list_compare(a->related, b->related);
    if (!order) order = host_fact_option_compare(a->host_fact, b->host_fact);
    if (!order) order = diag_fix_list_compare(a->fixes, b->fixes);
    if (!order) order = slice_compare(a->doc, b->doc);
    return order ? order : diag_diagnostic_list_compare(a->consequences, b->consequences);
}
struct diag_catalog_entry_list diag_catalog_entry_list_clone(struct diag_catalog_entry_list x) {
    struct diag_catalog_entry_list copy = COPY(x);
    EACH (item, copy) *item = diag_catalog_entry_clone(item);
    return copy;
}
bool diag_catalog_entry_list_equal(struct diag_catalog_entry_list a, struct diag_catalog_entry_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(diag_catalog_entry_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int diag_catalog_entry_list_compare(struct diag_catalog_entry_list a, struct diag_catalog_entry_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = diag_catalog_entry_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct id_list id_list_clone(struct id_list x) {
    struct id_list copy = COPY(x);
    return copy;
}
bool id_list_equal(struct id_list a, struct id_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(id_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int id_list_compare(struct id_list a, struct id_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = id_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
