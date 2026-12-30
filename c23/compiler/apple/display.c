// apple/src/display.rs
#include "apple.h"
#include <math.h>

#if EXACT_IOS
void *objc_getClass(const char *name);
void *sel_registerName(const char *name);
// objc_msgSend, typed for each return the Rust transmutes it to.
void *objc_send_object(void *receiver, const void *selector) __asm__("_objc_msgSend");
double objc_send_scale(void *receiver, const void *selector) __asm__("_objc_msgSend");

// display.rs:16-28
float display_scale(void) {
    void *traits =
        objc_send_object(objc_getClass("UITraitCollection"), sel_registerName("currentTraitCollection"));
    double scale = objc_send_scale(traits, sel_registerName("displayScale"));
    return fmaxf((float)scale, 1.f);
}
#endif
