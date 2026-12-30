// Versions and version requirements as the semver crate (1.0) parses and matches them: the same
// grammar, the same refusals with the same texts, and the matching rules of its evaluation.
#include "outside.h"
#include "base.h"

// The faults of the parser, each with the position and the character the text names.
enum semver_position : uint8_t {
    POSITION_MAJOR,
    POSITION_MINOR,
    POSITION_PATCH,
    POSITION_PRE,
    POSITION_BUILD
};
enum semver_fault : uint8_t {
    FAULT_EMPTY,
    FAULT_UNEXPECTED_END,
    FAULT_UNEXPECTED_CHAR,
    FAULT_UNEXPECTED_CHAR_AFTER,
    FAULT_EXPECTED_COMMA,
    FAULT_LEADING_ZERO,
    FAULT_OVERFLOW,
    FAULT_EMPTY_SEGMENT,
    FAULT_WILDCARD_NOT_ONLY,
    FAULT_AFTER_WILDCARD,
    FAULT_EXCESSIVE,
};
struct fault {
    enum semver_fault kind;
    enum semver_position position;
    uint32_t code;
};

// The limit of comparators in one requirement, as the crate counts them.
enum : uint32_t { MAX_COMPARATORS = 32 };

static bool fail(struct fault *fault, enum semver_fault kind, enum semver_position position, uint32_t code) {
    *fault = (struct fault){kind, position, code};
    return false;
}

static struct slice position_text(enum semver_position position) {
    switch (position) {
    case POSITION_MAJOR: return TEXT("major version number");
    case POSITION_MINOR: return TEXT("minor version number");
    case POSITION_PATCH: return TEXT("patch version number");
    case POSITION_PRE: return TEXT("pre-release identifier");
    case POSITION_BUILD: return TEXT("build metadata");
    }
    UNREACHABLE("semver position");
}

// A character as `{:?}` shows it, in single quotes.
static struct slice quoted_character(uint32_t code) {
    struct builder b = {};
    put_character_debug(&b, code);
    return built(&b);
}

// A character of the text as `{}` shows it, which is the character itself.
static struct slice plain_character(uint32_t code) {
    struct builder b = {};
    put_code_point(&b, code);
    return built(&b);
}

static struct slice fault_text(struct fault fault) {
    struct slice position = position_text(fault.position);
    switch (fault.kind) {
    case FAULT_EMPTY: return TEXT("empty string, expected a semver version");
    case FAULT_UNEXPECTED_END: return format("unexpected end of input while parsing {}", position);
    case FAULT_UNEXPECTED_CHAR:
        return format("unexpected character {} while parsing {}", quoted_character(fault.code), position);
    case FAULT_UNEXPECTED_CHAR_AFTER:
        return format("unexpected character {} after {}", quoted_character(fault.code), position);
    case FAULT_EXPECTED_COMMA:
        return format("expected comma after {}, found {}", position, quoted_character(fault.code));
    case FAULT_LEADING_ZERO: return format("invalid leading zero in {}", position);
    case FAULT_OVERFLOW: return format("value of {} exceeds u64::MAX", position);
    case FAULT_EMPTY_SEGMENT: return format("empty identifier segment in {}", position);
    case FAULT_WILDCARD_NOT_ONLY:
        return format("wildcard req ({}) must be the only comparator in the version req",
                      plain_character(fault.code));
    case FAULT_AFTER_WILDCARD: return TEXT("unexpected character after wildcard in version req");
    case FAULT_EXCESSIVE: return TEXT("excessive number of version comparators");
    }
    UNREACHABLE("semver fault");
}

static struct slice skip_spaces(struct slice text) {
    uint32_t n = 0;
    while (n < text.length && text.at[n] == ' ')
        n++;
    return slice_from(text, n);
}

static bool starts_with_byte(struct slice text, char byte) {
    return text.length && text.at[0] == byte;
}

static bool starts_with_wildcard(struct slice text) {
    return starts_with_byte(text, '*') || starts_with_byte(text, 'x') || starts_with_byte(text, 'X');
}

static uint32_t first_code_point(struct slice text) {
    uint32_t offset = 0;
    return next_code_point(text, &offset);
}

// Digits, most significant first. A value above u64::MAX is refused at the digit that exceeds it.
static bool numeric_identifier(struct slice input, enum semver_position pos, uint64_t *value,
                               struct slice *rest, struct fault *fault) {
    uint32_t len = 0;
    uint64_t number = 0;
    while (len < input.length && input.at[len] >= '0' && input.at[len] <= '9') {
        uint32_t digit = (uint32_t)(input.at[len] - '0');
        if (number == 0 && len > 0) return fail(fault, FAULT_LEADING_ZERO, pos, 0);
        if (number > (UINT64_MAX - digit) / 10) return fail(fault, FAULT_OVERFLOW, pos, 0);
        number = number * 10 + digit;
        len++;
    }
    if (len) {
        *value = number;
        *rest = slice_from(input, len);
        return true;
    }
    if (input.length) return fail(fault, FAULT_UNEXPECTED_CHAR, pos, first_code_point(input));
    return fail(fault, FAULT_UNEXPECTED_END, pos, 0);
}

static bool dot(struct slice input, enum semver_position pos, struct slice *rest, struct fault *fault) {
    if (starts_with_byte(input, '.')) {
        *rest = slice_from(input, 1);
        return true;
    }
    if (input.length) return fail(fault, FAULT_UNEXPECTED_CHAR_AFTER, pos, first_code_point(input));
    return fail(fault, FAULT_UNEXPECTED_END, pos, 0);
}

// A dot-separated identifier of letters, digits and hyphens. It stops at the first other byte, and
// an identifier that is empty at once is returned empty, so the caller decides. Numeric pre-release
// parts may not have a leading zero.
static bool identifier(struct slice input, enum semver_position pos, struct slice *ident, struct slice *rest,
                       struct fault *fault) {
    uint32_t accumulated = 0, segment = 0;
    bool has_nondigit = false;
    for (;;) {
        uint32_t at = accumulated + segment;
        int32_t byte = at < input.length ? (uint8_t)input.at[at] : -1;
        if ((byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || byte == '-') {
            segment++;
            has_nondigit = true;
            continue;
        }
        if (byte >= '0' && byte <= '9') {
            segment++;
            continue;
        }
        if (segment == 0) {
            if (accumulated == 0 && byte != '.') {
                *ident = slice_to(input, 0);
                *rest = input;
                return true;
            }
            return fail(fault, FAULT_EMPTY_SEGMENT, pos, 0);
        }
        if (pos == POSITION_PRE && segment > 1 && !has_nondigit && input.at[accumulated] == '0')
            return fail(fault, FAULT_LEADING_ZERO, pos, 0);
        accumulated += segment;
        if (byte != '.') {
            *ident = slice_to(input, accumulated);
            *rest = slice_from(input, accumulated);
            return true;
        }
        accumulated++;
        segment = 0;
        has_nondigit = false;
    }
}

static bool version_from_text(struct slice text, struct semver *out, struct fault *fault) {
    if (!text.length) return fail(fault, FAULT_EMPTY, POSITION_MAJOR, 0);
    struct slice rest = text, pre = TEXT(""), build = TEXT("");
    uint64_t major = 0, minor = 0, patch = 0;
    enum semver_position pos = POSITION_MAJOR;
    TRY(numeric_identifier(rest, POSITION_MAJOR, &major, &rest, fault));
    TRY(dot(rest, POSITION_MAJOR, &rest, fault));
    TRY(numeric_identifier(rest, POSITION_MINOR, &minor, &rest, fault));
    TRY(dot(rest, POSITION_MINOR, &rest, fault));
    TRY(numeric_identifier(rest, POSITION_PATCH, &patch, &rest, fault));
    pos = POSITION_PATCH;
    if (starts_with_byte(rest, '-')) {
        pos = POSITION_PRE;
        TRY(identifier(slice_from(rest, 1), POSITION_PRE, &pre, &rest, fault));
        if (!pre.length) return fail(fault, FAULT_EMPTY_SEGMENT, POSITION_PRE, 0);
    }
    if (starts_with_byte(rest, '+')) {
        pos = POSITION_BUILD;
        TRY(identifier(slice_from(rest, 1), POSITION_BUILD, &build, &rest, fault));
        if (!build.length) return fail(fault, FAULT_EMPTY_SEGMENT, POSITION_BUILD, 0);
    }
    if (rest.length) return fail(fault, FAULT_UNEXPECTED_CHAR_AFTER, pos, first_code_point(rest));
    *out = (struct semver){major, minor, patch, pre, build};
    return true;
}

bool semver_parse(struct slice text, struct semver *out, struct slice *error) {
    struct fault fault = {};
    if (version_from_text(text, out, &fault)) return true;
    if (error) *error = fault_text(fault);
    return false;
}

// The operator in front of a comparator, and the text after it. Without one the operator is caret.
static enum semver_operator operator_prefix(struct slice input, struct slice *rest) {
    uint8_t first = input.length ? (uint8_t)input.at[0] : 0;
    bool equal_next = input.length > 1 && input.at[1] == '=';
    *rest = input;
    switch (first) {
    case '=': *rest = slice_from(input, 1); return SEMVER_EXACT;
    case '>':
        *rest = slice_from(input, equal_next ? 2 : 1);
        return equal_next ? SEMVER_GREATER_EQUAL : SEMVER_GREATER;
    case '<':
        *rest = slice_from(input, equal_next ? 2 : 1);
        return equal_next ? SEMVER_LESS_EQUAL : SEMVER_LESS;
    case '~': *rest = slice_from(input, 1); return SEMVER_TILDE;
    case '^': *rest = slice_from(input, 1); return SEMVER_CARET;
    default: return SEMVER_CARET;
    }
}

// One comparator of a requirement, the position of its last part and the text after it.
static bool comparator_parse(struct slice input, struct semver_comparator *out, enum semver_position *last,
                             struct slice *rest, struct fault *fault) {
    struct slice text = input;
    enum semver_operator op = operator_prefix(input, &text);
    bool default_op = text.length == input.length;
    text = skip_spaces(text);
    enum semver_position pos = POSITION_MAJOR;
    uint64_t major = 0, minor = 0, patch = 0;
    bool has_minor = false, has_patch = false, has_wildcard = false;
    struct slice pre = TEXT(""), build = TEXT("");
    TRY(numeric_identifier(text, POSITION_MAJOR, &major, &text, fault));
    if (starts_with_byte(text, '.')) {
        text = slice_from(text, 1);
        pos = POSITION_MINOR;
        if (starts_with_wildcard(text)) {
            has_wildcard = true;
            if (default_op) op = SEMVER_WILDCARD;
            text = slice_from(text, 1);
        } else {
            TRY(numeric_identifier(text, POSITION_MINOR, &minor, &text, fault));
            has_minor = true;
        }
    }
    if (starts_with_byte(text, '.')) {
        text = slice_from(text, 1);
        pos = POSITION_PATCH;
        if (starts_with_wildcard(text)) {
            if (default_op) op = SEMVER_WILDCARD;
            text = slice_from(text, 1);
        } else if (has_wildcard) {
            return fail(fault, FAULT_AFTER_WILDCARD, pos, 0);
        } else {
            TRY(numeric_identifier(text, POSITION_PATCH, &patch, &text, fault));
            has_patch = true;
        }
    }
    if (has_patch && starts_with_byte(text, '-')) {
        pos = POSITION_PRE;
        TRY(identifier(slice_from(text, 1), POSITION_PRE, &pre, &text, fault));
        if (!pre.length) return fail(fault, FAULT_EMPTY_SEGMENT, POSITION_PRE, 0);
    }
    if (has_patch && starts_with_byte(text, '+')) {
        pos = POSITION_BUILD;
        TRY(identifier(slice_from(text, 1), POSITION_BUILD, &build, &text, fault));
        if (!build.length) return fail(fault, FAULT_EMPTY_SEGMENT, POSITION_BUILD, 0);
    }
    *out = (struct semver_comparator){
        .operator = op,
        .major = major,
        .has_minor = has_minor,
        .has_patch = has_patch,
        .minor = minor,
        .patch = patch,
        .pre = pre,
    };
    *last = pos;
    *rest = skip_spaces(text);
    return true;
}

bool semver_range_parse(struct slice text, struct semver_range *out, struct slice *error) {
    struct fault fault = {};
    struct semver_range comparators = {};
    text = skip_spaces(text);
    if (starts_with_wildcard(text)) {
        struct slice rest = skip_spaces(slice_from(text, 1));
        if (!rest.length) {
            *out = comparators;
            return true;
        }
        if (starts_with_byte(rest, ','))
            fail(&fault, FAULT_WILDCARD_NOT_ONLY, POSITION_MAJOR, (uint8_t)text.at[0]);
        else
            fail(&fault, FAULT_AFTER_WILDCARD, POSITION_MAJOR, 0);
    } else {
        for (uint32_t depth = 0;; depth++) {
            struct semver_comparator cmp = {};
            enum semver_position pos = POSITION_MAJOR;
            struct slice rest = {};
            if (!comparator_parse(text, &cmp, &pos, &rest, &fault)) {
                // A wildcard that is not alone in the requirement is refused as such, not as the
                // comparator's own error.
                if (starts_with_wildcard(text)) {
                    struct slice after = skip_spaces(slice_from(text, 1));
                    if (!after.length || starts_with_byte(after, ','))
                        fault = (struct fault){FAULT_WILDCARD_NOT_ONLY, POSITION_MAJOR, (uint8_t)text.at[0]};
                }
                break;
            }
            PUSH(&comparators, cmp);
            if (!rest.length) {
                *out = comparators;
                return true;
            }
            if (!starts_with_byte(rest, ',')) {
                fail(&fault, FAULT_EXPECTED_COMMA, pos, first_code_point(rest));
                break;
            }
            if (depth + 1 == MAX_COMPARATORS) {
                fail(&fault, FAULT_EXCESSIVE, POSITION_MAJOR, 0);
                break;
            }
            text = skip_spaces(slice_from(rest, 1));
        }
    }
    if (error) *error = fault_text(fault);
    return false;
}

// ---- matching (eval.rs) ---------------------------------------------------------------------------

static int sign_of(int order) {
    return (order > 0) - (order < 0);
}

static bool all_digits(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] < '0' || text.at[i] > '9') return false;
    return true;
}

// The end of the dot-separated part that starts at `from`.
static uint32_t segment_end(struct slice text, uint32_t from) {
    uint32_t dot = slice_find(text, TEXT("."), from);
    return dot == NONE ? text.length : dot;
}

// One part of a pre-release: digits compare as numbers, they sort before any other part.
static int segment_order(struct slice a, struct slice b) {
    bool digits_a = all_digits(a), digits_b = all_digits(b);
    if (digits_a && digits_b) {
        if (a.length != b.length) return a.length < b.length ? -1 : 1;
        return sign_of(slice_compare(a, b));
    }
    if (digits_a) return -1;
    if (digits_b) return 1;
    return sign_of(slice_compare(a, b));
}

// The order of two pre-release texts. An empty one is a release, which comes after every pre-release.
static int prerelease_order(struct slice a, struct slice b) {
    if (!a.length) return b.length ? 1 : 0;
    if (!b.length) return -1;
    uint32_t i = 0, j = 0;
    for (;;) {
        if (j > b.length) return 1; // the longer pre-release has more parts
        uint32_t i_end = segment_end(a, i), j_end = segment_end(b, j);
        int order = segment_order(slice_range(a, i, i_end), slice_range(b, j, j_end));
        if (order) return order;
        if (i_end == a.length) return j_end == b.length ? 0 : -1;
        i = i_end + 1;
        j = j_end + 1;
    }
}

static bool matches_exact(const struct semver_comparator *cmp, struct semver ver) {
    if (ver.major != cmp->major) return false;
    if (cmp->has_minor && ver.minor != cmp->minor) return false;
    if (cmp->has_patch && ver.patch != cmp->patch) return false;
    return slice_equal(ver.pre, cmp->pre);
}

static bool matches_greater(const struct semver_comparator *cmp, struct semver ver) {
    if (ver.major != cmp->major) return ver.major > cmp->major;
    if (!cmp->has_minor) return false;
    if (ver.minor != cmp->minor) return ver.minor > cmp->minor;
    if (!cmp->has_patch) return false;
    if (ver.patch != cmp->patch) return ver.patch > cmp->patch;
    return prerelease_order(ver.pre, cmp->pre) > 0;
}

static bool matches_less(const struct semver_comparator *cmp, struct semver ver) {
    if (ver.major != cmp->major) return ver.major < cmp->major;
    if (!cmp->has_minor) return false;
    if (ver.minor != cmp->minor) return ver.minor < cmp->minor;
    if (!cmp->has_patch) return false;
    if (ver.patch != cmp->patch) return ver.patch < cmp->patch;
    return prerelease_order(ver.pre, cmp->pre) < 0;
}

static bool matches_tilde(const struct semver_comparator *cmp, struct semver ver) {
    if (ver.major != cmp->major) return false;
    if (cmp->has_minor && ver.minor != cmp->minor) return false;
    if (cmp->has_patch && ver.patch != cmp->patch) return ver.patch > cmp->patch;
    return prerelease_order(ver.pre, cmp->pre) >= 0;
}

static bool matches_caret(const struct semver_comparator *cmp, struct semver ver) {
    if (ver.major != cmp->major) return false;
    if (!cmp->has_minor) return true;
    if (!cmp->has_patch) return cmp->major > 0 ? ver.minor >= cmp->minor : ver.minor == cmp->minor;
    if (cmp->major > 0) {
        if (ver.minor != cmp->minor) return ver.minor > cmp->minor;
        if (ver.patch != cmp->patch) return ver.patch > cmp->patch;
    } else if (cmp->minor > 0) {
        if (ver.minor != cmp->minor) return false;
        if (ver.patch != cmp->patch) return ver.patch > cmp->patch;
    } else if (ver.minor != cmp->minor || ver.patch != cmp->patch) {
        return false;
    }
    return prerelease_order(ver.pre, cmp->pre) >= 0;
}

static bool matches_comparator(const struct semver_comparator *cmp, struct semver ver) {
    switch (cmp->operator) {
    case SEMVER_EXACT:
    case SEMVER_WILDCARD: return matches_exact(cmp, ver);
    case SEMVER_GREATER: return matches_greater(cmp, ver);
    case SEMVER_GREATER_EQUAL: return matches_exact(cmp, ver) || matches_greater(cmp, ver);
    case SEMVER_LESS: return matches_less(cmp, ver);
    case SEMVER_LESS_EQUAL: return matches_exact(cmp, ver) || matches_less(cmp, ver);
    case SEMVER_TILDE: return matches_tilde(cmp, ver);
    case SEMVER_CARET: return matches_caret(cmp, ver);
    }
    UNREACHABLE("semver operator");
}

// A pre-release version matches only a comparator with the same major.minor.patch and a pre-release.
static bool pre_is_compatible(const struct semver_comparator *cmp, struct semver ver) {
    return cmp->major == ver.major && cmp->has_minor && cmp->minor == ver.minor && cmp->has_patch
           && cmp->patch == ver.patch && cmp->pre.length > 0;
}

bool semver_range_has(struct semver_range range, struct semver version) {
    for (uint32_t i = 0; i < range.count; i++)
        if (!matches_comparator(&range.at[i], version)) return false;
    if (!version.pre.length) return true;
    for (uint32_t i = 0; i < range.count; i++)
        if (pre_is_compatible(&range.at[i], version)) return true;
    return false;
}
