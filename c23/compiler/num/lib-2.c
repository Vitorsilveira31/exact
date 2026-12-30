// num/src/lib.rs
#include "num.h"

enum : size_t { INLINE_LIMBS = 40 };

static void big_ensure_cap(struct big *self, size_t needed);
static struct u32_list *big_resize_for_write(struct big *self, size_t size);
static void big_shr1(struct big *self);
static int compare_u64(uint64_t a, uint64_t b);

// lib.rs:471-482
struct big big_from_u64(uint64_t n) {
    struct big out = {};
    out.value.inline_.limbs.at[0] = (uint32_t)n;
    uint32_t hi = (uint32_t)(n >> 32);
    out.value.inline_.len = hi ? 2 : 1;
    if (hi)
        out.value.inline_.limbs.at[1] = hi;
    return out;
}

// lib.rs:484-489
struct u32_list big_as_slice(const struct big *self) {
    if (self->value.kind == BIG_STORAGE_HEAP)
        return self->value.heap;
    return (struct u32_list){(uint32_t *)self->value.inline_.limbs.at, (uint32_t)self->value.inline_.len, 0};
}

// lib.rs:491-496
struct u32_list *big_as_mut_slice(struct big *self) {
    if (self->value.kind == BIG_STORAGE_HEAP)
        return &self->value.heap;
    // The limbs live in the value, so a view of them is a fresh list that shares their memory.
    struct u32_list *view = NEW(struct u32_list);
    *view = big_as_slice(self);
    return view;
}

// lib.rs:498-500
size_t big_len(const struct big *self) {
    return big_as_slice(self).count;
}

// lib.rs:502-504
uint32_t big_low_limb(const struct big *self) {
    return big_as_slice(self).at[0];
}

// lib.rs:506-515
static void big_ensure_cap(struct big *self, size_t needed) {
    if (needed <= INLINE_LIMBS)
        return;
    if (self->value.kind == BIG_STORAGE_INLINE) {
        struct u32_list heap = {};
        list_grow((void **)&heap.at, &heap.room, 0, (uint32_t)needed, sizeof *heap.at);
        EXTEND(&heap, big_as_slice(self));
        self->value.kind = BIG_STORAGE_HEAP;
        self->value.heap = heap;
    }
}

// lib.rs:517-527
void big_push(struct big *self, uint32_t limb) {
    big_ensure_cap(self, big_len(self) + 1);
    if (self->value.kind == BIG_STORAGE_INLINE)
        self->value.inline_.limbs.at[self->value.inline_.len++] = limb;
    else
        PUSH(&self->value.heap, limb);
}

// lib.rs:529-534
void big_truncate(struct big *self, size_t new_len) {
    if (self->value.kind == BIG_STORAGE_INLINE)
        self->value.inline_.len = new_len;
    else if (new_len < self->value.heap.count)
        self->value.heap.count = (uint32_t)new_len;
}

// lib.rs:537-549
// The caller overwrites every new limb before reading it.
static struct u32_list *big_resize_for_write(struct big *self, size_t size) {
    big_ensure_cap(self, size);
    if (self->value.kind == BIG_STORAGE_INLINE) {
        self->value.inline_.len = size;
        return big_as_mut_slice(self);
    }
    struct u32_list *heap = &self->value.heap;
    if (size > heap->room)
        list_grow((void **)&heap->at, &heap->room, heap->count, (uint32_t)(size - heap->count),
                  sizeof *heap->at);
    if (size > heap->count)
        memset(heap->at + heap->count, 0, (size - heap->count) * sizeof *heap->at);
    heap->count = (uint32_t)size;
    return heap;
}

// lib.rs:551-554
void big_copy_from(struct big *self, const struct big *other) {
    struct u32_list source = big_as_slice(other);
    struct u32_list *dest = big_resize_for_write(self, source.count);
    memcpy(dest->at, source.at, source.count * sizeof *source.at);
}

// lib.rs:557-574
void big_set_sum(struct big *self, const struct big *a, const struct big *b, bool double_b) {
    struct u32_list x = big_as_slice(a), y = big_as_slice(b);
    uint32_t count = x.count > y.count ? x.count : y.count;
    struct u32_list *out = big_resize_for_write(self, count);
    uint64_t carry = 0;
    for (uint32_t i = 0; i < count; i++) {
        uint64_t left = i < x.count ? x.at[i] : 0;
        uint64_t right = i < y.count ? y.at[i] : 0;
        uint64_t sum = left + (right << double_b) + carry;
        out->at[i] = (uint32_t)sum;
        carry = sum >> 32;
    }
    if (carry != 0)
        big_push(self, (uint32_t)carry);
}

// lib.rs:576-589
void big_add_u32(struct big *self, uint32_t addend) {
    uint64_t carry = addend;
    struct u32_list *limbs = big_as_mut_slice(self);
    for (uint32_t i = 0; i < limbs->count; i++) {
        uint64_t t = limbs->at[i] + carry;
        limbs->at[i] = (uint32_t)t;
        carry = t >> 32;
        if (carry == 0)
            return;
    }
    if (carry != 0)
        big_push(self, (uint32_t)carry);
}

// lib.rs:591-612
void big_shr(struct big *self, uint32_t n) {
    size_t limb_shift = n / 32;
    uint32_t bits = n % 32;
    size_t cur = big_len(self);
    if (limb_shift >= cur) {
        big_truncate(self, 1);
        big_as_mut_slice(self)->at[0] = 0;
        return;
    }
    if (limb_shift != 0) {
        struct u32_list *limbs = big_as_mut_slice(self);
        memmove(limbs->at, limbs->at + limb_shift, (cur - limb_shift) * sizeof *limbs->at);
        big_truncate(self, cur - limb_shift);
    }
    if (bits != 0) {
        struct u32_list *limbs = big_as_mut_slice(self);
        uint32_t carry = 0;
        for (uint32_t i = limbs->count; i-- > 0;) {
            uint32_t next = limbs->at[i] << (32 - bits);
            limbs->at[i] = (limbs->at[i] >> bits) | carry;
            carry = next;
        }
    }
    big_trim(self);
}

// lib.rs:615-641
struct slice big_to_decimal(const struct big *self) {
    struct big work = big_clone(self);
    struct u32_list chunks = {};
    while (big_len(&work) > 1 || big_low_limb(&work) != 0) {
        uint64_t rem = 0;
        struct u32_list *limbs = big_as_mut_slice(&work);
        for (uint32_t i = limbs->count; i-- > 0;) {
            uint64_t t = (rem << 32) | limbs->at[i];
            limbs->at[i] = (uint32_t)(t / 1000000000);
            rem = t % 1000000000;
        }
        PUSH(&chunks, (uint32_t)rem);
        big_trim(&work);
    }
    if (chunks.count == 0)
        return TEXT("0");
    struct builder out = {};
    bool first = true;
    EACH_BACK (chunk, chunks) {
        struct u8_x20 buf = {};
        struct slice text = text_ascii(*chunk, &buf);
        if (!first)
            text_zeros(9 - text.length, &out);
        put(&out, text);
        first = false;
    }
    return built(&out);
}

// lib.rs:643-653
void big_mul_add(struct big *self, uint32_t m, uint32_t a) {
    uint64_t carry = a;
    struct u32_list *limbs = big_as_mut_slice(self);
    for (uint32_t i = 0; i < limbs->count; i++) {
        uint64_t t = (uint64_t)limbs->at[i] * m + carry;
        limbs->at[i] = (uint32_t)t;
        carry = t >> 32;
    }
    if (carry != 0)
        big_push(self, (uint32_t)carry);
}

// lib.rs:655-661
void big_mul_pow10(struct big *self, uint32_t e) {
    while (e > 0) {
        uint32_t step = e < 9 ? e : 9;
        uint32_t power = 1;
        for (uint32_t i = 0; i < step; i++)
            power *= 10;
        big_mul_add(self, power, 0);
        e -= step;
    }
}

// lib.rs:663-667
uint32_t big_bits(const struct big *self) {
    struct u32_list s = big_as_slice(self);
    uint32_t top = s.at[s.count - 1];
    uint32_t top_bits = top ? 32 - (uint32_t)__builtin_clz(top) : 0;
    return (s.count - 1) * 32 + top_bits;
}

// lib.rs:669-688
void big_shl(struct big *self, uint32_t n) {
    size_t shift_limbs = n / 32;
    uint32_t bits = n % 32;
    if (bits != 0) {
        struct u32_list *limbs = big_as_mut_slice(self);
        uint32_t carry = 0;
        for (uint32_t i = 0; i < limbs->count; i++) {
            uint32_t next = limbs->at[i] >> (32 - bits);
            limbs->at[i] = (limbs->at[i] << bits) | carry;
            carry = next;
        }
        if (carry != 0)
            big_push(self, carry);
    }
    struct u32_list current = big_as_slice(self);
    bool is_zero = current.count == 1 && current.at[0] == 0;
    if (shift_limbs != 0 && !is_zero) {
        size_t old_len = big_len(self);
        struct u32_list *limbs = big_resize_for_write(self, old_len + shift_limbs);
        memmove(limbs->at + shift_limbs, limbs->at, old_len * sizeof *limbs->at);
        memset(limbs->at, 0, shift_limbs * sizeof *limbs->at);
    }
}

// lib.rs:690-698
static void big_shr1(struct big *self) {
    struct u32_list *limbs = big_as_mut_slice(self);
    uint32_t carry = 0;
    for (uint32_t i = limbs->count; i-- > 0;) {
        uint32_t next = limbs->at[i] << 31;
        limbs->at[i] = (limbs->at[i] >> 1) | carry;
        carry = next;
    }
    big_trim(self);
}

// lib.rs:700-707
void big_trim(struct big *self) {
    struct u32_list s = big_as_slice(self);
    size_t n = s.count;
    while (n > 1 && s.at[n - 1] == 0)
        n--;
    big_truncate(self, n);
}

// lib.rs:709-714
int big_cmp(const struct big *self, const struct big *other) {
    struct u32_list a = big_as_slice(self), b = big_as_slice(other);
    if (a.count != b.count)
        return compare_u64(a.count, b.count);
    for (uint32_t i = a.count; i-- > 0;) {
        int ord = compare_u64(a.at[i], b.at[i]);
        if (ord != 0)
            return ord;
    }
    return 0;
}

// lib.rs:717-739
int big_cmp_twice(const struct big *self, const struct big *other) {
    struct u32_list a = big_as_slice(self), b = big_as_slice(other);
    uint32_t top_carry = a.at[a.count - 1] >> 31;
    size_t a_len = a.count + (top_carry != 0);
    int ord = compare_u64(a_len, b.count);
    if (ord != 0)
        return ord;
    if (top_carry != 0) {
        ord = compare_u64(top_carry, b.at[b.count - 1]);
        if (ord != 0)
            return ord;
    }
    for (uint32_t i = a.count; i-- > 0;) {
        uint32_t shifted = (a.at[i] << 1) | (i > 0 ? a.at[i - 1] >> 31 : 0);
        ord = compare_u64(shifted, b.at[i]);
        if (ord != 0)
            return ord;
    }
    return 0;
}

// lib.rs:742-751
void big_sub(struct big *self, const struct big *other) {
    struct u32_list b = big_as_slice(other);
    struct u32_list *limbs = big_as_mut_slice(self);
    int64_t borrow = 0;
    for (uint32_t i = 0; i < limbs->count; i++) {
        int64_t t = (int64_t)limbs->at[i] - (i < b.count ? (int64_t)b.at[i] : 0) - borrow;
        limbs->at[i] = (uint32_t)t;
        borrow = t < 0;
    }
    big_trim(self);
}

// lib.rs:755-768
uint64_t big_div_rem(struct big *self, const struct big *den, uint32_t qbits, struct big *d) {
    big_copy_from(d, den);
    big_shl(d, qbits);
    uint64_t q = 0;
    for (uint32_t i = 0; i <= qbits; i++) {
        q <<= 1;
        if (big_cmp(self, d) >= 0) {
            big_sub(self, d);
            q |= 1;
        }
        big_shr1(d);
    }
    return q;
}

static int compare_u64(uint64_t a, uint64_t b) {
    return (a > b) - (a < b);
}
