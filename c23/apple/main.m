#include "exact.h"
#import <TargetConditionals.h>
#ifdef EX_PERSIST_HOST
#include <string.h>
#endif
@class EXTransfer, EXDeadline;

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
typedef NSView EXView;
typedef NSControl EXControl;

@interface EXPage : NSView
@end
@implementation EXPage
- (BOOL)isFlipped { return YES; }
@end

@interface EXScreen : NSViewController <NSTextFieldDelegate>
#else
#import <UIKit/UIKit.h>
typedef UIView EXView;
typedef UIControl EXControl;

@interface EXScreen : UIViewController <UITextFieldDelegate>
#endif
@property(nonatomic, strong) NSMutableArray<EXView *> *nodes;
@property(nonatomic, strong) NSArray<NSLayoutConstraint *> *layout;
#ifdef EX_PERSIST_HOST
@property(nonatomic, strong) NSMutableArray<NSData *> *saved;
#endif
#ifdef EX_LOCAL_ONLY_HOST
@property(nonatomic, copy) NSString *identity;
#endif
#ifdef EX_TIMERS_HOST
@property(nonatomic, strong) NSMutableDictionary<NSNumber *, EXDeadline *> *deadlines;
#endif
#ifdef EX_HTTP_HOST
@property(nonatomic, strong) NSMutableDictionary<NSNumber *, EXTransfer *> *transfers;
#endif
#if defined(EX_HTTP_HOST) || defined(EX_TIMERS_HOST)
@property(nonatomic) NSTimeInterval epoch;
- (void)markTime;
#endif
- (void)refresh;
@end

static NSString *string(const char *utf8) {
    return [NSString stringWithUTF8String:utf8] ?: @"";
}

#ifdef EX_HTTP_HOST
#include "http.h"
#endif

#ifdef EX_TIMERS_HOST
@interface EXDeadline : NSObject
@property(nonatomic) int token, delay;
@property(nonatomic, strong) NSTimer *timer;
@end
@implementation EXDeadline
@end
#endif

#ifdef EX_PERSIST_HOST
// The C runtime reuses its JSON buffer on the next query.
static NSData *settingData(int i, NSData *saved) {
    const char *value = ex_persist_json(i);
    size_t size = strlen(value);
    if (saved && saved.length == size && (!size || !memcmp(saved.bytes, value, size))) return saved;
    return [NSData dataWithBytes:value length:size];
}
#endif

@implementation EXScreen

#ifdef EX_PERSIST_HOST
- (void)openSettings {
    if (self.saved) return;
    NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
    ex_persist_begin();
    for (int i = 0; i < ex_persist_count(); ++i) {
        NSString *key = string(ex_persist_key(i));
        NSData *value = [defaults objectForKey:key];
        if (!value) continue;
        if (![value isKindOfClass:NSData.class] || value.length >= EX_PERSIST_BYTES ||
            !ex_persist_load(i, value.bytes, (int)value.length))
            NSLog(@"Unable to load %@. Keeping the initial value.", key);
    }
    if (!ex_persist_apply()) NSLog(@"Settings refused. Keeping the initial values.");
    self.saved = [NSMutableArray array];
    for (int i = 0; i < ex_persist_count(); ++i) [self.saved addObject:settingData(i, nil)];
}

- (void)saveSettings {
    NSUserDefaults *defaults = NSUserDefaults.standardUserDefaults;
    for (int i = 0; i < ex_persist_count(); ++i) {
        NSData *value = settingData(i, self.saved[i]);
        if (value == self.saved[i]) continue;
        NSString *key = string(ex_persist_key(i));
        if (!value.length) {
            NSLog(@"Unable to save %@. Keeping the previous value.", key);
            continue;
        }
        [defaults setObject:value forKey:key];
        self.saved[i] = value;
    }
}
#endif

#if defined(EX_HTTP_HOST) || defined(EX_TIMERS_HOST)
- (void)markTime {
    ex_set_time((NSProcessInfo.processInfo.systemUptime - self.epoch) * 1000.0);
}

- (void)dealloc {
#ifdef EX_TIMERS_HOST
    for (EXDeadline *deadline in _deadlines.allValues) [deadline.timer invalidate];
#endif
#ifdef EX_HTTP_HOST
    for (EXTransfer *transfer in _transfers.allValues) [transfer cancel];
#endif
}
#endif

#ifdef EX_TIMERS_HOST
- (void)syncTimers {
    __weak EXScreen *weakScreen = self;
    for (int i = 0; i < ex_timer_count(); ++i) {
        int delay = ex_timer_delay(i), token = ex_timer_token(i);
        EXDeadline *active = self.deadlines[@(i)];
        if (active && active.delay == delay && active.token == token) continue;
        if (active) {
            [active.timer invalidate];
            [self.deadlines removeObjectForKey:@(i)];
        }
        if (delay <= 0) continue;
        EXDeadline *next = [EXDeadline new];
        next.delay = delay;
        next.token = token;
        next.timer = [NSTimer timerWithTimeInterval:delay / 1000.0 repeats:NO block:^(NSTimer *timer) {
            EXScreen *screen = weakScreen;
            if (screen.deadlines[@(i)].timer != timer) return;
            [screen.deadlines removeObjectForKey:@(i)];
            [screen markTime];
            if (ex_timer_token(i) == token && ex_timer_fire(i)) [screen refresh];
            else [screen syncTimers];
        }];
        self.deadlines[@(i)] = next;
        [NSRunLoop.mainRunLoop addTimer:next.timer forMode:NSRunLoopCommonModes];
    }
}
#endif

- (void)pressed:(EXControl *)sender {
#if defined(EX_HTTP_HOST) || defined(EX_TIMERS_HOST)
    [self markTime];
#endif
    ex_press((int)sender.tag);
    [self refresh];
}

#if TARGET_OS_OSX
- (void)controlTextDidChange:(NSNotification *)notification {
    NSTextField *field = notification.object;
    if ([(NSTextView *)field.currentEditor hasMarkedText]) return;
#if defined(EX_HTTP_HOST) || defined(EX_TIMERS_HOST)
    [self markTime];
#endif
    ex_input((int)field.tag, field.stringValue.UTF8String);
    [self refresh];
}

- (EXView *)makeNode:(int)i {
    NSControl *control;
    switch (ex_kind(i)) {
    case EX_BUTTON:
        control = [NSButton buttonWithTitle:@"" target:self action:@selector(pressed:)];
        break;
    case EX_TOGGLE:
        control = [NSButton checkboxWithTitle:@"" target:self action:@selector(pressed:)];
        break;
    case EX_INPUT: {
        NSTextField *field = [NSTextField textFieldWithString:@""];
        field.delegate = self;
        control = field;
        break;
    }
    case EX_TEXT: {
        NSTextField *text = [NSTextField wrappingLabelWithString:@""];
        int level = ex_heading(i);
        text.font = [NSFont monospacedDigitSystemFontOfSize:level == 1 ? 26 : level ? 18 : NSFont.systemFontSize
                                                     weight:level ? NSFontWeightBold : NSFontWeightRegular];
        control = text;
        break;
    }
    default:
        return [NSView new];
    }
    control.tag = i;
    return control;
}

- (void)update:(EXView *)node index:(int)i {
    if (![node isKindOfClass:NSControl.class]) return;
    NSControl *control = (NSControl *)node;
    control.enabled = !ex_disabled(i);
    NSString *label = string(ex_label(i));
    [control setAccessibilityLabel:label.length ? label : nil];
    switch (ex_kind(i)) {
    case EX_TOGGLE:
        [(NSButton *)node setState:ex_checked(i) ? NSControlStateValueOn : NSControlStateValueOff];
        [(NSButton *)node setTitle:label];
        break;
    case EX_BUTTON:
        [(NSButton *)node setTitle:string(ex_text(i))];
        break;
    case EX_INPUT: {
        NSTextField *field = (NSTextField *)node;
        field.placeholderString = string(ex_placeholder(i));
        if ([(NSTextView *)field.currentEditor hasMarkedText]) break;
        NSString *value = string(ex_text(i));
        if (![field.stringValue isEqualToString:value]) field.stringValue = value;
        break;
    }
    case EX_TEXT:
        control.stringValue = string(ex_text(i));
        break;
    }
}

#else

- (void)editing:(UITextField *)field {
    if (field.markedTextRange) return;
#if defined(EX_HTTP_HOST) || defined(EX_TIMERS_HOST)
    [self markTime];
#endif
    ex_input((int)field.tag, field.text.UTF8String ?: "");
    [self refresh];
}

- (BOOL)textFieldShouldReturn:(UITextField *)field {
    [field resignFirstResponder];
    return YES;
}

- (EXView *)makeNode:(int)i {
    switch (ex_kind(i)) {
    case EX_BUTTON: {
        UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
        button.configuration = UIButtonConfiguration.borderedButtonConfiguration;
        [button addTarget:self action:@selector(pressed:) forControlEvents:UIControlEventTouchUpInside];
        return button;
    }
    case EX_TOGGLE: {
        UISwitch *toggle = [UISwitch new];
        toggle.tag = i;
        [toggle addTarget:self action:@selector(pressed:) forControlEvents:UIControlEventValueChanged];
        UILabel *title = [UILabel new];
        title.numberOfLines = 0;
        title.font = [UIFont preferredFontForTextStyle:UIFontTextStyleBody];
        title.adjustsFontForContentSizeCategory = YES;
        title.isAccessibilityElement = NO;
        UIStackView *row = [[UIStackView alloc] initWithArrangedSubviews:@[title, toggle]];
        row.alignment = UIStackViewAlignmentCenter;
        row.spacing = 8;
        return row;
    }
    case EX_INPUT: {
        UITextField *field = [UITextField new];
        field.borderStyle = UITextBorderStyleRoundedRect;
        field.delegate = self;
        [field addTarget:self action:@selector(editing:) forControlEvents:UIControlEventEditingChanged];
        return field;
    }
    case EX_TEXT: {
        UILabel *text = [UILabel new];
        int level = ex_heading(i);
        UIFontTextStyle style = level == 1 ? UIFontTextStyleTitle1 : level ? UIFontTextStyleHeadline : UIFontTextStyleBody;
        UIFont *font = [UIFont monospacedDigitSystemFontOfSize:level == 1 ? 28 : 17
                                                      weight:level ? UIFontWeightBold : UIFontWeightRegular];
        text.font = [[UIFontMetrics metricsForTextStyle:style] scaledFontForFont:font];
        text.adjustsFontForContentSizeCategory = YES;
        if (level) text.accessibilityTraits |= UIAccessibilityTraitHeader;
        text.numberOfLines = 0;
        return text;
    }
    default:
        return [UIView new];
    }
}

- (void)update:(EXView *)node index:(int)i {
    NSString *label = string(ex_label(i));
    if (ex_kind(i) == EX_TOGGLE) {
        UIStackView *row = (UIStackView *)node;
        [(UILabel *)row.arrangedSubviews.firstObject setText:label];
        node = row.arrangedSubviews.lastObject;
        [(UISwitch *)node setOn:ex_checked(i)];
    }
    if ([node isKindOfClass:UIControl.class]) [(UIControl *)node setEnabled:!ex_disabled(i)];
    node.accessibilityLabel = label.length ? label : nil;
    switch (ex_kind(i)) {
    case EX_TEXT:
        [(UILabel *)node setText:string(ex_text(i))];
        break;
    case EX_BUTTON:
        [(UIButton *)node setTitle:string(ex_text(i)) forState:UIControlStateNormal];
        break;
    case EX_INPUT: {
        UITextField *field = (UITextField *)node;
        field.placeholder = string(ex_placeholder(i));
        NSString *value = string(ex_text(i));
        if (!field.markedTextRange && ![field.text isEqualToString:value]) field.text = value;
        break;
    }
    }
}
#endif

// Each row or column is a chain of visible children. Keep the controls and
// their editors alive when an 'if' changes which children participate.
- (void)arrange:(int)p constraints:(NSMutableArray<NSLayoutConstraint *> *)rules {
    EXView *parent = self.nodes[p], *last = nil, *flex = nil;
    BOOL row = ex_kind(p) == EX_ROW;
    CGFloat padding = ex_padding(p);
    int weight = 0;
    for (int i = p + 1; i < ex_count() && ex_parent(i) >= p; i++) {
        if (ex_parent(i) != p || !ex_visible(i)) continue;
        EXView *child = self.nodes[i];
        CGFloat inset = last ? ex_gap(p) : padding;
        if (row) {
            [rules addObject:[child.leadingAnchor constraintEqualToAnchor:last ? last.trailingAnchor : parent.leadingAnchor constant:inset]];
            [rules addObject:[child.centerYAnchor constraintEqualToAnchor:parent.centerYAnchor]];
            [rules addObject:[child.topAnchor constraintGreaterThanOrEqualToAnchor:parent.topAnchor constant:padding]];
        } else {
            [rules addObject:[child.topAnchor constraintEqualToAnchor:last ? last.bottomAnchor : parent.topAnchor constant:inset]];
            [rules addObject:[child.leadingAnchor constraintEqualToAnchor:parent.leadingAnchor constant:padding]];
            [rules addObject:[child.trailingAnchor constraintEqualToAnchor:parent.trailingAnchor constant:-padding]];
        }
        if (ex_flex(i)) {
#if TARGET_OS_OSX
            [child setContentHuggingPriority:100 forOrientation:row ? NSLayoutConstraintOrientationHorizontal
                                                                    : NSLayoutConstraintOrientationVertical];
#else
            [child setContentHuggingPriority:100 forAxis:row ? UILayoutConstraintAxisHorizontal
                                                             : UILayoutConstraintAxisVertical];
#endif
            if (flex) {
                NSLayoutDimension *dimension = row ? child.widthAnchor : child.heightAnchor;
                NSLayoutDimension *first = row ? flex.widthAnchor : flex.heightAnchor;
                NSLayoutConstraint *ratio = [dimension constraintEqualToAnchor:first multiplier:(CGFloat)ex_flex(i) / weight];
                ratio.priority = 749;
                [rules addObject:ratio];
            } else {
                flex = child;
                weight = ex_flex(i);
            }
        }
        last = child;
    }
    if (!last) {
        [rules addObject:[parent.heightAnchor constraintEqualToConstant:2 * padding]];
    } else if (row) {
        [rules addObject:flex ? [last.trailingAnchor constraintEqualToAnchor:parent.trailingAnchor constant:-padding]
                              : [last.trailingAnchor constraintLessThanOrEqualToAnchor:parent.trailingAnchor constant:-padding]];
        NSLayoutConstraint *shrink = [parent.heightAnchor constraintEqualToConstant:0];
        shrink.priority = 1;
        [rules addObject:shrink];
    } else {
        [rules addObject:[last.bottomAnchor constraintEqualToAnchor:parent.bottomAnchor constant:-padding]];
    }
}

- (void)refresh {
#ifdef EX_LOCAL_ONLY_HOST
    for (int i = 0; i < ex_request_count(); ++i) {
        if (![string(ex_request_url(i)) isEqualToString:@"local:processIdentity"]) continue;
        if (!self.identity) self.identity = [NSString stringWithFormat:@"\"%@\"", NSUUID.UUID.UUIDString];
        ex_respond(i, ex_request_token(i), self.identity.UTF8String, (int)self.identity.length);
    }
#endif
#ifdef EX_PERSIST_HOST
    [self saveSettings];
#endif
#ifdef EX_HTTP_HOST
    syncRequests(self);
#endif
#ifdef EX_TIMERS_HOST
    [self syncTimers];
#endif
    BOOL changed = !self.layout;
    for (int i = 0; i < ex_count(); i++) {
        EXView *node = self.nodes[i];
        BOOL hide = !ex_visible(i);
        if (node.hidden != hide) {
            node.hidden = hide;
            changed = YES;
        }
        [self update:node index:i];
    }
    if (!changed) return;
    if (self.layout) [NSLayoutConstraint deactivateConstraints:self.layout];
    NSMutableArray *rules = [NSMutableArray array];
    for (int i = 0; i < ex_count(); i++) {
        if (ex_visible(i) && (ex_kind(i) == EX_ROW || ex_kind(i) == EX_COLUMN))
            [self arrange:i constraints:rules];
    }
    if (!ex_visible(0)) [rules addObject:[self.nodes[0].heightAnchor constraintEqualToConstant:0]];
    [NSLayoutConstraint activateConstraints:rules];
    self.layout = rules;
}

- (void)loadView {
#ifdef EX_PERSIST_HOST
    [self openSettings];
#endif
#if defined(EX_HTTP_HOST) || defined(EX_TIMERS_HOST)
    self.epoch = NSProcessInfo.processInfo.systemUptime;
#endif
#ifdef EX_TIMERS_HOST
    self.deadlines = [NSMutableDictionary dictionary];
#endif
#ifdef EX_HTTP_HOST
    self.transfers = [NSMutableDictionary dictionary];
#endif
    self.nodes = [NSMutableArray array];
    for (int i = 0; i < ex_count(); i++) {
        EXView *node = [self makeNode:i];
        node.translatesAutoresizingMaskIntoConstraints = NO;
#if TARGET_OS_OSX
        if (*ex_id(i)) [node setAccessibilityIdentifier:string(ex_id(i))];
#else
        node.tag = i;
        EXView *target = ex_kind(i) == EX_TOGGLE ? ((UIStackView *)node).arrangedSubviews.lastObject : node;
        if (*ex_id(i)) target.accessibilityIdentifier = string(ex_id(i));
#endif
        [self.nodes addObject:node];
        if (i) [self.nodes[ex_parent(i)] addSubview:node];
    }
    EXView *root = self.nodes[0];
#if TARGET_OS_OSX
    NSScrollView *scroll = [NSScrollView new];
    scroll.hasVerticalScroller = YES;
    EXPage *page = [EXPage new];
    page.translatesAutoresizingMaskIntoConstraints = NO;
    scroll.documentView = page;
    self.view = scroll;
    [page addSubview:root];
    [NSLayoutConstraint activateConstraints:@[
        [page.leadingAnchor constraintEqualToAnchor:scroll.contentView.leadingAnchor],
        [page.topAnchor constraintEqualToAnchor:scroll.contentView.topAnchor],
        [page.widthAnchor constraintEqualToAnchor:scroll.contentView.widthAnchor],
    ]];
#else
    self.view = [UIView new];
    self.view.backgroundColor = UIColor.systemBackgroundColor;
    UIScrollView *scroll = [UIScrollView new];
    scroll.translatesAutoresizingMaskIntoConstraints = NO;
    scroll.keyboardDismissMode = UIScrollViewKeyboardDismissModeInteractive;
    scroll.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
    [self.view addSubview:scroll];
    [scroll addSubview:root];
    UILayoutGuide *page = scroll.contentLayoutGuide;
    UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [scroll.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor],
        [scroll.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor],
        [scroll.topAnchor constraintEqualToAnchor:safe.topAnchor],
        [scroll.bottomAnchor constraintEqualToAnchor:self.view.keyboardLayoutGuide.topAnchor],
        [root.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor],
    ]];
#endif
    [NSLayoutConstraint activateConstraints:@[
        [root.leadingAnchor constraintEqualToAnchor:page.leadingAnchor],
        [root.trailingAnchor constraintEqualToAnchor:page.trailingAnchor],
        [root.topAnchor constraintEqualToAnchor:page.topAnchor],
        [root.bottomAnchor constraintEqualToAnchor:page.bottomAnchor],
    ]];
    [self refresh];
}

@end

#if TARGET_OS_OSX
@interface EXApp : NSObject <NSApplicationDelegate>
@property(nonatomic, strong) NSWindow *window;
@end

@implementation EXApp
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    NSMenu *main = [NSMenu new];
    NSMenu *app = [NSMenu new];
    [app addItemWithTitle:@"Quit ExactC23" action:@selector(terminate:) keyEquivalent:@"q"];
    [main addItemWithTitle:@"ExactC23" action:NULL keyEquivalent:@""].submenu = app;
    NSMenu *edit = [[NSMenu alloc] initWithTitle:@"Edit"];
    [edit addItemWithTitle:@"Cut" action:@selector(cut:) keyEquivalent:@"x"];
    [edit addItemWithTitle:@"Copy" action:@selector(copy:) keyEquivalent:@"c"];
    [edit addItemWithTitle:@"Paste" action:@selector(paste:) keyEquivalent:@"v"];
    [edit addItemWithTitle:@"Select All" action:@selector(selectAll:) keyEquivalent:@"a"];
    [main addItemWithTitle:@"Edit" action:NULL keyEquivalent:@""].submenu = edit;
    NSApp.mainMenu = main;

    self.window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 480, 560)
        styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable
        backing:NSBackingStoreBuffered defer:NO];
    self.window.releasedWhenClosed = NO;
    self.window.title = @"ExactC23";
    self.window.contentViewController = [EXScreen new];
    self.window.contentMinSize = NSMakeSize(300, 200);
    [self.window center];
    [self.window makeKeyAndOrderFront:nil];
    [NSApp activate];
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app {
    return YES;
}
@end

int main(void) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
        __attribute__((objc_precise_lifetime)) EXApp *delegate = [EXApp new];
        NSApp.delegate = delegate;
        ex_init();
        [NSApp run];
    }
    return 0;
}
#else
@interface EXScene : UIResponder <UIWindowSceneDelegate>
@property(nonatomic, strong) UIWindow *window;
@end
@implementation EXScene
- (void)scene:(UIScene *)scene willConnectToSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options {
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
    self.window.rootViewController = [EXScreen new];
    [self.window makeKeyAndVisible];
}
@end

@interface EXApp : UIResponder <UIApplicationDelegate>
@end
@implementation EXApp
- (UISceneConfiguration *)application:(UIApplication *)app
    configurationForConnectingSceneSession:(UISceneSession *)session options:(UISceneConnectionOptions *)options {
    UISceneConfiguration *config = [[UISceneConfiguration alloc] initWithName:nil sessionRole:session.role];
    config.delegateClass = EXScene.class;
    return config;
}
@end

int main(int argc, char **argv) {
    @autoreleasepool {
        ex_init();
        return UIApplicationMain(argc, argv, nil, NSStringFromClass(EXApp.class));
    }
}
#endif
