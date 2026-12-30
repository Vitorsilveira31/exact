// engine/core-fetch/src/select.rs
#include "core-fetch.h"

static struct plan_value_option_select_counts_pair select_with_failure_bound_page(
    struct u8_list body, const struct select_selection *selection, struct bound_page policy,
    struct mapped_field_failure_option *failure, bool *shifted_out, struct select_document *doc);
static struct plan_value_option_select_counts_pair select_with_failure_converted(
    struct u8_list body, const struct select_selection *selection, struct converted policy,
    struct mapped_field_failure_option *failure, bool *shifted_out, struct select_document *doc);

struct select_pointer_child {
    const struct select_selection *selection;
    size_t level, depth;
    struct plan_value_option found;
};

struct select_root_members {
    const struct select_selection *selection;
    struct plan_value_option value;
    bool errors;
};

struct select_projected {
    const struct select_selection *selection;
    bool twice;
    const struct select_document *doc;
    bool *shifted_out;
};

struct select_children_bound_page {
    bool (*matched)(void *context, struct core_fetch_select_reader_bound_page *, size_t,
                    struct core_fault *error);
    void *context;
    size_t depth;
    struct size_option named;
};

struct select_children_converted {
    bool (*matched)(void *context, struct core_fetch_select_reader_converted *, size_t,
                    struct core_fault *error);
    void *context;
    size_t depth;
    struct size_option named;
};

static bool select_bad_record(struct core_fault *error) {
    *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_RECORD};
    return false;
}

// select/paged.rs reads a cursor only with the Spelled and Mapped policies, so a `Page` is read whole.
static bool select_document_bound_page(const struct select_document *doc,
                                       struct core_fetch_select_reader_bound_page *reader,
                                       const struct select_selection *selection,
                                       struct plan_value_option *out, struct core_fault *error) {
    if (doc->self)
        UNREACHABLE("a Page reply is never read with a cursor");
    return core_fetch_select_reader_bound_page_document(reader, selection, out, error);
}

// select/paged.rs reads a cursor only with the Spelled and Mapped policies, never with `Converted`.
static bool select_document_converted(const struct select_document *doc,
                                      struct core_fetch_select_reader_converted *reader,
                                      const struct select_selection *selection, struct plan_value_option *out,
                                      struct core_fault *error) {
    if (doc->self)
        UNREACHABLE("a Converted reply is never read with a cursor");
    return core_fetch_select_reader_converted_document(reader, selection, out, error);
}

static bool select_projected_bound_page(void *context, struct core_fetch_select_reader_bound_page *reader,
                                        struct plan_value_option *out, struct core_fault *error) {
    const struct select_projected *projection = context;
    struct select_selection selected = *projection->selection;
    selected.errors = projection->selection->errors && !projection->twice;
    bool ok = select_document_bound_page(projection->doc, reader, &selected, out, error);
    if (projection->shifted_out)
        *projection->shifted_out |= reader->shifted;
    return ok;
}

static bool select_projected_converted(void *context, struct core_fetch_select_reader_converted *reader,
                                       struct plan_value_option *out, struct core_fault *error) {
    const struct select_projected *projection = context;
    struct select_selection selected = *projection->selection;
    selected.errors = projection->selection->errors && !projection->twice;
    bool ok = select_document_converted(projection->doc, reader, &selected, out, error);
    if (projection->shifted_out)
        *projection->shifted_out |= reader->shifted;
    return ok;
}

static bool select_errors_only_converted(void *context, struct core_fetch_select_reader_converted *reader,
                                         bool *out, struct core_fault *error) {
    (void)context;
    return core_fetch_select_reader_converted_errors_only(reader, out, error);
}

static bool select_errors_member_converted(void *context, struct core_fetch_select_reader_converted *reader,
                                           struct size_option index, struct core_fault *error) {
    bool *errors = context;
    if (!index.some)
        return core_fetch_select_reader_converted_skip(reader, 1, error);
    return core_fetch_select_reader_converted_nonempty_array(reader, 1, errors, error);
}

static bool select_pointer_child_bound_page(void *context, struct core_fetch_select_reader_bound_page *reader,
                                            size_t index, struct core_fault *error) {
    (void)index;
    struct select_pointer_child *child = context;
    return core_fetch_select_reader_bound_page_pointer(reader, child->selection, child->level + 1,
                                                       child->depth + 1, &child->found, error);
}

static bool select_pointer_child_converted(void *context, struct core_fetch_select_reader_converted *reader,
                                           size_t index, struct core_fault *error) {
    (void)index;
    struct select_pointer_child *child = context;
    return core_fetch_select_reader_converted_pointer(reader, child->selection, child->level + 1,
                                                      child->depth + 1, &child->found, error);
}

static bool select_root_member_bound_page(void *context, struct core_fetch_select_reader_bound_page *reader,
                                          struct size_option index, struct core_fault *error) {
    struct select_root_members *members = context;
    if (!index.some)
        return core_fetch_select_reader_bound_page_skip(reader, 1, error);
    if (index.value == 0)
        return core_fetch_select_reader_bound_page_pointer(reader, members->selection, 1, 1, &members->value,
                                                           error);
    return core_fetch_select_reader_bound_page_nonempty_array(reader, 1, &members->errors, error);
}

static bool select_root_member_converted(void *context, struct core_fetch_select_reader_converted *reader,
                                         struct size_option index, struct core_fault *error) {
    struct select_root_members *members = context;
    if (!index.some)
        return core_fetch_select_reader_converted_skip(reader, 1, error);
    if (index.value == 0)
        return core_fetch_select_reader_converted_pointer(reader, members->selection, 1, 1, &members->value,
                                                          error);
    return core_fetch_select_reader_converted_nonempty_array(reader, 1, &members->errors, error);
}

static bool select_children_member_bound_page(void *context,
                                              struct core_fetch_select_reader_bound_page *reader,
                                              struct size_option index, struct core_fault *error) {
    struct select_children_bound_page *visit = context;
    if (index.some)
        return visit->matched(visit->context, reader, index.value, error);
    return core_fetch_select_reader_bound_page_skip(reader, visit->depth + 1, error);
}

static bool select_children_element_bound_page(void *context,
                                               struct core_fetch_select_reader_bound_page *reader, size_t i,
                                               struct core_fault *error) {
    struct select_children_bound_page *visit = context;
    if (visit->named.some && visit->named.value == i)
        return visit->matched(visit->context, reader, 0, error);
    return core_fetch_select_reader_bound_page_skip(reader, visit->depth + 1, error);
}

static bool select_children_member_converted(void *context, struct core_fetch_select_reader_converted *reader,
                                             struct size_option index, struct core_fault *error) {
    struct select_children_converted *visit = context;
    if (index.some)
        return visit->matched(visit->context, reader, index.value, error);
    return core_fetch_select_reader_converted_skip(reader, visit->depth + 1, error);
}

static bool select_children_element_converted(void *context,
                                              struct core_fetch_select_reader_converted *reader, size_t i,
                                              struct core_fault *error) {
    struct select_children_converted *visit = context;
    if (visit->named.some && visit->named.value == i)
        return visit->matched(visit->context, reader, 0, error);
    return core_fetch_select_reader_converted_skip(reader, visit->depth + 1, error);
}

// select.rs:82-93
struct plan_value_option_bool_pair select_listed(struct u8_list body,
                                                 const struct select_selection *selection) {
    bool shifted = false;
    struct mapped_field_failure_option failure = {};
    struct select_document whole = {};
    struct plan_value_option_select_counts_pair result =
        select_with_failure_converted(body, selection, (struct converted){}, &failure, &shifted, &whole);
    return (struct plan_value_option_bool_pair){result.first, shifted};
}

// select.rs:95-101
struct plan_value_option_select_counts_pair select_with(struct u8_list body,
                                                        const struct select_selection *selection,
                                                        struct bound_page policy) {
    struct select_document whole = {};
    return select_with_by(body, selection, policy, &whole);
}

// select.rs:103-110
struct plan_value_option_select_counts_pair select_with_by(struct u8_list body,
                                                           const struct select_selection *selection,
                                                           struct bound_page policy,
                                                           struct select_document *doc) {
    struct mapped_field_failure_option failure = {};
    return select_with_failure_bound_page(body, selection, policy, &failure, nullptr, doc);
}

// select.rs:146-189
static struct plan_value_option_select_counts_pair select_with_failure_bound_page(
    struct u8_list body, const struct select_selection *selection, struct bound_page policy,
    struct mapped_field_failure_option *failure, bool *shifted_out, struct select_document *doc) {
    // Page never sets a failure: its FLAT_FAILURE is false.
    (void)failure;
    struct select_counts counts = {};
    // A root that is both projected and checked for errors is read twice.
    const struct slice *first = FIRST(selection->pointer);
    bool twice = selection->errors && (!first || slice_is(*first, "errors"));
    struct select_projected projection = {selection, twice, doc, shifted_out};
    struct plan_value_option value = {};
    struct core_fault fault = {};
    bool ok = select_read_bound_page_plan_value_option_core_fault_result(
        body, &counts, policy, select_projected_bound_page, &projection, &value, &fault);
    if (twice) {
        bool errors = false;
        struct core_fault errors_fault = {};
        bool errors_ok = select_read_converted_bool_core_fault_result(body, &counts, (struct converted){},
                                                                      select_errors_only_converted, nullptr,
                                                                      &errors, &errors_fault);
        if (!errors_ok || errors)
            value = (struct plan_value_option){};
    }
    return (struct plan_value_option_select_counts_pair){ok ? value : (struct plan_value_option){}, counts};
}

// select.rs:146-189
static struct plan_value_option_select_counts_pair select_with_failure_converted(
    struct u8_list body, const struct select_selection *selection, struct converted policy,
    struct mapped_field_failure_option *failure, bool *shifted_out, struct select_document *doc) {
    // Converted never sets a failure: its FLAT_FAILURE is false.
    (void)failure;
    struct select_counts counts = {};
    // A root that is both projected and checked for errors is read twice.
    const struct slice *first = FIRST(selection->pointer);
    bool twice = selection->errors && (!first || slice_is(*first, "errors"));
    struct select_projected projection = {selection, twice, doc, shifted_out};
    struct plan_value_option value = {};
    struct core_fault fault = {};
    bool ok = select_read_converted_plan_value_option_core_fault_result(
        body, &counts, policy, select_projected_converted, &projection, &value, &fault);
    if (twice) {
        bool errors = false;
        struct core_fault errors_fault = {};
        bool errors_ok = select_read_converted_bool_core_fault_result(body, &counts, (struct converted){},
                                                                      select_errors_only_converted, nullptr,
                                                                      &errors, &errors_fault);
        if (!errors_ok || errors)
            value = (struct plan_value_option){};
    }
    return (struct plan_value_option_select_counts_pair){ok ? value : (struct plan_value_option){}, counts};
}

// select.rs:192-215
bool select_read_bound_page_plan_value_option_core_fault_result(
    struct u8_list body, struct select_counts *counts, struct bound_page policy,
    bool (*f)(void *context, struct core_fetch_select_reader_bound_page *, struct plan_value_option *out,
              struct core_fault *error),
    void *context, struct plan_value_option *out, struct core_fault *error) {
    struct core_fetch_select_reader_bound_page reader = core_fetch_select_reader_bound_page_new(body, policy);
    (void)counts;
    return f(context, &reader, out, error);
}

// select.rs:192-215
bool select_read_converted_bool_core_fault_result(struct u8_list body, struct select_counts *counts,
                                                  struct converted policy,
                                                  bool (*f)(void *context,
                                                            struct core_fetch_select_reader_converted *,
                                                            bool *out, struct core_fault *error),
                                                  void *context, bool *out, struct core_fault *error) {
    struct core_fetch_select_reader_converted reader = core_fetch_select_reader_converted_new(body, policy);
    (void)counts;
    return f(context, &reader, out, error);
}

// select.rs:192-215
bool select_read_converted_plan_value_option_core_fault_result(
    struct u8_list body, struct select_counts *counts, struct converted policy,
    bool (*f)(void *context, struct core_fetch_select_reader_converted *, struct plan_value_option *out,
              struct core_fault *error),
    void *context, struct plan_value_option *out, struct core_fault *error) {
    struct core_fetch_select_reader_converted reader = core_fetch_select_reader_converted_new(body, policy);
    (void)counts;
    return f(context, &reader, out, error);
}

// select.rs:218-233
struct core_fetch_select_reader_bound_page core_fetch_select_reader_bound_page_new(
    struct u8_list body, struct bound_page numbers) {
    size_t limit = (size_t)body.count + 1;
    return (struct core_fetch_select_reader_bound_page){
        .json = core_http_json_json_u8_list_new(body, limit),
        .limit = limit,
        .numbers = numbers,
    };
}

// select.rs:218-233
struct core_fetch_select_reader_converted core_fetch_select_reader_converted_new(struct u8_list body,
                                                                                 struct converted numbers) {
    size_t limit = (size_t)body.count + 1;
    return (struct core_fetch_select_reader_converted){
        .json = core_http_json_json_u8_list_new(body, limit),
        .limit = limit,
        .numbers = numbers,
    };
}

// select.rs:235-239
bool core_fetch_select_reader_bound_page_document(struct core_fetch_select_reader_bound_page *self,
                                                  const struct select_selection *selection,
                                                  struct plan_value_option *out, struct core_fault *error) {
    struct plan_value_option_bool_pair root = {};
    if (!core_fetch_select_reader_bound_page_root(self, selection, &root, error))
        return false;
    if (!core_fetch_select_reader_bound_page_end(self, error))
        return false;
    *out = root.second ? (struct plan_value_option){} : root.first;
    return true;
}

// select.rs:235-239
bool core_fetch_select_reader_converted_document(struct core_fetch_select_reader_converted *self,
                                                 const struct select_selection *selection,
                                                 struct plan_value_option *out, struct core_fault *error) {
    struct plan_value_option_bool_pair root = {};
    if (!core_fetch_select_reader_converted_root(self, selection, &root, error))
        return false;
    if (!core_fetch_select_reader_converted_end(self, error))
        return false;
    *out = root.second ? (struct plan_value_option){} : root.first;
    return true;
}

// select.rs:243-270
bool core_fetch_select_reader_bound_page_root(struct core_fetch_select_reader_bound_page *self,
                                              const struct select_selection *selection,
                                              struct plan_value_option_bool_pair *out,
                                              struct core_fault *error) {
    if (!selection->errors) {
        if (!core_fetch_select_reader_bound_page_pointer(self, selection, 0, 0, &out->first, error))
            return false;
        out->second = false;
        return true;
    }
    core_http_json_json_u8_list_space(&self->json);
    struct u8_option next = core_http_json_json_u8_list_peek(&self->json);
    if (!next.some || next.value != '{') {
        if (!core_fetch_select_reader_bound_page_skip(self, 0, error))
            return false;
        *out = (struct plan_value_option_bool_pair){};
        return true;
    }
    if (!core_fetch_select_reader_bound_page_open(self, 0, error))
        return false;
    if (!selection->pointer.count)
        UNREACHABLE("index out of bounds: the len is 0 but the index is 0");
    struct select_root_members members = {selection, {}, false};
    if (!core_fetch_select_reader_bound_page_members(
            self, select_root_member_bound_page, &members,
            LIST_OF(struct slice_list, selection->pointer.at[0], TEXT("errors")), error))
        return false;
    out->first = members.value;
    out->second = members.errors;
    return true;
}

// select.rs:243-270
bool core_fetch_select_reader_converted_root(struct core_fetch_select_reader_converted *self,
                                             const struct select_selection *selection,
                                             struct plan_value_option_bool_pair *out,
                                             struct core_fault *error) {
    if (!selection->errors) {
        if (!core_fetch_select_reader_converted_pointer(self, selection, 0, 0, &out->first, error))
            return false;
        out->second = false;
        return true;
    }
    core_http_json_json_u8_list_space(&self->json);
    struct u8_option next = core_http_json_json_u8_list_peek(&self->json);
    if (!next.some || next.value != '{') {
        if (!core_fetch_select_reader_converted_skip(self, 0, error))
            return false;
        *out = (struct plan_value_option_bool_pair){};
        return true;
    }
    if (!core_fetch_select_reader_converted_open(self, 0, error))
        return false;
    if (!selection->pointer.count)
        UNREACHABLE("index out of bounds: the len is 0 but the index is 0");
    struct select_root_members members = {selection, {}, false};
    if (!core_fetch_select_reader_converted_members(
            self, select_root_member_converted, &members,
            LIST_OF(struct slice_list, selection->pointer.at[0], TEXT("errors")), error))
        return false;
    out->first = members.value;
    out->second = members.errors;
    return true;
}

// select.rs:273-295
bool core_fetch_select_reader_converted_errors_only(struct core_fetch_select_reader_converted *self,
                                                    bool *out, struct core_fault *error) {
    core_http_json_json_u8_list_space(&self->json);
    struct u8_option next = core_http_json_json_u8_list_peek(&self->json);
    if (!next.some || next.value != '{') {
        if (!core_fetch_select_reader_converted_skip(self, 0, error))
            return false;
    } else {
        if (!core_fetch_select_reader_converted_open(self, 0, error))
            return false;
        bool errors = false;
        if (!core_fetch_select_reader_converted_members(self, select_errors_member_converted, &errors,
                                                        LIST_OF(struct slice_list, TEXT("errors")), error))
            return false;
        if (!core_fetch_select_reader_converted_end(self, error))
            return false;
        *out = errors;
        return true;
    }
    if (!core_fetch_select_reader_converted_end(self, error))
        return false;
    *out = false;
    return true;
}

// select.rs:297-303
bool core_fetch_select_reader_bound_page_end(struct core_fetch_select_reader_bound_page *self,
                                             struct core_fault *error) {
    core_http_json_json_u8_list_space(&self->json);
    if (core_http_json_json_u8_list_peek(&self->json).some)
        return select_bad_record(error);
    return true;
}

// select.rs:297-303
bool core_fetch_select_reader_converted_end(struct core_fetch_select_reader_converted *self,
                                            struct core_fault *error) {
    core_http_json_json_u8_list_space(&self->json);
    if (core_http_json_json_u8_list_peek(&self->json).some)
        return select_bad_record(error);
    return true;
}

// select.rs:306-325
bool core_fetch_select_reader_bound_page_pointer(struct core_fetch_select_reader_bound_page *self,
                                                 const struct select_selection *selection, size_t level,
                                                 size_t depth, struct plan_value_option *out,
                                                 struct core_fault *error) {
    if (level >= selection->pointer.count) {
        if (!bound_page_charge(self->numbers, 1, 0, error))
            return false;
        return core_fetch_select_reader_bound_page_project(self, selection->shape, depth, selection->held,
                                                           out, error);
    }
    struct select_pointer_child child = {selection, level, depth, {}};
    struct slice_x1 names = {{selection->pointer.at[level]}};
    if (!core_fetch_select_reader_bound_page_children_1(self, names, depth, select_pointer_child_bound_page,
                                                        &child, error))
        return false;
    *out = child.found;
    return true;
}

// select.rs:306-325
bool core_fetch_select_reader_converted_pointer(struct core_fetch_select_reader_converted *self,
                                                const struct select_selection *selection, size_t level,
                                                size_t depth, struct plan_value_option *out,
                                                struct core_fault *error) {
    if (level >= selection->pointer.count)
        return core_fetch_select_reader_converted_project(self, selection->shape, depth, selection->held, out,
                                                          error);
    struct select_pointer_child child = {selection, level, depth, {}};
    struct slice_x1 names = {{selection->pointer.at[level]}};
    if (!core_fetch_select_reader_converted_children_1(self, names, depth, select_pointer_child_converted,
                                                       &child, error))
        return false;
    *out = child.found;
    return true;
}

// select.rs:327-352
bool core_fetch_select_reader_bound_page_children_1(
    struct core_fetch_select_reader_bound_page *self, struct slice_x1 names, size_t depth,
    bool (*matched)(void *context, struct core_fetch_select_reader_bound_page *, size_t,
                    struct core_fault *error),
    void *context, struct core_fault *error) {
    core_http_json_json_u8_list_space(&self->json);
    struct select_children_bound_page visit = {matched, context, depth, declared_array_index(names.at[0])};
    struct u8_option next = core_http_json_json_u8_list_peek(&self->json);
    if (!next.some)
        return select_bad_record(error);
    switch (next.value) {
    case '{':
        if (!core_fetch_select_reader_bound_page_open(self, depth, error))
            return false;
        return core_fetch_select_reader_bound_page_members(self, select_children_member_bound_page, &visit,
                                                           LIST_OF(struct slice_list, names.at[0]), error);
    case '[':
        if (!core_fetch_select_reader_bound_page_open(self, depth, error))
            return false;
        return core_fetch_select_reader_bound_page_elements(self, select_children_element_bound_page, &visit,
                                                            error);
    default:
        return core_fetch_select_reader_bound_page_skip(self, depth, error);
    }
}

// select.rs:327-352
bool core_fetch_select_reader_converted_children_1(
    struct core_fetch_select_reader_converted *self, struct slice_x1 names, size_t depth,
    bool (*matched)(void *context, struct core_fetch_select_reader_converted *, size_t,
                    struct core_fault *error),
    void *context, struct core_fault *error) {
    core_http_json_json_u8_list_space(&self->json);
    struct select_children_converted visit = {matched, context, depth, declared_array_index(names.at[0])};
    struct u8_option next = core_http_json_json_u8_list_peek(&self->json);
    if (!next.some)
        return select_bad_record(error);
    switch (next.value) {
    case '{':
        if (!core_fetch_select_reader_converted_open(self, depth, error))
            return false;
        return core_fetch_select_reader_converted_members(self, select_children_member_converted, &visit,
                                                          LIST_OF(struct slice_list, names.at[0]), error);
    case '[':
        if (!core_fetch_select_reader_converted_open(self, depth, error))
            return false;
        return core_fetch_select_reader_converted_elements(self, select_children_element_converted, &visit,
                                                           error);
    default:
        return core_fetch_select_reader_converted_skip(self, depth, error);
    }
}

// select.rs:355-367
bool core_fetch_select_reader_bound_page_child(struct core_fetch_select_reader_bound_page *self, size_t slot,
                                               const struct js_value_shape *shape, size_t depth,
                                               const struct plan_value *held, struct plan_value_option *out,
                                               struct core_fault *error) {
    struct bound_page parent = self->numbers;
    self->numbers = bound_page_child(parent, slot);
    bool ok = core_fetch_select_reader_bound_page_project(self, shape, depth, held, out, error);
    self->numbers = parent;
    return ok;
}

// select.rs:355-367
bool core_fetch_select_reader_converted_child(struct core_fetch_select_reader_converted *self, size_t slot,
                                              const struct js_value_shape *shape, size_t depth,
                                              const struct plan_value *held, struct plan_value_option *out,
                                              struct core_fault *error) {
    // Converted keeps its policy under `child`, so only the projection runs.
    (void)slot;
    return core_fetch_select_reader_converted_project(self, shape, depth, held, out, error);
}
