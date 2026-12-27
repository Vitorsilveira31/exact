// The compiler assigns one destination to each string operation. The
// native and browser builds use the same runtime without a heap or libc.
#include "exact.h"
#include <stddef.h>

enum { CAP = 1024 };
typedef struct {
    int parent, kind, padding, gap, flex, heading;
    const char *text, *label, *placeholder, *id;
    int disabled, checked, visible, start, width, toggle, commit, full_width, top;
    const char *button_style, *label_id, *role, *name, *icon;
    int radio, pressed;
    int height, full_height, font_size, margin_top, min_zero;
    const char *tag, *dom_id, *option;
    int absolute, relative, selected;
    const char *controls, *nav_key, *nav_back;
} Node;

#ifdef __wasm__
void *memcpy(void *restrict dst, const void *restrict src, size_t n) {
    for (size_t i = 0; i < n; ++i)
        ((char *)dst)[i] = ((const char *)src)[i];
    return dst;
}
void *memset(void *dst, int c, size_t n) {
    for (size_t i = 0; i < n; ++i)
        ((char *)dst)[i] = (char)c;
    return dst;
}
static char input[CAP];
char *ex_buffer(void) { return input; }
#endif

static int overflow;
[[maybe_unused]] static int number(long long n) {
    if (n > 2147483647 || n < -2147483647LL - 1) {
        overflow = 1;
        return 0;
    }
    return (int)n;
}
[[maybe_unused]] static int equal(const char *a, const char *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}
static char *join(char *dst, const char *a, const char *b) {
    int n = 0;
    while (*a && n < CAP - 1)
        dst[n++] = *a++;
    while (*b && n < CAP - 1)
        dst[n++] = *b++;
    dst[n] = 0;
    if (*a || *b) overflow = 1;
    return dst;
}
[[maybe_unused]] static void copy_text(char *dst, const char *s) { join(dst, s, ""); }
[[maybe_unused]] static char *decimal(char *dst, int n) {
    char digits[10];
    unsigned u = n < 0 ? 0u - (unsigned)n : (unsigned)n;
    int i = 0, j = 0;
    do {
        digits[i++] = '0' + u % 10;
        u /= 10;
    } while (u);
    if (n < 0) dst[j++] = '-';
    while (i)
        dst[j++] = digits[--i];
    dst[j] = 0;
    return dst;
}

[[maybe_unused]] static int modulo(int a, int b) {
    if (!b) {
        overflow = 1;
        return 0;
    }
    return b == -1 ? 0 : a % b;
}

// Like Exact's web host, count UTF-16 code units, including surrogate pairs.
[[maybe_unused]] static int units(const char *s) {
    int n = 0;
    for (; *s; ++s) {
        unsigned char c = *s;
        if ((c & 0xc0) != 0x80) n += 1 + (c >= 0xf0);
    }
    return n;
}
static int whitespace(unsigned u) {
    return (u >= 9 && u <= 13) || u == 32 || u == 0xa0 || u == 0x1680 || (u >= 0x2000 && u <= 0x200a) ||
           u == 0x2028 || u == 0x2029 || u == 0x202f || u == 0x205f || u == 0x3000 || u == 0xfeff;
}
[[maybe_unused]] static const char *trim(char *dst, const char *s) {
    int n = 0, keep = 0;
    while (*s) {
        const char *start = s;
        unsigned u = (unsigned char)*s++;
        if (u >= 0xc0) {
            u &= u < 0xe0 ? 31 : u < 0xf0 ? 15 : 7;
            while ((*s & 0xc0) == 0x80)
                u = u * 64 + (*s++ & 63);
        }
        int space = whitespace(u);
        if (!space || n)
            while (start < s && n < CAP - 1)
                dst[n++] = *start++;
        if (!space) keep = n;
    }
    dst[keep] = 0;
    return dst;
}
[[maybe_unused]] static int search(const char *s, const char *part, int mode) {
    for (;;) {
        const char *a = s, *b = part;
        while (*b && *a == *b) {
            ++a;
            ++b;
        }
        if (!*b && (mode != 2 || !*a)) return 1;
        if (!*s || mode == 1) return 0;
        ++s;
    }
}

// UTF-8 otherwise sorts in code point order. In UTF-16 all astral values
// sort between the BMP ranges ending at D7FF and starting at E000.
static int order(unsigned char byte) { return byte == 0xee || byte == 0xef ? byte + 16 : byte; }
[[maybe_unused]] static int compare(const char *a, const char *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return order(*a) - order(*b);
}
[[maybe_unused]] static int choose(int a, int b, int minimum) { return (a < b) == minimum ? a : b; }
// Lists have a fixed upper bound so an edit never has to create a widget.
// Store values inline. A later edit to the input that supplied a row cannot
// change an item that was already added.
typedef struct {
    int count;
    char item[EX_ROWS][256];
} List;
[[maybe_unused]] static const List *literal_list(List *dst, const char **values) {
    dst->count = 0;
    while (*values) {
        const char *s = *values++;
        char *item = dst->item[dst->count++];
        int i = 0;
        while (*s && i < 255)
            item[i++] = *s++;
        item[i] = 0;
        if (*s) overflow = 1;
    }
    return dst;
}
static void append_list(List *dst, const List *src, int start, int end) {
    for (int i = start; i < end; ++i) {
        if (dst->count >= EX_ROWS) {
            overflow = 1;
            return;
        }
        int j = 0;
        char *d = dst->item[dst->count++];
        const char *s = src->item[i];
        do {
            d[j] = s[j];
        } while (s[j++]);
    }
}
[[maybe_unused]] static const List *concat_list(List *dst, const List *a, const List *b) {
    dst->count = 0;
    append_list(dst, a, 0, a->count);
    append_list(dst, b, 0, b->count);
    return dst;
}
static int offset(int v, int n) {
    if (v < 0) return v < -n ? 0 : v + n;
    return v > n ? n : v;
}
[[maybe_unused]] static const List *slice_list(List *dst, const List *src, int start, int end) {
    dst->count = 0;
    append_list(dst, src, offset(start, src->count), offset(end, src->count));
    return dst;
}
#include "navigation.h"
#include <app.h>

void ex_init(void) {
    overflow = 0;
    model = (struct Model){0};
    initial();
    render();
    if (overflow) {
        nodes[0] = (Node){.parent = -1,
                          .kind = EX_TEXT,
                          .visible = 1,
                          .text = "Exact: invalid arithmetic or oversized text at startup"};
    }
}
int ex_ready(void) { return !overflow; }
int ex_count(void) { return overflow ? 1 : (int)(sizeof nodes / sizeof nodes[0]); }
static int valid(int i) { return i >= 0 && i < ex_count(); }
int ex_parent(int i) { return valid(i) ? nodes[i].parent : -1; }
int ex_kind(int i) { return valid(i) ? nodes[i].kind : -1; }
int ex_commit_only(int i) { return valid(i) && nodes[i].commit; }
int ex_start(int i) { return valid(i) && nodes[i].start; }
int ex_width(int i) { return valid(i) ? nodes[i].width : 0; }
int ex_height(int i) { return valid(i) ? nodes[i].height : 0; }
int ex_full_height(int i) { return valid(i) && nodes[i].full_height; }
int ex_font_size(int i) { return valid(i) ? nodes[i].font_size : 0; }
int ex_margin_top(int i) { return valid(i) ? nodes[i].margin_top : 0; }
int ex_min_zero(int i) { return valid(i) ? nodes[i].min_zero : 0; }
const char *ex_tag(int i) { return valid(i) && nodes[i].tag ? nodes[i].tag : ""; }
int ex_absolute(int i) { return valid(i) && nodes[i].absolute; }
int ex_relative(int i) { return valid(i) && nodes[i].relative; }
int ex_selected(int i) { return valid(i) && nodes[i].selected; }
const char *ex_controls(int i) { return valid(i) && nodes[i].controls ? nodes[i].controls : ""; }
const char *ex_nav_key(int i) { return valid(i) && nodes[i].nav_key ? nodes[i].nav_key : ""; }
const char *ex_nav_back(int i) { return valid(i) && nodes[i].nav_back ? nodes[i].nav_back : ""; }
const char *ex_dom_id(int i) { return valid(i) && nodes[i].dom_id ? nodes[i].dom_id : ""; }
const char *ex_option(int i) { return valid(i) && nodes[i].option ? nodes[i].option : ""; }
int ex_switch(int i) { return valid(i) && nodes[i].toggle; }
int ex_radio(int i) { return valid(i) && nodes[i].radio; }
const char *ex_role(int i) { return valid(i) && nodes[i].role ? nodes[i].role : ""; }
const char *ex_name(int i) { return valid(i) && nodes[i].name ? nodes[i].name : ""; }
const char *ex_icon(int i) { return valid(i) && nodes[i].icon ? nodes[i].icon : ""; }
int ex_pressed(int i) { return valid(i) ? nodes[i].pressed - 1 : -1; }
int ex_explicit_style(int i) { return valid(i) && nodes[i].button_style; }
const char *ex_button_style(int i) {
    if (ex_explicit_style(i)) return nodes[i].button_style;
    return *ex_icon(i) && !*ex_text(i) ? "plain" : "bordered";
}
const char *ex_label_id(int i) { return valid(i) && nodes[i].label_id ? nodes[i].label_id : ""; }
int ex_gap(int i) { return valid(i) ? nodes[i].gap : 0; }
int ex_padding_top(int i) { return valid(i) ? nodes[i].top : 0; }
int ex_full_width(int i) { return valid(i) && nodes[i].full_width; }
int ex_padding(int i) { return valid(i) ? nodes[i].padding : 0; }
int ex_flex(int i) { return valid(i) ? nodes[i].flex : 0; }
int ex_heading(int i) { return valid(i) ? nodes[i].heading : 0; }
int ex_disabled(int i) { return !valid(i) || nodes[i].disabled; }
int ex_checked(int i) { return valid(i) && nodes[i].checked; }
const char *ex_text(int i) { return valid(i) && nodes[i].text ? nodes[i].text : ""; }
const char *ex_label(int i) { return valid(i) && nodes[i].label ? nodes[i].label : ""; }
const char *ex_placeholder(int i) {
    return valid(i) && nodes[i].placeholder ? nodes[i].placeholder : "";
}
const char *ex_id(int i) { return valid(i) && nodes[i].id ? nodes[i].id : ""; }
int ex_visible(int i) { return valid(i) && nodes[i].visible; }

static int commit(void) {
    previous = model;
    model = pending;
    render();
    if (!overflow) return 1;
    model = previous;
    overflow = 0;
    render();
    return 0;
}
static int event(int i, const char *value) {
    if (overflow || !ex_visible(i) || ex_disabled(i)) return 0;
    pending = model;
    if (!dispatch(i, value)) return 0;
    return commit();
}
#ifdef EX_ROUTES
static const NavStack *selected_stack(void) { return &model.tabs[model.nav.selected]; }
int ex_can_back(void) { return !overflow && selected_stack()->count > 1; }
int ex_back(void) {
    if (!ex_can_back()) return 0;
    pending = model;
    dispatch(-1, "");
    return commit();
}
const char *ex_location(void) {
    if (overflow) return "";
    return nav_top(selected_stack())->location;
}
int ex_go(const char *path) {
    if (overflow || !path || !*path) return 0;
    pending = model;
    if (!dispatch(-2, path) && !overflow) return 0;
    return commit();
}
#else
int ex_can_back(void) { return 0; }
int ex_back(void) { return 0; }
const char *ex_location(void) { return ""; }
int ex_go(const char *path) { (void)path; return 0; }
#endif
int ex_press(int i) {
    if (ex_kind(i) != EX_BUTTON && ex_kind(i) != EX_TOGGLE) return 0;
    return event(i, "");
}
int ex_input(int i, const char *s) {
    if (ex_kind(i) != EX_INPUT || !s) return 0;
    for (int j = 0; j < CAP; ++j)
        if (!s[j]) return event(i, s);
    return 0;
}
