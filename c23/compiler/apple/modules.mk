# Frame uses a standalone camera provider and the clipboard writer.
IOS_BUILD_FILES += apple/modules.mk
IOS_SOURCES += $(filter-out glass/ButtonConfiguration swift/Button,$(IOS_UI_SOURCES)) $(IOS_MODULE_SOURCES) \
               vectors/Host swift/NativeInput swift/Wake keyboard/KeyboardHost clipboard/ClipboardCommands
IOS_FLAGS += $(filter-out BUTTON,$(IOS_UI_FLAGS)) VECTORS NATIVE_HINTS CLOCK CAPTURED_CLOCK CAPTURED_SHOWN \
             CLIPBOARD_WRITER APP_MODULES
IOS_C_FLAGS += -I../../modules/packages/clipboard/swift/include
IOS_WIRE = $(IOS_HOST)/AppModules.swift
IOS_PROVIDERS = $(addprefix $(IOS_HOST)/lib,ExactAppModules.a ExactModules.a LocalCamera.a ExactClipboardAdapter.a)
IOS_FRAMEWORKS += -framework AVFoundation
CPPFLAGS += -DAPPLE_SESSION_CLIPBOARD_WRITER=1

# This host has no bytecode runtime to verify a script or its grants.
IOS_IBC_INPUTS := $(shell find -L "$(IOS_SOURCE)" \( -name app.ts -o -name '*.ibc' \) -print || echo unreadable)
ifneq ($(strip $(IOS_IBC_INPUTS)),)
$(error $(IOS_APP) requires the iOS app carrier to load $(IOS_IBC_INPUTS))
endif
