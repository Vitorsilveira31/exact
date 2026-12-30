// plan/src/bytes.rs
#include "plan.h"


// The `width` bytes that `self` reads next, as a little-endian number.
static bool bytes_reader_le(struct bytes_reader *self, size_t width, uint64_t *out,
                            struct plan_error *error) {
    struct u8_list bytes = {};
    TRY(bytes_reader_bytes(self, width, &bytes, error));
    uint64_t value = 0;
    for (size_t i = width; i-- > 0;)
        value = (value << 8) | bytes.at[i];
    *out = value;
    return true;
}

// Appends the `width` low bytes of `value`, least significant first.
static void bytes_writer_le(struct bytes_writer *self, uint64_t value, size_t width) {
    for (size_t i = 0; i < width; i++)
        PUSH(&self->buf, (uint8_t)(value >> (8 * i)));
}

// Gives the buffer room for `need` bytes, growing it in the arena.
static void bytes_writer_reserve(struct bytes_writer *self, uint32_t need) {
    if (need > self->buf.room)
        array_reserve_bytes((void **)&self->buf.at, &self->buf.room, need, sizeof *self->buf.at);
}

// bytes.rs:33-35
struct bytes_reader bytes_reader_new(struct u8_list bytes) {
    return bytes_reader_at(bytes, 0);
}

// bytes.rs:38-40
struct bytes_reader bytes_reader_at(struct u8_list bytes, size_t pos) {
    return (struct bytes_reader){bytes, pos};
}

// bytes.rs:44-46
size_t bytes_reader_remaining(const struct bytes_reader *self) {
    return (size_t)self->bytes.count - self->pos;
}

// bytes.rs:53-55
size_t bytes_reader_reserve(const struct bytes_reader *self, size_t n, size_t each) {
    size_t fit = bytes_reader_remaining(self) / (each > 0 ? each : 1);
    return n < fit ? n : fit;
}

// bytes.rs:59-61
size_t bytes_reader_position(const struct bytes_reader *self) {
    return self->pos;
}

// bytes.rs:65-67
bool bytes_reader_is_empty(const struct bytes_reader *self) {
    return bytes_reader_remaining(self) == 0;
}

// bytes.rs:71-81
bool bytes_reader_bytes(struct bytes_reader *self, size_t n, struct u8_list *out, struct plan_error *error) {
    if (bytes_reader_remaining(self) < n) {
        *error =
            (struct plan_error){.kind = PLAN_ERROR_TRUNCATED, .truncated = {n, bytes_reader_remaining(self)}};
        return false;
    }
    *out = SUBLIST(self->bytes, self->pos, self->pos + n);
    self->pos += n;
    return true;
}

// bytes.rs:85-91
bool bytes_reader_count(struct bytes_reader *self, size_t *out, struct plan_error *error) {
    uint32_t raw = 0;
    TRY(bytes_reader_u32(self, &raw, error));
    size_t n = raw;
    if (n > MAX_COUNT || n > bytes_reader_remaining(self)) {
        *error = (struct plan_error){.kind = PLAN_ERROR_BAD_COUNT, .bad_count = raw};
        return false;
    }
    *out = n;
    return true;
}

// bytes.rs:95-97
struct u8_option bytes_reader_peek(const struct bytes_reader *self) {
    if (self->pos < self->bytes.count)
        return (struct u8_option){true, self->bytes.at[self->pos]};
    return (struct u8_option){};
}

// bytes.rs:101-103
bool bytes_reader_u8(struct bytes_reader *self, uint8_t *out, struct plan_error *error) {
    struct u8_list bytes = {};
    TRY(bytes_reader_bytes(self, 1, &bytes, error));
    *out = bytes.at[0];
    return true;
}

// bytes.rs:107-109
bool bytes_reader_u16(struct bytes_reader *self, uint16_t *out, struct plan_error *error) {
    uint64_t value = 0;
    TRY(bytes_reader_le(self, 2, &value, error));
    *out = (uint16_t)value;
    return true;
}

// bytes.rs:113-115
bool bytes_reader_u32(struct bytes_reader *self, uint32_t *out, struct plan_error *error) {
    uint64_t value = 0;
    TRY(bytes_reader_le(self, 4, &value, error));
    *out = (uint32_t)value;
    return true;
}

// bytes.rs:125-127
bool bytes_reader_u64(struct bytes_reader *self, uint64_t *out, struct plan_error *error) {
    return bytes_reader_le(self, 8, out, error);
}

// bytes.rs:131-133
bool bytes_reader_f64(struct bytes_reader *self, double *out, struct plan_error *error) {
    uint64_t bits = 0;
    TRY(bytes_reader_u64(self, &bits, error));
    memcpy(out, &bits, sizeof bits);
    return true;
}

// bytes.rs:137-139
bool bytes_reader_string(struct bytes_reader *self, struct slice *out, struct plan_error *error) {
    return bytes_reader_str(self, out, error);
}

// bytes.rs:143-148
bool bytes_reader_str(struct bytes_reader *self, struct slice *out, struct plan_error *error) {
    size_t n = 0;
    TRY(bytes_reader_count(self, &n, error));
    struct u8_list bytes = SUBLIST(self->bytes, self->pos, self->pos + n);
    self->pos += n;
    if (!valid_utf8((const char *)bytes.at, bytes.count)) {
        *error = (struct plan_error){.kind = PLAN_ERROR_BAD_UTF8};
        return false;
    }
    *out = (struct slice){(const char *)bytes.at, bytes.count};
    return true;
}

// bytes.rs:163-165
struct sticky sticky_new(struct bytes_reader r) {
    return (struct sticky){r, {}};
}

// bytes.rs:168-170
bool sticky_failed(const struct sticky *self) {
    return self->error.some;
}

// Records `error` unless an earlier read failed.
static void sticky_keep_first(struct sticky *self, struct plan_error error) {
    if (!self->error.some)
        self->error = (struct plan_error_option){true, error};
}

// bytes.rs:173-176
enum activate_policy sticky_fail_activate_policy(struct sticky *self, struct plan_error error,
                                                 enum activate_policy placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
enum binding_kind sticky_fail_binding_kind(struct sticky *self, struct plan_error error,
                                           enum binding_kind placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
bool sticky_fail_bool(struct sticky *self, struct plan_error error, bool placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
enum event_kind sticky_fail_event_kind(struct sticky *self, struct plan_error error,
                                       enum event_kind placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
double sticky_fail_f64(struct sticky *self, struct plan_error error, double placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
enum generated_mutation_mode sticky_fail_generated_mutation_mode(struct sticky *self, struct plan_error error,
                                                                 enum generated_mutation_mode placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
enum paint_policy sticky_fail_paint_policy(struct sticky *self, struct plan_error error,
                                           enum paint_policy placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
enum region_kind sticky_fail_region_kind(struct sticky *self, struct plan_error error,
                                         enum region_kind placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
enum render_policy sticky_fail_render_policy(struct sticky *self, struct plan_error error,
                                             enum render_policy placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
enum route_presentation sticky_fail_route_presentation(struct sticky *self, struct plan_error error,
                                                       enum route_presentation placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
enum stack_member_kind sticky_fail_stack_member_kind(struct sticky *self, struct plan_error error,
                                                     enum stack_member_kind placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
enum surface_args_mode sticky_fail_surface_args_mode(struct sticky *self, struct plan_error error,
                                                     enum surface_args_mode placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
enum type_kind sticky_fail_type_kind(struct sticky *self, struct plan_error error,
                                     enum type_kind placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
uint16_t sticky_fail_u16(struct sticky *self, struct plan_error error, uint16_t placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
uint32_t sticky_fail_u32(struct sticky *self, struct plan_error error, uint32_t placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
uint8_t sticky_fail_u8(struct sticky *self, struct plan_error error, uint8_t placeholder) {
    sticky_keep_first(self, error);
    return placeholder;
}

// bytes.rs:173-176
void sticky_fail_unit(struct sticky *self, struct plan_error error) {
    sticky_keep_first(self, error);
}

// bytes.rs:178-186
double sticky_read_f64(struct sticky *self,
                       bool (*read)(void *context, struct bytes_reader *, double *out,
                                    struct plan_error *error),
                       void *context) {
    if (self->error.some)
        return 0;
    double out = 0;
    struct plan_error error = {};
    if (read(context, &self->r, &out, &error))
        return out;
    return sticky_fail_f64(self, error, 0);
}

// bytes.rs:178-186
uint16_t sticky_read_u16(struct sticky *self,
                         bool (*read)(void *context, struct bytes_reader *, uint16_t *out,
                                      struct plan_error *error),
                         void *context) {
    if (self->error.some)
        return 0;
    uint16_t out = 0;
    struct plan_error error = {};
    if (read(context, &self->r, &out, &error))
        return out;
    return sticky_fail_u16(self, error, 0);
}

// bytes.rs:178-186
uint32_t sticky_read_u32(struct sticky *self,
                         bool (*read)(void *context, struct bytes_reader *, uint32_t *out,
                                      struct plan_error *error),
                         void *context) {
    if (self->error.some)
        return 0;
    uint32_t out = 0;
    struct plan_error error = {};
    if (read(context, &self->r, &out, &error))
        return out;
    return sticky_fail_u32(self, error, 0);
}

// bytes.rs:178-186
uint8_t sticky_read_u8(struct sticky *self,
                       bool (*read)(void *context, struct bytes_reader *, uint8_t *out,
                                    struct plan_error *error),
                       void *context) {
    if (self->error.some)
        return 0;
    uint8_t out = 0;
    struct plan_error error = {};
    if (read(context, &self->r, &out, &error))
        return out;
    return sticky_fail_u8(self, error, 0);
}

// bytes.rs:178-186
void sticky_read_unit(struct sticky *self,
                      bool (*read)(void *context, struct bytes_reader *, struct plan_error *error),
                      void *context) {
    if (self->error.some)
        return;
    struct plan_error error = {};
    if (!read(context, &self->r, &error))
        sticky_fail_unit(self, error);
}

// bytes.rs:189-191
size_t sticky_position(const struct sticky *self) {
    return bytes_reader_position(&self->r);
}

// bytes.rs:194-196
size_t sticky_reserve(const struct sticky *self, size_t n, size_t each) {
    return bytes_reader_reserve(&self->r, n, each);
}

// bytes.rs:200-202
struct u8_list_option sticky_table(struct sticky *self, size_t n, size_t width) {
    if (width && n > SIZE_MAX / width)
        return (struct u8_list_option){};
    struct u8_list out = {};
    struct plan_error ignored = {};
    if (!bytes_reader_bytes(&self->r, n * width, &out, &ignored))
        return (struct u8_list_option){};
    return (struct u8_list_option){true, out};
}

// The `read` of a skipped row run: the bytes to skip are the context.
static bool sticky_skip_read(void *context, struct bytes_reader *r, struct plan_error *error) {
    struct u8_list skipped = {};
    return bytes_reader_bytes(r, *(size_t *)context, &skipped, error);
}

// bytes.rs:205-209
// Skip complete rows. Leave a partial row for the field decoder.
[[maybe_unused]]
bool sticky_skip_rows(struct sticky *self, size_t n, size_t width) {
    size_t whole = sticky_reserve(self, n, width);
    size_t bytes = whole * width;
    sticky_read_unit(self, sticky_skip_read, &bytes);
    return whole == n;
}

// The reads of a `Sticky` take a context; these give the `Reader` methods that signature.
static bool sticky_u8_read(void *context, struct bytes_reader *r, uint8_t *out, struct plan_error *error) {
    (void)context;
    return bytes_reader_u8(r, out, error);
}

static bool sticky_u16_read(void *context, struct bytes_reader *r, uint16_t *out, struct plan_error *error) {
    (void)context;
    return bytes_reader_u16(r, out, error);
}

static bool sticky_u32_read(void *context, struct bytes_reader *r, uint32_t *out, struct plan_error *error) {
    (void)context;
    return bytes_reader_u32(r, out, error);
}

static bool sticky_f64_read(void *context, struct bytes_reader *r, double *out, struct plan_error *error) {
    (void)context;
    return bytes_reader_f64(r, out, error);
}

// bytes.rs:219-221
uint8_t sticky_u8(struct sticky *self) {
    return sticky_read_u8(self, sticky_u8_read, nullptr);
}

// bytes.rs:225-227
uint16_t sticky_u16(struct sticky *self) {
    return sticky_read_u16(self, sticky_u16_read, nullptr);
}

// bytes.rs:231-233
uint32_t sticky_u32(struct sticky *self) {
    return sticky_read_u32(self, sticky_u32_read, nullptr);
}

// bytes.rs:243-245
double sticky_f64(struct sticky *self) {
    return sticky_read_f64(self, sticky_f64_read, nullptr);
}

// bytes.rs:248-253
bool sticky_finish(struct sticky self, struct bytes_reader *out, struct plan_error *error) {
    if (self.error.some) {
        *error = self.error.value;
        return false;
    }
    *out = self.r;
    return true;
}

// bytes.rs:265-269
struct bytes_writer bytes_writer_with_capacity(size_t cap) {
    struct bytes_writer self = {};
    bytes_writer_reserve(&self, (uint32_t)cap);
    return self;
}

// bytes.rs:272-278
void bytes_writer_push_op(struct bytes_writer *self, uint8_t op, struct u8_list tail) {
    if (!self->buf.count)
        bytes_writer_reserve(self, tail.count + 1 > 16 ? tail.count + 1 : 16);
    PUSH(&self->buf, op);
    EXTEND(&self->buf, tail);
}

// bytes.rs:281-283
struct u8_list bytes_writer_into_vec(struct bytes_writer self) {
    return self.buf;
}

// bytes.rs:286-288
size_t bytes_writer_len(const struct bytes_writer *self) {
    return self->buf.count;
}

// bytes.rs:297-299
void bytes_writer_bytes(struct bytes_writer *self, struct u8_list b) {
    EXTEND(&self->buf, b);
}

// bytes.rs:302-304
void bytes_writer_extend_with(struct bytes_writer *self, void (*f)(void *context, struct u8_list *),
                              void *context) {
    f(context, &self->buf);
}

// bytes.rs:308-310
void bytes_writer_u8(struct bytes_writer *self, uint8_t v) {
    PUSH(&self->buf, v);
}

// bytes.rs:314-316
void bytes_writer_u16(struct bytes_writer *self, uint16_t v) {
    bytes_writer_le(self, v, 2);
}

// bytes.rs:320-322
void bytes_writer_u32(struct bytes_writer *self, uint32_t v) {
    bytes_writer_le(self, v, 4);
}

// bytes.rs:332-334
void bytes_writer_u64(struct bytes_writer *self, uint64_t v) {
    bytes_writer_le(self, v, 8);
}

// bytes.rs:338-340
void bytes_writer_f64(struct bytes_writer *self, double v) {
    uint64_t bits = 0;
    memcpy(&bits, &v, sizeof bits);
    bytes_writer_le(self, bits, 8);
}

// bytes.rs:344-347
void bytes_writer_string(struct bytes_writer *self, struct slice s) {
    bytes_writer_u32(self, s.length);
    bytes_writer_bytes(self, (struct u8_list){(uint8_t *)s.at, s.length, 0});
}
