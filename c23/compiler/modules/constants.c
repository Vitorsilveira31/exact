// Constants of files that have no other C of their own.
#include "modules.h"

// modules/schema/src/codegen/linux.rs
const struct service_host LINUX_HOST = {.name = TEXT("Linux"), .bytes = false, .nested = true};

// modules/schema/src/local/rust/build.rs
static const struct slice BUILD_WINDOWS_1[] = {
    TEXT("APPDATA"), TEXT("COMSPEC"), TEXT("INCLUDE"), TEXT("LIB"), TEXT("LIBPATH"), TEXT("LOCALAPPDATA"),
    TEXT("NUMBER_OF_PROCESSORS"), TEXT("PATH"), TEXT("PATHEXT"), TEXT("PROCESSOR_ARCHITECTURE"),
    TEXT("PROGRAMDATA"), TEXT("PROGRAMFILES"), TEXT("PROGRAMFILES(X86)"), TEXT("PROGRAMW6432"),
    TEXT("SYSTEMDRIVE"), TEXT("SYSTEMROOT"), TEXT("TEMP"), TEXT("TMP"), TEXT("USERPROFILE"),
    TEXT("VCINSTALLDIR"), TEXT("VCTOOLSINSTALLDIR"), TEXT("VCTOOLSVERSION"), TEXT("VSCMD_ARG_TGT_ARCH"),
    TEXT("WINDIR"), TEXT("WINDOWSSDKDIR"), TEXT("WINDOWSSDKVERSION"),
};
const struct slice_list BUILD_WINDOWS = {(void *)BUILD_WINDOWS_1, 26, 0};
