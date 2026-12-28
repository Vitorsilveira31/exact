// Loaded into the app. Opens and closes the keyboard and records, in every frame, the distance
// from the end of the list to the field under it, as the screen shows them. `--drag` puts a finger
// on the list in the middle of an opening, `--back` in the middle of a closing. `--send` adds a
// message then, and `--short` starts with a list that the open keyboard only partly covers.
@import ObjectiveC;
@import QuartzCore;
@import UIKit;

static NSString *const travel = @"exact-reveal";

@interface UITouch (Finger)
- (void)setWindow:(UIWindow *)window;
- (void)setView:(UIView *)view;
- (void)setPhase:(UITouchPhase)phase;
- (void)setTimestamp:(NSTimeInterval)time;
- (void)setTapCount:(NSUInteger)count;
- (void)_setIsFirstTouchForView:(BOOL)first;
- (void)_setLocationInWindow:(CGPoint)place resetPrevious:(BOOL)reset;
@end

@interface UIEvent (Finger)
- (void)_clearTouches;
- (void)_addTouch:(UITouch *)touch forDelayedDelivery:(BOOL)delayed;
@end

@interface UIApplication (Finger)
- (UIEvent *)_touchesEvent;
@end

@interface Reveal : NSObject
@end

@implementation Reveal {
  UIWindow *window;
  UIScrollView *port;
  UIView *field;
  NSMutableArray *rows;
  CADisplayLink *link;
  NSInteger step, still, frames;
  double rest, finger;
  UITouch *touch;
}

static Reveal *probe;

// The seeded faults drop the reveal's travel, or hide it from the host.
static void drop(void) {
  SEL add = @selector(addAnimation:forKey:);
  Method method = class_getInstanceMethod(CALayer.class, add);
  void (*original)(id, SEL, id, id) = (void *)method_getImplementation(method);
  method_setImplementation(
      method, imp_implementationWithBlock(^(CALayer *layer, CAAnimation *motion, NSString *key) {
        if (![key isEqual:travel]) original(layer, add, motion, key);
      }));
}

static void hide(NSString *hidden) {
  SEL read = @selector(animationForKey:);
  Method method = class_getInstanceMethod(CALayer.class, read);
  id (*original)(id, SEL, id) = (void *)method_getImplementation(method);
  method_setImplementation(method, imp_implementationWithBlock(^id(CALayer *layer, NSString *key) {
                             return [key isEqual:hidden] ? nil : original(layer, read, key);
                           }));
}

+ (void)load {
  NSArray *arguments = NSProcessInfo.processInfo.arguments;
  if ([arguments containsObject:@"--drop"]) drop();
  if ([arguments containsObject:@"--hide"]) hide(travel);
  if ([arguments containsObject:@"--hide-resize"]) hide(@"bounds.origin");
  probe = [Reveal new];
  probe->rows = [NSMutableArray new];
  [NSNotificationCenter.defaultCenter addObserver:probe
                                         selector:@selector(active:)
                                             name:UISceneDidActivateNotification
                                           object:nil];
}

- (void)active:(NSNotification *)note {
  if (link) return;
  window = ((UIWindowScene *)note.object).windows.firstObject;
  link = [CADisplayLink displayLinkWithTarget:self selector:@selector(tick)];
  [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

- (void)find:(UIView *)view {
  if ([view isKindOfClass:UITextView.class] && ((UITextView *)view).editable) {
    field = view;
  } else if ([view isKindOfClass:UIScrollView.class] && ![view isKindOfClass:UITextView.class]) {
    port = (UIScrollView *)view;
  }
  for (UIView *child in view.subviews) [self find:child];
}

- (UIControl *)button:(NSString *)name in:(UIView *)view {
  if ([view.accessibilityIdentifier isEqual:name]) return (UIControl *)view;
  for (UIView *child in view.subviews) {
    UIControl *found = [self button:name in:child];
    if (found) return found;
  }
  return nil;
}

- (void)press:(NSString *)name {
  [[self button:name in:window] sendActionsForControlEvents:UIControlEventTouchUpInside];
}

// Pause before lifting on dismissal so momentum cannot carry the list back into range.
- (void)drag {
  UITouchPhase phase = UITouchPhaseMoved;
  BOOL closing = step == 2;
  // Cross the pan threshold in one move while the field is still in flight.
  if (!closing || frames < 14) finger += closing && frames == 1 ? 14 : 4;
  frames++;
  if (!touch) {
    phase = UITouchPhaseBegan;
    finger = 200;
    touch = [UITouch new];
    touch.window = window;
    touch.view = [window hitTest:CGPointMake(200, finger) withEvent:nil];
    touch.tapCount = 1;
    [touch _setIsFirstTouchForView:YES];
  } else if (frames == (closing ? 26 : 40)) {
    phase = [NSProcessInfo.processInfo.arguments containsObject:@"--cancel"] ? UITouchPhaseCancelled
                                                                          : UITouchPhaseEnded;
  }
  [touch _setLocationInWindow:CGPointMake(200, finger) resetPrevious:phase == UITouchPhaseBegan];
  touch.phase = phase;
  touch.timestamp = NSProcessInfo.processInfo.systemUptime;
  UIEvent *event = [UIApplication.sharedApplication _touchesEvent];
  [event _clearTouches];
  [event _addTouch:touch forDelayedDelivery:NO];
  [UIApplication.sharedApplication sendEvent:event];
}

- (void)tick {
  if (!field || !port) return [self find:window];
  NSArray *arguments = NSProcessInfo.processInfo.arguments;
  CALayer *root = window.layer.presentationLayer;
  CALayer *list = port.layer.presentationLayer, *input = field.layer.presentationLayer;
  if (!root || !list || !input || (step + still == 0 && port.contentOffset.y <= 0)) return;
  double end = [list convertPoint:CGPointMake(0, port.contentSize.height) toLayer:root].y;
  double top = [input convertPoint:input.bounds.origin toLayer:root].y;
  if (step > 0) {
    [rows addObject:@{
      @"step" : @(step), @"gap" : @(top - end), @"top" : @(top),
      @"masked" : port.layer.mask ? @YES : @NO, @"shown" : @(list.bounds.origin.y),
      @"limit" : @(port.contentSize.height + port.adjustedContentInset.bottom
                   - port.bounds.size.height),
      @"finger" : @(finger), @"dragging" : @(port.isDragging), @"acted" : frames > 0 ? @YES : @NO
    }];
  }
  for (NSString *act in @[ @"--drag", @"--back", @"--send" ]) {
    if ([arguments containsObject:act]) return [self interrupt:top];
  }
  BOOL opening = step == 1 || step == 3;
  // Dismiss the third step's keyboard while the page still rises with it.
  BOOL cut = step == 3 && rest - top > 30;
  BOOL done = port.layer.animationKeys.count == 0 && (opening ? rest - top > 100 : top >= rest);
  if (step > 0 && !cut && !done) return;
  if (!cut && ++still < 20) return;
  still = 0;
  if (step == 0) rest = top;
  if (++step == 5) return [self finish];
  if (step % 2) {
    [field becomeFirstResponder];
  } else {
    [window endEditing:YES];
  }
}

// Opens the keyboard, for `--back` also closes it, and acts once in the middle of that motion.
- (void)interrupt:(double)top {
  NSArray *arguments = NSProcessInfo.processInfo.arguments;
  if (step == 0) {
    still++;
    if (still == 20 && [arguments containsObject:@"--short"]) [self press:@"clear"];
    if (still < 40) return;
    rest = top;
    step = 1;
    still = 0;
    [field becomeFirstResponder];
  } else if (step == 1 && [arguments containsObject:@"--back"]) {
    if (rest - top < 200 || port.layer.animationKeys.count || ++still < 20) return;
    step = 2;
    rest = top;
    [window endEditing:YES];
  } else if (frames == 0 && fabs(top - rest) < ([arguments containsObject:@"--early"] ? 1 : 100)) {
    return;
  } else if ([arguments containsObject:@"--send"]) {
    if (frames == 0) [self press:@"send"];
    if (++frames == 40) [self finish];
  } else {
    if (touch && (touch.phase == UITouchPhaseEnded || touch.phase == UITouchPhaseCancelled)) {
      if (port.isDragging || port.isDecelerating || port.layer.animationKeys.count) {
        still = 0;
      } else if (++still >= 3) {
        [self finish];
      }
      return;
    }
    still = 0;
    [self drag];
    if (step == 1 && touch.phase == UITouchPhaseEnded) [self finish];
  }
}

- (void)finish {
  [link invalidate];
  NSURL *documents = [NSFileManager.defaultManager URLsForDirectory:NSDocumentDirectory
                                                          inDomains:NSUserDomainMask].firstObject;
  NSData *report = [NSJSONSerialization dataWithJSONObject:rows options:0 error:nil];
  [report writeToURL:[documents URLByAppendingPathComponent:@"reveal.json"] atomically:YES];
}

@end
