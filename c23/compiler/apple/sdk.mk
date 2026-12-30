# The compiler selects a standalone provider's sources and host hooks from the same plan.
IOS_BUILD_FILES += apple/sdk.mk
IOS_SDK_SELECTION := $(IOS_HOST)/ExactSDK.mk
include $(IOS_SDK_SELECTION)

IOS_PROVIDER_BINDINGS += $(IOS_SDK_SELECTION) $(addprefix $(IOS_HOST)/,$(addsuffix Bindings.swift,$(IOS_SDK_MODULES)))
IOS_PROVIDERS += $(addprefix $(IOS_HOST)/lib,$(addsuffix .a,$(IOS_SDK_MODULES)))
IOS_APP_RUNTIME += $(addprefix $(IOS_RUNTIME)/,$(addsuffix .swift,$(IOS_SDK_RUNTIME)))
ifneq ($(filter ExactPickedFiles,$(IOS_SDK_RUNTIME)),)
IOS_APP_RUNTIME += ../../apple/image-pipeline/ExactAppFiles.swift
endif
IOS_FRAMEWORKS += $(foreach framework,$(IOS_SDK_FRAMEWORKS),-framework $(framework))

# The recording example also imports its own voice provider.
ifeq ($(IOS_APP),media-ios)
IOS_LOCAL_ARCHIVES += $(IOS_HOST)/libLocalVoice.a
IOS_PROVIDERS += $(IOS_HOST)/libLocalVoice.a
IOS_PROVIDER_BINDINGS += $(IOS_HOST)/LocalVoiceBindings.swift
$(IOS_HOST)/libLocalVoice.a: $(addprefix $(IOS_PROVIDER_ROOT)/voice/ios/,Observe.swift Voice.swift)
endif

IOS_FLAGS += $(IOS_SDK_UI)
IOS_SOURCES += $(IOS_SDK_SWIFT) $(addprefix native-views/,$(IOS_SDK_HOSTS))
ifneq ($(filter NAVIGATION,$(IOS_FLAGS)),)
IOS_SOURCES += $(IOS_NAV_SOURCES)
endif
ifneq ($(filter IMAGES,$(IOS_FLAGS)),)
IOS_SOURCES += $(IOS_IMAGE_SOURCES)
endif
ifneq ($(filter NativeMount,$(IOS_SDK_HOSTS)),)
IOS_SOURCES += native-views/NativeViewHost
ifeq ($(filter FIELD,$(IOS_FLAGS)),)
IOS_SOURCES += keyboard/KeyboardHost
endif
endif
ifneq ($(filter NativeCalls,$(IOS_SDK_HOSTS)),)
IOS_SOURCES += native-views/PresentationOwner
IOS_C_FLAGS += -Xcc -include -Xcc Session.h
CPPFLAGS += -DAPPLE_SESSION_APP_MODULES=1 -DCORE_ENGINE_APP_MODULES=1 -DCORE_PLAN_APP_MODULES=1 -DCORE_REGIONS_APP_MODULES=1
endif

# Source changes also change the digests in ExactModules.json.
define ios_sdk_archive
$(IOS_HOST)/lib$(1).a: $(IOS_HOST)/$(1)Bindings.swift $(IOS_HOST)/libExactAppModules.a \
                       $(addprefix ../../modules/packages/,$(IOS_SDK_SOURCES_$(1)))
$(IOS_HOST)/modules-generated: $(addprefix ../../modules/packages/,$(IOS_SDK_SOURCES_$(1)))
endef
$(foreach module,$(IOS_SDK_MODULES),$(eval $(call ios_sdk_archive,$(module))))
