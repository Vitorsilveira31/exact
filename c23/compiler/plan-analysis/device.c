// plan/analysis/src/device.rs
#include "plan-analysis.h"

#define ICLOUD_SERVICES TEXT("com.apple.developer.icloud-services")
const struct device_device DEVICE_ROW = {.name = TEXT(""),
                                         .ios = {},
                                         .ios_optional = {},
                                         .macos_optional = {},
                                         .ios_flags = {},
                                         .android = {},
                                         .android_writes = {},
                                         .macos = {},
                                         .hardened = {},
                                         .macos_profile = {},
                                         .web = {},
                                         .policy = {},
                                         .ios_entitlements = {},
                                         .ios_entitlement_values = {},
                                         .companion = {},
                                         .tvos = true,
                                         .keeps_no_answers = false,
                                         .narrows = {},
                                         .conflicts = {},
                                         .purpose = true,
                                         .ios_modes = {},
                                         .ios_tasks = {},
                                         .needs = {},
                                         .android_services = {},
                                         .android_features = {}};
static const struct slice ICLOUD_GRANTS_1[] = {TEXT("device.cloudkit"), TEXT("device.icloud-documents")};
const struct slice_list ICLOUD_GRANTS = {(void *)ICLOUD_GRANTS_1, 2, 0};

// device.rs:134-664
static const struct slice DEVICE_BLUETOOTH_IOS[] = {TEXT("NSBluetoothAlwaysUsageDescription")};
static const struct slice DEVICE_BLUETOOTH_ANDROID[] = {TEXT("android.permission.BLUETOOTH_CONNECT"),
                                                        TEXT("android.permission.BLUETOOTH_SCAN")};
static const struct slice DEVICE_BLUETOOTH_MACOS[] = {TEXT("NSBluetoothAlwaysUsageDescription")};
static const struct slice DEVICE_BLUETOOTH_ANDROID_FEATURES[] = {TEXT("bluetooth_le")};
static const struct slice DEVICE_BLUETOOTH_BACKGROUND_IOS_MODES[] = {TEXT("bluetooth-central")};
static const struct slice DEVICE_MICROPHONE_IOS[] = {TEXT("NSMicrophoneUsageDescription")};
static const struct slice DEVICE_MICROPHONE_ANDROID[] = {TEXT("android.permission.RECORD_AUDIO")};
static const struct slice DEVICE_MICROPHONE_MACOS[] = {TEXT("NSMicrophoneUsageDescription")};
static const struct slice DEVICE_MICROPHONE_BACKGROUND_IOS_FLAGS[] = {TEXT("ExactCapturesInBackground")};
static const struct slice DEVICE_MICROPHONE_BACKGROUND_ANDROID[] = {
    TEXT("android.permission.FOREGROUND_SERVICE"), TEXT("android.permission.FOREGROUND_SERVICE_MICROPHONE")};
static const struct slice DEVICE_MICROPHONE_BACKGROUND_IOS_MODES[] = {TEXT("audio")};
static const struct slice DEVICE_MICROPHONE_BACKGROUND_ANDROID_SERVICES[] = {TEXT("capture:microphone")};
static const struct slice DEVICE_CALLS_ANDROID[] = {TEXT("android.permission.MANAGE_OWN_CALLS"),
                                                    TEXT("android.permission.FOREGROUND_SERVICE"),
                                                    TEXT("android.permission.FOREGROUND_SERVICE_PHONE_CALL"),
                                                    TEXT("android.permission.FOREGROUND_SERVICE_MICROPHONE"),
                                                    TEXT("android.permission.USE_FULL_SCREEN_INTENT")};
static const struct slice DEVICE_CALLS_IOS_MODES[] = {TEXT("audio"), TEXT("voip")};
static const struct slice DEVICE_CALLS_ANDROID_SERVICES[] = {TEXT("call:phoneCall"), TEXT("call:microphone")};
static const struct slice DEVICE_CAMERA_IOS[] = {TEXT("NSCameraUsageDescription")};
static const struct slice DEVICE_CAMERA_MACOS[] = {TEXT("NSCameraUsageDescription")};
static const struct slice DEVICE_GEOLOCATION_IOS[] = {TEXT("NSLocationWhenInUseUsageDescription")};
static const struct slice DEVICE_GEOLOCATION_MACOS_OPTIONAL[] = {TEXT("NSLocationUsageDescription"),
                                                                 TEXT("NSLocationWhenInUseUsageDescription")};
static const struct slice DEVICE_GEOLOCATION_ANDROID[] = {TEXT("android.permission.ACCESS_FINE_LOCATION"),
                                                          TEXT("android.permission.ACCESS_COARSE_LOCATION")};
static const struct slice DEVICE_GEOLOCATION_APPROXIMATE_IOS[] = {
    TEXT("NSLocationWhenInUseUsageDescription")};
static const struct slice DEVICE_GEOLOCATION_APPROXIMATE_MACOS_OPTIONAL[] = {
    TEXT("NSLocationUsageDescription"), TEXT("NSLocationWhenInUseUsageDescription")};
static const struct slice DEVICE_GEOLOCATION_APPROXIMATE_IOS_FLAGS[] = {
    TEXT("NSLocationDefaultAccuracyReduced")};
static const struct slice DEVICE_GEOLOCATION_APPROXIMATE_ANDROID[] = {
    TEXT("android.permission.ACCESS_COARSE_LOCATION")};
static const struct slice DEVICE_GEOLOCATION_BACKGROUND_IOS[] = {
    TEXT("NSLocationAlwaysAndWhenInUseUsageDescription")};
static const struct slice DEVICE_GEOLOCATION_BACKGROUND_MACOS_OPTIONAL[] = {
    TEXT("NSLocationUsageDescription"), TEXT("NSLocationWhenInUseUsageDescription")};
static const struct slice DEVICE_GEOLOCATION_BACKGROUND_ANDROID[] = {
    TEXT("android.permission.ACCESS_BACKGROUND_LOCATION"), TEXT("android.permission.RECEIVE_BOOT_COMPLETED")};
static const struct slice DEVICE_NOTIFICATIONS_ANDROID[] = {
    TEXT("android.permission.POST_NOTIFICATIONS"), TEXT("android.permission.RECEIVE_BOOT_COMPLETED")};
static const struct slice DEVICE_PUSH_MACOS_PROFILE[] = {TEXT("com.apple.developer.aps-environment")};
static const struct slice DEVICE_PUSH_IOS_ENTITLEMENTS[] = {TEXT("aps-environment")};
static const struct slice DEVICE_SPEECH_RECOGNITION_IOS[] = {TEXT("NSSpeechRecognitionUsageDescription")};
static const struct slice DEVICE_SPEECH_RECOGNITION_MACOS[] = {TEXT("NSSpeechRecognitionUsageDescription")};
static const struct slice DEVICE_PHOTOS_ADD_IOS[] = {TEXT("NSPhotoLibraryAddUsageDescription")};
static const struct slice DEVICE_PHOTOS_ADD_MACOS_OPTIONAL[] = {TEXT("NSPhotoLibraryAddUsageDescription"),
                                                                TEXT("NSPhotoLibraryUsageDescription")};
static const struct slice DEVICE_PHOTOS_IOS[] = {TEXT("NSPhotoLibraryUsageDescription")};
static const struct slice DEVICE_PHOTOS_IOS_FLAGS[] = {
    TEXT("PHPhotoLibraryPreventAutomaticLimitedAccessAlert")};
static const struct slice DEVICE_PHOTOS_ANDROID[] = {
    TEXT("android.permission.READ_EXTERNAL_STORAGE maxSdkVersion=32"),
    TEXT("android.permission.READ_MEDIA_IMAGES"), TEXT("android.permission.READ_MEDIA_VISUAL_USER_SELECTED"),
    TEXT("android.permission.ACCESS_MEDIA_LOCATION")};
static const struct slice DEVICE_PHOTOS_MACOS[] = {TEXT("NSPhotoLibraryUsageDescription")};
static const struct slice DEVICE_HEALTH_READ_IOS[] = {TEXT("NSHealthShareUsageDescription")};
static const struct slice DEVICE_HEALTH_READ_MACOS_OPTIONAL[] = {TEXT("NSHealthShareUsageDescription")};
static const struct slice DEVICE_HEALTH_READ_IOS_ENTITLEMENTS[] = {TEXT("com.apple.developer.healthkit")};
static const struct slice DEVICE_HEALTH_WRITE_IOS[] = {TEXT("NSHealthUpdateUsageDescription")};
static const struct slice DEVICE_HEALTH_WRITE_MACOS_OPTIONAL[] = {TEXT("NSHealthUpdateUsageDescription")};
static const struct slice DEVICE_HEALTH_WRITE_IOS_ENTITLEMENTS[] = {TEXT("com.apple.developer.healthkit")};
static const struct slice DEVICE_HEALTH_BACKGROUND_IOS_ENTITLEMENTS[] = {
    TEXT("com.apple.developer.healthkit.background-delivery")};
static const struct slice DEVICE_CONTACTS_IOS[] = {TEXT("NSContactsUsageDescription")};
static const struct slice DEVICE_CONTACTS_ANDROID[] = {TEXT("android.permission.READ_CONTACTS")};
static const struct slice DEVICE_CONTACTS_MACOS[] = {TEXT("NSContactsUsageDescription")};
static const struct slice DEVICE_CALENDAR_IOS[] = {TEXT("NSCalendarsFullAccessUsageDescription")};
static const struct slice DEVICE_CALENDAR_ANDROID[] = {TEXT("android.permission.READ_CALENDAR")};
static const struct slice DEVICE_CALENDAR_ANDROID_WRITES[] = {TEXT("android.permission.WRITE_CALENDAR")};
static const struct slice DEVICE_CALENDAR_MACOS[] = {TEXT("NSCalendarsFullAccessUsageDescription")};
static const struct slice DEVICE_CALENDAR_WRITE_ONLY_IOS[] = {
    TEXT("NSCalendarsWriteOnlyAccessUsageDescription")};
static const struct slice DEVICE_CALENDAR_WRITE_ONLY_ANDROID[] = {TEXT("android.permission.READ_CALENDAR"),
                                                                  TEXT("android.permission.WRITE_CALENDAR")};
static const struct slice DEVICE_CALENDAR_WRITE_ONLY_MACOS[] = {
    TEXT("NSCalendarsWriteOnlyAccessUsageDescription")};
static const struct slice DEVICE_LOCAL_NETWORK_IOS[] = {TEXT("NSLocalNetworkUsageDescription")};
static const struct slice DEVICE_LOCAL_NETWORK_MACOS[] = {TEXT("NSLocalNetworkUsageDescription")};
static const struct slice DEVICE_LOCAL_AUTH_IOS[] = {TEXT("NSFaceIDUsageDescription")};
static const struct slice DEVICE_LOCAL_AUTH_ANDROID[] = {TEXT("android.permission.USE_BIOMETRIC")};
static const struct slice DEVICE_MOTION_IOS_OPTIONAL[] = {TEXT("NSMotionUsageDescription")};
static const struct slice DEVICE_MOTION_MACOS_OPTIONAL[] = {TEXT("NSMotionUsageDescription")};
static const struct slice DEVICE_MOTION_POLICY[] = {TEXT("gyroscope"), TEXT("magnetometer")};
static const struct slice DEVICE_BACKGROUND_SYNC_IOS_MODES[] = {TEXT("fetch"), TEXT("processing")};
static const struct slice DEVICE_BACKGROUND_SYNC_IOS_TASKS[] = {TEXT("refresh"), TEXT("processing.network"),
                                                                TEXT("processing.network-power")};
static const struct slice DEVICE_PERIODIC_BACKGROUND_SYNC_IOS_MODES[] = {TEXT("fetch")};
static const struct slice DEVICE_PERIODIC_BACKGROUND_SYNC_IOS_TASKS[] = {TEXT("refresh")};
static const struct slice DEVICE_ATTESTATION_MACOS_PROFILE[] = {
    TEXT("com.apple.developer.devicecheck.appattest-environment")};
static const struct slice DEVICE_ATTESTATION_IOS_ENTITLEMENTS[] = {
    TEXT("com.apple.developer.devicecheck.appattest-environment")};
static const struct slice DEVICE_AGE_RANGE_MACOS_PROFILE[] = {TEXT("com.apple.developer.declared-age-range")};
static const struct slice DEVICE_AGE_RANGE_IOS_ENTITLEMENTS[] = {
    TEXT("com.apple.developer.declared-age-range")};
static const struct slice DEVICE_SHAREPLAY_MACOS_PROFILE[] = {TEXT("com.apple.developer.group-session")};
static const struct slice DEVICE_SHAREPLAY_IOS_ENTITLEMENTS[] = {TEXT("com.apple.developer.group-session")};
static const struct slice DEVICE_CLOUDKIT_IOS_ENTITLEMENTS[] = {ICLOUD_CONTAINERS, ICLOUD_ENVIRONMENT,
                                                                ICLOUD_SERVICES};
static const struct slice DEVICE_CLOUDKIT_ENTITLEMENT_VALUES_0[] = {TEXT("CloudKit")};
static const struct slice_slice_list_pair DEVICE_CLOUDKIT_ENTITLEMENT_VALUES[] = {
    {ICLOUD_SERVICES, {(void *)DEVICE_CLOUDKIT_ENTITLEMENT_VALUES_0, 1, 0}}};
static const struct slice DEVICE_ICLOUD_DOCUMENTS_IOS_ENTITLEMENTS[] = {ICLOUD_CONTAINERS, ICLOUD_ENVIRONMENT,
                                                                        ICLOUD_SERVICES, UBIQUITY_CONTAINERS};
static const struct slice DEVICE_ICLOUD_DOCUMENTS_ENTITLEMENT_VALUES_0[] = {TEXT("CloudDocuments")};
static const struct slice_slice_list_pair DEVICE_ICLOUD_DOCUMENTS_ENTITLEMENT_VALUES[] = {
    {ICLOUD_SERVICES, {(void *)DEVICE_ICLOUD_DOCUMENTS_ENTITLEMENT_VALUES_0, 1, 0}}};
static const struct slice DEVICE_LIVE_ACTIVITIES_IOS_FLAGS[] = {TEXT("NSSupportsLiveActivities")};
static const struct slice DEVICE_TRACKING_IOS[] = {TEXT("NSUserTrackingUsageDescription")};
static const struct slice DEVICE_TRACKING_IOS_OPTIONAL[] = {TEXT("NSUserTrackingMarkdownUsageDescription")};
static const struct slice DEVICE_ALARMS_IOS[] = {TEXT("NSAlarmKitUsageDescription")};
static const struct slice DEVICE_ALARMS_ANDROID[] = {
    TEXT("android.permission.SCHEDULE_EXACT_ALARM"),
    TEXT("android.permission.POST_NOTIFICATIONS"),
    TEXT("android.permission.RECEIVE_BOOT_COMPLETED"),
    TEXT("android.permission.WAKE_LOCK"),
    TEXT("android.permission.FOREGROUND_SERVICE"),
    TEXT("android.permission.FOREGROUND_SERVICE_SYSTEM_EXEMPTED")};
static const struct slice DEVICE_NFC_IOS[] = {TEXT("NFCReaderUsageDescription")};
static const struct slice DEVICE_NFC_ANDROID[] = {TEXT("android.permission.NFC")};
static const struct slice DEVICE_NFC_IOS_ENTITLEMENTS[] = {
    TEXT("com.apple.developer.nfc.readersession.formats")};
static const struct slice DEVICE_NFC_ENTITLEMENT_VALUES_0[] = {TEXT("TAG")};
static const struct slice_slice_list_pair DEVICE_NFC_ENTITLEMENT_VALUES[] = {
    {TEXT("com.apple.developer.nfc.readersession.formats"), {(void *)DEVICE_NFC_ENTITLEMENT_VALUES_0, 1, 0}}};
static const struct slice DEVICE_SERIAL_ANDROID_FEATURES[] = {TEXT("usb.host")};
static const struct slice DEVICE_USB_ANDROID_FEATURES[] = {TEXT("usb.host")};
static const struct device_device DEVICE_DEVICES_1[] = {
    {.name = TEXT("bluetooth"),
     .ios = {(void *)DEVICE_BLUETOOTH_IOS, 1, 0},
     .android = {(void *)DEVICE_BLUETOOTH_ANDROID, 2, 0},
     .macos = {(void *)DEVICE_BLUETOOTH_MACOS, 1, 0},
     .android_features = {(void *)DEVICE_BLUETOOTH_ANDROID_FEATURES, 1, 0},
     .hardened = {true, TEXT("com.apple.security.device.bluetooth")},
     .tvos = true,
     .purpose = true},
    {.name = TEXT("bluetooth-background"),
     .ios_modes = {(void *)DEVICE_BLUETOOTH_BACKGROUND_IOS_MODES, 1, 0},
     .needs = {true, TEXT("bluetooth")},
     .tvos = false,
     .purpose = false},
    {.name = TEXT("microphone"),
     .ios = {(void *)DEVICE_MICROPHONE_IOS, 1, 0},
     .android = {(void *)DEVICE_MICROPHONE_ANDROID, 1, 0},
     .macos = {(void *)DEVICE_MICROPHONE_MACOS, 1, 0},
     .hardened = {true, TEXT("com.apple.security.device.audio-input")},
     .web = {true, TEXT("microphone")},
     .tvos = true,
     .purpose = true},
    {.name = TEXT("microphone-background"),
     .ios_flags = {(void *)DEVICE_MICROPHONE_BACKGROUND_IOS_FLAGS, 1, 0},
     .android = {(void *)DEVICE_MICROPHONE_BACKGROUND_ANDROID, 2, 0},
     .ios_modes = {(void *)DEVICE_MICROPHONE_BACKGROUND_IOS_MODES, 1, 0},
     .android_services = {(void *)DEVICE_MICROPHONE_BACKGROUND_ANDROID_SERVICES, 1, 0},
     .needs = {true, TEXT("microphone")},
     .tvos = false,
     .purpose = true},
    {.name = TEXT("calls"),
     .android = {(void *)DEVICE_CALLS_ANDROID, 5, 0},
     .ios_modes = {(void *)DEVICE_CALLS_IOS_MODES, 2, 0},
     .android_services = {(void *)DEVICE_CALLS_ANDROID_SERVICES, 2, 0},
     .needs = {true, TEXT("microphone")},
     .tvos = false,
     .purpose = true},
    {.name = TEXT("camera"),
     .ios = {(void *)DEVICE_CAMERA_IOS, 1, 0},
     .macos = {(void *)DEVICE_CAMERA_MACOS, 1, 0},
     .hardened = {true, TEXT("com.apple.security.device.camera")},
     .web = {true, TEXT("camera")},
     .tvos = true,
     .purpose = true},
    {.name = TEXT("geolocation"),
     .ios = {(void *)DEVICE_GEOLOCATION_IOS, 1, 0},
     .macos_optional = {(void *)DEVICE_GEOLOCATION_MACOS_OPTIONAL, 2, 0},
     .android = {(void *)DEVICE_GEOLOCATION_ANDROID, 2, 0},
     .hardened = {true, TEXT("com.apple.security.personal-information.location")},
     .web = {true, TEXT("geolocation")},
     .tvos = true,
     .purpose = true},
    {.name = TEXT("geolocation-approximate"),
     .ios = {(void *)DEVICE_GEOLOCATION_APPROXIMATE_IOS, 1, 0},
     .macos_optional = {(void *)DEVICE_GEOLOCATION_APPROXIMATE_MACOS_OPTIONAL, 2, 0},
     .ios_flags = {(void *)DEVICE_GEOLOCATION_APPROXIMATE_IOS_FLAGS, 1, 0},
     .android = {(void *)DEVICE_GEOLOCATION_APPROXIMATE_ANDROID, 1, 0},
     .hardened = {true, TEXT("com.apple.security.personal-information.location")},
     .web = {true, TEXT("geolocation")},
     .narrows = {true, TEXT("geolocation")},
     .tvos = true,
     .purpose = true},
    {.name = TEXT("geolocation-background"),
     .ios = {(void *)DEVICE_GEOLOCATION_BACKGROUND_IOS, 1, 0},
     .macos_optional = {(void *)DEVICE_GEOLOCATION_BACKGROUND_MACOS_OPTIONAL, 2, 0},
     .android = {(void *)DEVICE_GEOLOCATION_BACKGROUND_ANDROID, 2, 0},
     .hardened = {true, TEXT("com.apple.security.personal-information.location")},
     .conflicts = {true, TEXT("geolocation-approximate")},
     .needs = {true, TEXT("geolocation")},
     .tvos = false,
     .purpose = true},
    {.name = TEXT("notifications"),
     .android = {(void *)DEVICE_NOTIFICATIONS_ANDROID, 2, 0},
     .tvos = true,
     .purpose = true},
    {.name = TEXT("push"),
     .macos_profile = {(void *)DEVICE_PUSH_MACOS_PROFILE, 1, 0},
     .ios_entitlements = {(void *)DEVICE_PUSH_IOS_ENTITLEMENTS, 1, 0},
     .needs = {true, TEXT("notifications")},
     .tvos = false,
     .purpose = false},
    {.name = TEXT("speech-recognition"),
     .ios = {(void *)DEVICE_SPEECH_RECOGNITION_IOS, 1, 0},
     .macos = {(void *)DEVICE_SPEECH_RECOGNITION_MACOS, 1, 0},
     .tvos = true,
     .purpose = true},
    {.name = TEXT("photos-add"),
     .ios = {(void *)DEVICE_PHOTOS_ADD_IOS, 1, 0},
     .macos_optional = {(void *)DEVICE_PHOTOS_ADD_MACOS_OPTIONAL, 2, 0},
     .hardened = {true, TEXT("com.apple.security.personal-information.photos-library")},
     .tvos = true,
     .purpose = true},
    {.name = TEXT("photos"),
     .ios = {(void *)DEVICE_PHOTOS_IOS, 1, 0},
     .ios_flags = {(void *)DEVICE_PHOTOS_IOS_FLAGS, 1, 0},
     .android = {(void *)DEVICE_PHOTOS_ANDROID, 4, 0},
     .macos = {(void *)DEVICE_PHOTOS_MACOS, 1, 0},
     .hardened = {true, TEXT("com.apple.security.personal-information.photos-library")},
     .tvos = true,
     .keeps_no_answers = true,
     .purpose = true},
    {.name = TEXT("health-read"),
     .ios = {(void *)DEVICE_HEALTH_READ_IOS, 1, 0},
     .macos_optional = {(void *)DEVICE_HEALTH_READ_MACOS_OPTIONAL, 1, 0},
     .ios_entitlements = {(void *)DEVICE_HEALTH_READ_IOS_ENTITLEMENTS, 1, 0},
     .companion = {true, TEXT("NSHealthUpdateUsageDescription")},
     .tvos = false,
     .keeps_no_answers = true,
     .purpose = true},
    {.name = TEXT("health-write"),
     .ios = {(void *)DEVICE_HEALTH_WRITE_IOS, 1, 0},
     .macos_optional = {(void *)DEVICE_HEALTH_WRITE_MACOS_OPTIONAL, 1, 0},
     .ios_entitlements = {(void *)DEVICE_HEALTH_WRITE_IOS_ENTITLEMENTS, 1, 0},
     .companion = {true, TEXT("NSHealthShareUsageDescription")},
     .tvos = false,
     .keeps_no_answers = true,
     .purpose = true},
    {.name = TEXT("health-background"),
     .ios_entitlements = {(void *)DEVICE_HEALTH_BACKGROUND_IOS_ENTITLEMENTS, 1, 0},
     .needs = {true, TEXT("health-read")},
     .tvos = false,
     .purpose = false},
    {.name = TEXT("contacts"),
     .ios = {(void *)DEVICE_CONTACTS_IOS, 1, 0},
     .android = {(void *)DEVICE_CONTACTS_ANDROID, 1, 0},
     .macos = {(void *)DEVICE_CONTACTS_MACOS, 1, 0},
     .hardened = {true, TEXT("com.apple.security.personal-information.addressbook")},
     .tvos = false,
     .keeps_no_answers = true,
     .purpose = true},
    {.name = TEXT("calendar"),
     .ios = {(void *)DEVICE_CALENDAR_IOS, 1, 0},
     .android = {(void *)DEVICE_CALENDAR_ANDROID, 1, 0},
     .android_writes = {(void *)DEVICE_CALENDAR_ANDROID_WRITES, 1, 0},
     .macos = {(void *)DEVICE_CALENDAR_MACOS, 1, 0},
     .hardened = {true, TEXT("com.apple.security.personal-information.calendars")},
     .tvos = false,
     .keeps_no_answers = true,
     .purpose = true},
    {.name = TEXT("calendar-write-only"),
     .ios = {(void *)DEVICE_CALENDAR_WRITE_ONLY_IOS, 1, 0},
     .android = {(void *)DEVICE_CALENDAR_WRITE_ONLY_ANDROID, 2, 0},
     .macos = {(void *)DEVICE_CALENDAR_WRITE_ONLY_MACOS, 1, 0},
     .hardened = {true, TEXT("com.apple.security.personal-information.calendars")},
     .tvos = false,
     .keeps_no_answers = true,
     .purpose = true},
    {.name = TEXT("local-network"),
     .ios = {(void *)DEVICE_LOCAL_NETWORK_IOS, 1, 0},
     .macos = {(void *)DEVICE_LOCAL_NETWORK_MACOS, 1, 0},
     .tvos = true,
     .purpose = true},
    {.name = TEXT("local-auth"),
     .ios = {(void *)DEVICE_LOCAL_AUTH_IOS, 1, 0},
     .android = {(void *)DEVICE_LOCAL_AUTH_ANDROID, 1, 0},
     .tvos = false,
     .purpose = true},
    {.name = TEXT("midi"), .web = {true, TEXT("midi")}, .tvos = false, .purpose = true},
    {.name = TEXT("motion"),
     .ios_optional = {(void *)DEVICE_MOTION_IOS_OPTIONAL, 1, 0},
     .macos_optional = {(void *)DEVICE_MOTION_MACOS_OPTIONAL, 1, 0},
     .policy = {(void *)DEVICE_MOTION_POLICY, 2, 0},
     .web = {true, TEXT("accelerometer")},
     .tvos = false,
     .purpose = true},
    {.name = TEXT("background-sync"),
     .ios_modes = {(void *)DEVICE_BACKGROUND_SYNC_IOS_MODES, 2, 0},
     .ios_tasks = {(void *)DEVICE_BACKGROUND_SYNC_IOS_TASKS, 3, 0},
     .tvos = true,
     .purpose = false},
    {.name = TEXT("periodic-background-sync"),
     .ios_modes = {(void *)DEVICE_PERIODIC_BACKGROUND_SYNC_IOS_MODES, 1, 0},
     .ios_tasks = {(void *)DEVICE_PERIODIC_BACKGROUND_SYNC_IOS_TASKS, 1, 0},
     .tvos = true,
     .purpose = false},
    {.name = TEXT("background-fetch"), .tvos = true, .purpose = false},
    {.name = TEXT("login-item"), .tvos = false, .purpose = false},
    {.name = TEXT("global-shortcuts"), .tvos = false, .purpose = false},
    {.name = TEXT("attestation"),
     .macos_profile = {(void *)DEVICE_ATTESTATION_MACOS_PROFILE, 1, 0},
     .ios_entitlements = {(void *)DEVICE_ATTESTATION_IOS_ENTITLEMENTS, 1, 0},
     .tvos = true,
     .purpose = false},
    {.name = TEXT("age-range"),
     .macos_profile = {(void *)DEVICE_AGE_RANGE_MACOS_PROFILE, 1, 0},
     .ios_entitlements = {(void *)DEVICE_AGE_RANGE_IOS_ENTITLEMENTS, 1, 0},
     .tvos = false,
     .purpose = false},
    {.name = TEXT("shareplay"),
     .macos_profile = {(void *)DEVICE_SHAREPLAY_MACOS_PROFILE, 1, 0},
     .ios_entitlements = {(void *)DEVICE_SHAREPLAY_IOS_ENTITLEMENTS, 1, 0},
     .tvos = false,
     .purpose = false},
    {.name = TEXT("cloudkit"),
     .ios_entitlements = {(void *)DEVICE_CLOUDKIT_IOS_ENTITLEMENTS, 3, 0},
     .ios_entitlement_values = {(void *)DEVICE_CLOUDKIT_ENTITLEMENT_VALUES, 1, 0},
     .tvos = false,
     .purpose = false},
    {.name = TEXT("icloud-documents"),
     .ios_entitlements = {(void *)DEVICE_ICLOUD_DOCUMENTS_IOS_ENTITLEMENTS, 4, 0},
     .ios_entitlement_values = {(void *)DEVICE_ICLOUD_DOCUMENTS_ENTITLEMENT_VALUES, 1, 0},
     .tvos = false,
     .purpose = false},
    {.name = TEXT("live-activities"),
     .ios_flags = {(void *)DEVICE_LIVE_ACTIVITIES_IOS_FLAGS, 1, 0},
     .tvos = false,
     .purpose = false},
    {.name = TEXT("tracking"),
     .ios = {(void *)DEVICE_TRACKING_IOS, 1, 0},
     .ios_optional = {(void *)DEVICE_TRACKING_IOS_OPTIONAL, 1, 0},
     .tvos = true,
     .purpose = true},
    {.name = TEXT("alarms"),
     .ios = {(void *)DEVICE_ALARMS_IOS, 1, 0},
     .android = {(void *)DEVICE_ALARMS_ANDROID, 6, 0},
     .tvos = false,
     .purpose = true},
    {.name = TEXT("nfc"),
     .ios = {(void *)DEVICE_NFC_IOS, 1, 0},
     .android = {(void *)DEVICE_NFC_ANDROID, 1, 0},
     .ios_entitlements = {(void *)DEVICE_NFC_IOS_ENTITLEMENTS, 1, 0},
     .ios_entitlement_values = {(void *)DEVICE_NFC_ENTITLEMENT_VALUES, 1, 0},
     .tvos = false,
     .purpose = true},
    {.name = TEXT("serial"),
     .android_features = {(void *)DEVICE_SERIAL_ANDROID_FEATURES, 1, 0},
     .web = {true, TEXT("serial")},
     .tvos = false,
     .purpose = false},
    {.name = TEXT("hid"), .web = {true, TEXT("hid")}, .tvos = false, .purpose = false},
    {.name = TEXT("usb"),
     .android_features = {(void *)DEVICE_USB_ANDROID_FEATURES, 1, 0},
     .web = {true, TEXT("usb")},
     .tvos = false,
     .purpose = false},
};
const struct device_device_list DEVICE_DEVICES = {(void *)DEVICE_DEVICES_1, 41, 0};
