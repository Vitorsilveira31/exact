# Each provider has its own Swift namespace and imports the shared SDK.
ifneq ($(strip $(IOS_PROVIDERS)),)
IOS_BUILD_FILES += apple/providers.mk
IOS_LOCAL_ARCHIVES := $(filter $(IOS_HOST)/libLocal%.a,$(IOS_PROVIDERS))
IOS_PROVIDER_BINDINGS := $(patsubst $(IOS_HOST)/lib%.a,$(IOS_HOST)/%Bindings.swift,$(IOS_LOCAL_ARCHIVES))
IOS_RUNTIME := ../../modules/apple-runtime
IOS_APP_RUNTIME := $(IOS_RUNTIME)/ExactAppModules.swift $(IOS_RUNTIME)/ExactSDK.swift
IOS_PROVIDER_ROOT := $(IOS_SOURCE)/modules

ifeq ($(IOS_PROFILE),sdk)
include apple/sdk.mk
endif

ifneq ($(filter stocktake frame,$(IOS_PROFILE)),)
IOS_APP_RUNTIME += $(IOS_RUNTIME)/ExactCapturePermission.swift
endif

ifeq ($(IOS_PROFILE),frame)
IOS_CLIPBOARD := ../../modules/packages/clipboard/swift
IOS_PROVIDER_BINDINGS += $(IOS_HOST)/ExactClipboardCore.swift
$(IOS_HOST)/libExactClipboardAdapter.a: $(IOS_HOST)/ExactClipboardCore.swift \
        $(IOS_CLIPBOARD)/ExactClipboard.swift $(IOS_CLIPBOARD)/include/exact_clipboard.h \
        $(IOS_CLIPBOARD)/include/module.modulemap $(IOS_HOST)/libExactModules.a
$(IOS_HOST)/libLocalCamera.a: $(addprefix $(IOS_PROVIDER_ROOT)/camera/ios/,\
                             Camera.swift Capture.swift Sample.swift Viewfinder.swift)
else ifeq ($(IOS_PROFILE),stocktake)
$(IOS_HOST)/libLocalCamera.a: $(IOS_PROVIDER_ROOT)/camera/apple/Camera.swift
$(IOS_HOST)/libLocalLabels.a: $(IOS_PROVIDER_ROOT)/labels/apple/Labels.swift
$(IOS_HOST)/libLocalPasteboard.a: $(IOS_PROVIDER_ROOT)/pasteboard/apple/Pasteboard.swift
$(IOS_HOST)/libLocalStock.a: $(IOS_PROVIDER_ROOT)/stock/apple/Stock.swift
else ifeq ($(IOS_PROFILE),shop)
$(IOS_HOST)/libLocalItemCode.a: $(IOS_PROVIDER_ROOT)/item-code/ios/ItemCode.swift
$(IOS_HOST)/libLocalItemEntry.a: $(IOS_PROVIDER_ROOT)/item-entry/ios/ItemEntry.swift
else ifeq ($(IOS_PROFILE),duo-lab)
$(IOS_HOST)/libLocalGuideList.a: $(IOS_PROVIDER_ROOT)/guide-list/ios/GuideList.swift
else ifeq ($(IOS_PROFILE),badge)
$(IOS_HOST)/libLocalCropper.a: $(addprefix $(IOS_PROVIDER_ROOT)/cropper/ios/,Cropper.swift Midnight.swift)
endif

$(IOS_HOST)/libExactModules.a: $(IOS_RUNTIME)/ExactModules.swift
$(IOS_HOST)/libExactAppModules.a: $(IOS_APP_RUNTIME) $(IOS_HOST)/libExactModules.a
$(IOS_LOCAL_ARCHIVES): $(IOS_HOST)/lib%.a: $(IOS_HOST)/%Bindings.swift $(IOS_HOST)/libExactAppModules.a
$(IOS_HOST)/Host.o: $(IOS_PROVIDERS)

# The archive and the importable module are outputs of one swiftc invocation.
IOS_MISSING_MODULES := $(filter-out $(wildcard $(IOS_HOST)/*.swiftmodule),\
                         $(patsubst $(IOS_HOST)/lib%.a,$(IOS_HOST)/%.swiftmodule,$(IOS_PROVIDERS)))
ifneq ($(IOS_MISSING_MODULES),)
.PHONY: ios-missing-provider-module
$(patsubst $(IOS_HOST)/%.swiftmodule,$(IOS_HOST)/lib%.a,$(IOS_MISSING_MODULES)): ios-missing-provider-module
endif

# With clipboard support the adapter builds ExactModules for both consumers.
ios_provider_flags = $(if $(and $(IOS_CLIPBOARD),$(filter ExactModules ExactClipboardAdapter,$*)),\
                       -I$(IOS_CLIPBOARD)/include,\
                       -Xfrontend -mergeable-traps $(if $(filter ExactModules ExactAppModules,$*),-Xfrontend -disable-reflection-metadata))

$(IOS_PROVIDERS): $(IOS_HOST)/lib%.a: $(IOS_BUILD_FILES)
	@mkdir -p "$(@D)"
	$(IOS_SWIFTC) -parse-as-library -Osize -whole-module-optimization -swift-version 6 \
	    -module-cache-path "$(abspath $(IOS_HOST)/swift-cache)" -module-name "$*" \
	    $(ios_provider_flags) -I"$(IOS_HOST)" $(if $(filter LocalCropper,$*),-F"$(IOS_VENDOR_PATH)") \
	    -emit-library -static -emit-module -emit-module-path "$(IOS_HOST)/$*.swiftmodule" \
	    $(filter %.swift,$^) -o "$@"
endif
