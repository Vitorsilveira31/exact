// apple/keychain/src/security.rs
#include "../base/flags.h"

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_SECRETS
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#include "kept-keychain.h"

static_assert(KEPT_NOT_FOUND == errSecItemNotFound);
static_assert(KEPT_DUPLICATE == errSecDuplicateItem);
static_assert(KEPT_LOCKED == errSecInteractionNotAllowed);
static_assert(KEPT_MISSING_ENTITLEMENT == errSecMissingEntitlement);

struct slice_option kept_secrets_bundle_identifier(void) {
    CFBundleRef bundle = CFBundleGetMainBundle();
    CFStringRef identifier = bundle ? CFBundleGetIdentifier(bundle) : nullptr;
    if (!identifier)
        return (struct slice_option){};
    CFIndex count = CFStringGetLength(identifier);
    CFIndex capacity = CFStringGetMaximumSizeForEncoding(count, kCFStringEncodingUTF8);
    if (capacity < 0 || capacity > UINT32_MAX)
        return (struct slice_option){};
    UInt8 *bytes = allocate((size_t)capacity + 1);
    CFIndex used = 0;
    if (CFStringGetBytes(identifier, CFRangeMake(0, count), kCFStringEncodingUTF8, 0, false,
                         bytes, capacity, &used) != count)
        return (struct slice_option){};
    return (struct slice_option){true, {(const char *)bytes, (uint32_t)used}};
}

static CFStringRef string(struct slice text) {
    return CFStringCreateWithBytes(nullptr, (const UInt8 *)text.at, text.length, kCFStringEncodingUTF8,
                                   false);
}

static CFMutableDictionaryRef dictionary(void) {
    return CFDictionaryCreateMutable(nullptr, 0, &kCFTypeDictionaryKeyCallBacks,
                                     &kCFTypeDictionaryValueCallBacks);
}

static CFMutableDictionaryRef query(struct kept_item item) {
    CFStringRef service = string(item.service);
    CFStringRef account = string(item.account);
    CFMutableDictionaryRef result = dictionary();
    if (result && service && account) {
        CFDictionarySetValue(result, kSecClass, kSecClassGenericPassword);
        CFDictionarySetValue(result, kSecAttrService, service);
        CFDictionarySetValue(result, kSecAttrAccount, account);
        CFDictionarySetValue(result, kSecUseDataProtectionKeychain, kCFBooleanTrue);
    } else if (result) {
        CFRelease(result);
        result = nullptr;
    }
    if (service)
        CFRelease(service);
    if (account)
        CFRelease(account);
    return result;
}

// An update also sets the protection class in case an earlier item could migrate.
static bool set_value(CFMutableDictionaryRef attributes, struct slice value) {
    CFDataRef data = CFDataCreate(nullptr, (const UInt8 *)value.at, value.length);
    if (!data)
        return false;
    CFDictionarySetValue(attributes, kSecValueData, data);
    CFDictionarySetValue(attributes, kSecAttrAccessible, kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly);
    CFRelease(data);
    return true;
}

static int32_t copy_item(void *context, struct kept_item item, struct slice *out) {
    (void)context;
    CFMutableDictionaryRef request = query(item);
    if (!request)
        return errSecAllocate;
    CFDictionarySetValue(request, kSecReturnData, kCFBooleanTrue);
    CFDictionarySetValue(request, kSecMatchLimit, kSecMatchLimitOne);
    CFTypeRef found = nullptr;
    OSStatus status = SecItemCopyMatching(request, &found);
    CFRelease(request);
    if (status == errSecSuccess) {
        if (!found || CFGetTypeID(found) != CFDataGetTypeID() || CFDataGetLength(found) > UINT32_MAX) {
            status = errSecDecode;
        } else {
            uint32_t length = (uint32_t)CFDataGetLength(found);
            const char *bytes = (const char *)CFDataGetBytePtr(found);
            *out = length ? slice_copy((struct slice){bytes, length}) : TEXT("");
        }
    }
    if (found)
        CFRelease(found);
    return status;
}

static int32_t add_item(void *context, struct kept_item item, struct slice value) {
    (void)context;
    CFMutableDictionaryRef request = query(item);
    if (!request)
        return errSecAllocate;
    OSStatus status = set_value(request, value) ? SecItemAdd(request, nullptr) : errSecAllocate;
    CFRelease(request);
    return status;
}

static int32_t update_item(void *context, struct kept_item item, struct slice value) {
    (void)context;
    CFMutableDictionaryRef request = query(item);
    if (!request)
        return errSecAllocate;
    CFMutableDictionaryRef change = dictionary();
    OSStatus status = errSecAllocate;
    if (change) {
        if (set_value(change, value))
            status = SecItemUpdate(request, change);
        CFRelease(change);
    }
    CFRelease(request);
    return status;
}

static int32_t remove_item(void *context, struct kept_item item) {
    (void)context;
    CFMutableDictionaryRef request = query(item);
    if (!request)
        return errSecAllocate;
    OSStatus status = SecItemDelete(request);
    CFRelease(request);
    return status;
}

struct kept_ops kept_security(void) {
    return (struct kept_ops){nullptr, copy_item, add_item, update_item, remove_item};
}
#endif
