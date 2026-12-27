#ifndef EXACT_H
#define EXACT_H

#ifdef __wasm__
#define EX_API(name) __attribute__((export_name(#name)))
EX_API(ex_buffer) char *ex_buffer(void);
#else
#define EX_API(name)
#endif

// The generated app.h is included by exact.c. One document per process.
// Node indices are stable and in preorder. All strings are UTF-8 and
// valid until the next event. No query returns a null string.
enum { EX_ROWS = 16 };
enum { EX_COLUMN, EX_ROW, EX_TEXT, EX_BUTTON, EX_INPUT, EX_TOGGLE };
EX_API(ex_init) void ex_init(void);
EX_API(ex_count) int ex_count(void);
EX_API(ex_parent) int ex_parent(int i); // -1 at the root
EX_API(ex_kind) int ex_kind(int i);
EX_API(ex_start) int ex_start(int i);
EX_API(ex_width) int ex_width(int i);
EX_API(ex_switch) int ex_switch(int i);
EX_API(ex_button_style) const char *ex_button_style(int i);
EX_API(ex_label_id) const char *ex_label_id(int i);
EX_API(ex_gap) int ex_gap(int i); // logical pixels
EX_API(ex_padding) int ex_padding(int i);
EX_API(ex_flex) int ex_flex(int i);       // grow weight
EX_API(ex_heading) int ex_heading(int i); // 0 for ordinary text
EX_API(ex_visible) int ex_visible(int i); // includes ancestor visibility
EX_API(ex_disabled) int ex_disabled(int i);
EX_API(ex_checked) int ex_checked(int i);
EX_API(ex_text) const char *ex_text(int i);   // text, button title, or current input value
EX_API(ex_label) const char *ex_label(int i); // accessibility name
EX_API(ex_placeholder) const char *ex_placeholder(int i);
EX_API(ex_id) const char *ex_id(int i);                 // testId or ""
EX_API(ex_press) int ex_press(int i);                   // button or toggle. Returns 1 if handled.
EX_API(ex_input) int ex_input(int i, const char *utf8); // 1 on success. Max 1023 bytes.
#endif
