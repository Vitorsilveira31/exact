// modules/packages/notifications/src/lib.rs and modules/schema/src/local.rs
#include "apk-provider-schema.h"
#include "mobile-media.h"

static const char declaration[] = {
#embed "../../../modules/registry/declarations/notifications.json"
};
static const char local_manifest[] = {
#embed "../../../modules/packages/notifications/android/AndroidManifest.xml"
};

#define COORDINATOR TEXT("user-notification-center")
#define SHARED_CORE TEXT("exact-pkg-notifications")
#define REMINDER_PERMISSION TEXT("android.permission.POST_NOTIFICATIONS")

static struct type_ref string(uint32_t max) {
    return (struct type_ref){.kind = TYPE_REF_STRING, .string.max_bytes = {true, max}};
}

static struct slice_decl reminder_slice(struct slice name, struct slice doc, bool shared) {
    struct slice capability = slice_is(name, "push") ? TEXT("notifications.push") : TEXT("notifications.deliver");
    struct grant_spec grant = {.kind = GRANT_SPEC_CAPABILITY, .capability = {capability}};
    return (struct slice_decl){
        .name = name,
        .link_unit = format("exact_pkg_notifications_{}", name),
        .shared_rust_core = shared ? (struct slice_option){true, SHARED_CORE} : (struct slice_option){},
        .grants = LIST_OF(struct grant_spec_list, grant),
        .doc = doc,
    };
}

static struct operation_decl operation(const struct slice_decl *slice, struct slice name, struct slice doc) {
    return (struct operation_decl){
        .name = name,
        .slice = slice->name,
        .affinity = EXECUTION_AFFINITY_POOL,
        .result = {.kind = TYPE_REF_UNIT},
        .coordinators = TEXTS(COORDINATOR),
        .contention = CONTENTION_POLICY_QUEUE,
        .grants = slice->grants,
        .doc = doc,
    };
}

static void schedule(struct module_schema *schema) {
    struct slice_decl local = reminder_slice(TEXT("local"),
        TEXT("Local notifications, channels, triggers, and background actions."), true);
    PUSH(&local.contributions, ((struct bundle_contribution){
        .kind = BUNDLE_CONTRIBUTION_ANDROID_PERMISSION, .android_permission = {REMINDER_PERMISSION},
    }));
    PUSH(&local.contributions, ((struct bundle_contribution){
        .kind = BUNDLE_CONTRIBUTION_ANDROID_MANIFEST_FRAGMENT,
        .android_manifest_fragment = {TEXT("android/AndroidManifest.xml"), APK_SOURCE(local_manifest)},
    }));
    PUSH(&local.contributions, ((struct bundle_contribution){
        .kind = BUNDLE_CONTRIBUTION_COOPERATIVE_DELEGATE,
        .cooperative_delegate = {TEXT("UNUserNotificationCenterDelegate")},
    }));
    PUSH(&schema->slices, local);
    struct operation_decl op = operation(&local, SCHEDULE, TEXT("Schedule a local notification."));
    struct type_ref boolean = {.kind = TYPE_REF_BOOL};
    struct type_ref time = {.kind = TYPE_REF_FLOAT};
    PUSH(&op.args, APK_FIELD("id", string(128), false, "Notification identifier."));
    PUSH(&op.args, APK_FIELD("title", string(512), false, "Notification title."));
    PUSH(&op.args, APK_FIELD("body", string(4096), true, "Text below the title."));
    PUSH(&op.args, APK_FIELD("tapUrl", string(2048), true,
        "Local application path that a tap opens on Android and Linux."));
    PUSH(&op.args, APK_FIELD("channelId", string(128), true,
        "Android channel that app.json declares. Other hosts ignore it."));
    PUSH(&op.args, APK_FIELD("group", string(128), true,
        "Key of the bundle that Android shows this reminder in. Other hosts ignore it."));
    PUSH(&op.args, APK_FIELD("groupSummary", boolean, true, "Show this reminder for its whole group on Android."));
    PUSH(&op.args, APK_FIELD("requestPermission", boolean, true,
        "Ask for permission from a foreground user action on web, Apple and Android."));
    PUSH(&op.args, APK_FIELD("at", time, true, "Epoch milliseconds at which iOS and macOS show this reminder."));
    PUSH(&op.args, APK_FIELD("daily", string(16), true,
        "Local time, as in 08:30, at which iOS and macOS show this reminder every day."));
    op.errors = TEXTS(TEXT("InvalidTrigger"), TEXT("InvalidChannel"), TEXT("PermissionDenied"), TEXT("Unavailable"));
    PUSH(&schema->operations, op);
}

static void dismiss(struct module_schema *schema) {
    struct slice_decl slice = reminder_slice(TEXT("dismiss"), TEXT("Withdraw a local reminder that the app posted."), false);
    PUSH(&schema->slices, slice);
    struct operation_decl op = operation(&slice, CANCEL, TEXT("Withdraw a local reminder. An unknown id has no effect."));
    PUSH(&op.args, APK_FIELD("id", string(128), false, "Identifier passed to scheduleLocal."));
    op.errors = TEXTS(TEXT("PermissionDenied"), TEXT("Unavailable"));
    PUSH(&schema->operations, op);
}

void mobile_notifications_push(struct module_schema *schema) {
    struct slice_decl slice = reminder_slice(TEXT("push"), TEXT("Remote APNs/FCM/Web Push transport and silent wakes."), true);
    slice.required_config_keys = TEXTS(WEB_VAPID);
    PUSH(&slice.contributions, ((struct bundle_contribution){
        .kind = BUNDLE_CONTRIBUTION_ENTITLEMENT, .entitlement = {TEXT("aps-environment"), TEXT("development"), false},
    }));
    PUSH(&slice.contributions, ((struct bundle_contribution){
        .kind = BUNDLE_CONTRIBUTION_OS_EXTENSION,
        .os_extension = {TEXT("com.apple.usernotifications.service"), TEXT("NotificationServiceExtension")},
    }));
    PUSH(&slice.contributions, ((struct bundle_contribution){
        .kind = BUNDLE_CONTRIBUTION_COOPERATIVE_DELEGATE,
        .cooperative_delegate = {TEXT("UIApplicationDelegate.remoteNotifications")},
    }));
    PUSH(&slice.contributions, ((struct bundle_contribution){
        .kind = BUNDLE_CONTRIBUTION_ANDROID_PERMISSION, .android_permission = {REMINDER_PERMISSION},
    }));
    PUSH(&schema->slices, slice);
    struct modules_shape_decl result = {.name = TEXT("PushSubscription"), .doc = TEXT("Remote push registration result.")};
    PUSH(&result.fields, APK_FIELD("token", string(4096), false, "Push token or Web Push endpoint JSON."));
    PUSH(&result.fields, APK_FIELD("apnsEnvironment", apk_optional(string(16)), true,
        "Explicit APNs sandbox or production environment."));
    PUSH(&result.fields, APK_FIELD("provider", apk_optional(string(16)), true,
        "The service that takes the token: apns or fcm."));
    PUSH(&schema->shapes, result);
    struct resource_key key = {NOTIFICATIONS, TEXT("push-registration")};
    struct operation_decl subscribe = operation(&slice, SUBSCRIBE, TEXT("Register for APNs, FCM, or Web Push delivery."));
    subscribe.result = apk_named(result.name);
    subscribe.errors = TEXTS(TEXT("InvalidVapidKey"), TEXT("PermissionDenied"), TEXT("Unavailable"));
    PUSH(&subscribe.resources, key);
    PUSH(&schema->operations, subscribe);
    struct operation_decl unsubscribe = operation(&slice, UNSUBSCRIBE, TEXT("Unregister from remote push delivery."));
    unsubscribe.errors = TEXTS(TEXT("NotSubscribed"), TEXT("Unavailable"));
    PUSH(&unsubscribe.resources, key);
    PUSH(&schema->operations, unsubscribe);
}

bool apk_reminders(const struct plan *plan, struct slice id, struct module_schema *out, struct slice *error) {
    struct slice hash = apk_declaration_digest(mobile_notifications_declaration());
    struct slice_set selected = {};
    EACH (row, plan->modules) {
        if (!slice_equal(plan_str(plan, row->package), id))
            continue;
        struct slice name = plan_str(plan, row->declared);
        struct slice slice;
        if (slice_equal(name, SCHEDULE))
            slice = TEXT("local");
        else if (slice_equal(name, CANCEL))
            slice = TEXT("dismiss");
        else if (slice_equal(name, SUBSCRIBE) || slice_equal(name, UNSUBSCRIBE))
            slice = TEXT("push");
        else {
            *error = format("{} has no provider for {}", id, name);
            return false;
        }
        if (!row->send || row->live || !slice_equal(plan_str(plan, row->request), format("schema:{}:{}", slice, hash))) {
            *error = format("Recompile {} with the installed {} schema", id, slice);
            return false;
        }
        slice_set_add(&selected, slice);
    }
    if (!selected.count) {
        *error = format("No linked operations in {}", id);
        return false;
    }
    struct provider_decl provider = apk_provider(TEXT("default"), TEXT("NotificationManagerFcm"), RECEIPT_CLASS_UNATTENDED);
    struct target_support *target = &provider.targets.at[0];
    target->refusal_reason = (struct slice_option){true, TEXT(
        "Remove pushEvents(), setAppBadge() and clearAppBadge() on Android. Android has no call that sets the number "
        "on an icon: a launcher counts the notifications.")};
    PUSH(&target->predicates, ((struct support_predicate){
        SLICE_PREDICATE, TEXTS(TEXT("local"), TEXT("dismiss"), TEXT("push")),
    }));
    mobile_notifications_schema(out, provider, slice_set_has(selected, TEXT("local")),
                                slice_set_has(selected, TEXT("dismiss")));
    if (slice_set_has(selected, TEXT("push")))
        mobile_notifications_push(out);
    return true;
}

struct slice mobile_notifications_declaration(void) {
    return APK_SOURCE(declaration);
}

void mobile_notifications_schema(struct module_schema *out, struct provider_decl provider,
                                 bool local, bool cancel) {
    struct module_schema schema = {
        .package_id = NOTIFICATIONS,
        .kind = MODULES_MODULE_KIND_FIRST_PARTY,
        .version = TEXT("0.1.0"),
        .doc = TEXT("Unified local notifications and optional remote push (@exact/notifications/push)."),
    };
    PUSH(&schema.coordinators, ((struct coordinator_decl){COORDINATOR, COORDINATOR_POLICY_SHARE}));
    PUSH(&schema.providers, provider);
    if (local)
        schedule(&schema);
    if (cancel)
        dismiss(&schema);
    *out = schema;
}
