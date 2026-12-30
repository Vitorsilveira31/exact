#ifndef COMPILER_WINDOWS_TEXT_H
#define COMPILER_WINDOWS_TEXT_H
#pragma push_macro("TEXT")
#undef TEXT
#include <windows.h>
#include <wchar.h>
#pragma pop_macro("TEXT")
#include "file.h"

// Win32 strings are terminated. Reject embedded NULs before passing text to the system.
bool windows_wide(struct slice text, wchar_t **out, struct file_error *error);
bool windows_utf8(const wchar_t *text, size_t count, struct slice *out, struct file_error *error);
bool windows_fail(DWORD code, struct file_error *error);
#endif
