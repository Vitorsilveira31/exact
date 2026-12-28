// The account origin's C entries for an app with several windows (LLP 1172.009.001 §3, §4), after
// `exact_apple_account_origin.h`. They take the place of `exact_account_origin_mount` and
// `exact_account_origin_view`. A window's id is its view's session, and never names a second
// window.

// Opens a window at a location. A pump after it shows the window's engine.
void exact_account_origin_open_window(void *origin, uint64_t window, const uint8_t *url, size_t len);
// The window closed: its own requests and its own sign-in end, and its edits are still saved.
void exact_account_origin_close_window(void *origin, uint64_t window);
// The engine that the window shows now, counted from 1 for the whole app; 0 while it shows none.
uint64_t exact_account_origin_window_mount(void *origin, uint64_t window);
// A session view's handle for that mount, freed by `exact_account_view_free`.
void *exact_account_origin_window_view(void *origin, uint64_t window);
// Whether the login changed. The host then takes every window's view out in this turn, with all
// that it presents, and calls `views_gone`. Nothing is answered or handed out before.
bool exact_account_origin_leaving(void *origin);
void exact_account_origin_views_gone(void *origin);
// The window that asked for the sign-in now open; 0 without one.
uint64_t exact_account_origin_signing_in(void *origin);
// The app quits: closes every window and waits, for the time given at most, until the admitted
// edits are saved.
void exact_account_origin_finish(void *origin, uint64_t milliseconds);
// What the app asked of its windows next: 1 opens one, 2 closes this one, and 0 is nothing. What
// it lends lasts until the next call.
uint32_t exact_account_view_take_window_intent(void *view, const uint8_t **url, size_t *url_len,
                                               const uint8_t **target, size_t *target_len,
                                               bool *flag, uint64_t *epoch);
const uint8_t *exact_account_view_url(void *view, size_t *len);
