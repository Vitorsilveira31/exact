#pragma once

#include "Bridge.h"
#include <UIKit/UIKit.h>
#include <objc/message.h>
#include <objc/runtime.h>

// Swift resolves imported extension methods in the module that declares their receiver.
@class UIView;

// A snap-only host adopts UIScrollViewDelegate without a reporting scroll.
// Forward the interrupted turn exactly when the host implements the optional callback.
static inline void exact_finish_snap(UIView *host, UIScrollView *scroll)
    __attribute__((swift_name("UIView.scrollViewDidEndDecelerating(self:_:)")));

static inline void exact_finish_snap(UIView *host, UIScrollView *scroll) {
    SEL finish = sel_registerName("scrollViewDidEndDecelerating:");
    if (class_respondsToSelector(object_getClass(host), finish))
        ((void (*)(id, SEL, UIScrollView *))objc_msgSend)(host, finish, scroll);
}
