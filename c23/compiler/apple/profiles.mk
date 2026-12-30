# Each profile uses the Swift files and conditions selected for its generated Links.swift.
IOS_CORE_SOURCES := swift/App swift/Applier swift/ApplierTake swift/ApplierApply swift/Snapshot \
                    scene/SceneReads swift/Observation swift/AppliedTree
IOS_UI_SOURCES := glass/ButtonConfiguration swift/BoxlessControl swift/Style swift/TextStyle \
                  swift/TextMeasurement swift/FittingWidth swift/TextMeasureTypography swift/Typography \
                  swift/Control swift/ButtonCaption swift/Button swift/Heading accessibility/TestIdentifiers
IOS_UI_FLAGS := HEADING BUTTON APPEARANCE TEXT_STYLES TYPOGRAPHY TEST_IDENTIFIERS CAPTURED_SESSION
IOS_IMAGE_SOURCES := image-pipeline/ExactAppFiles swift/ImageLoader swift/ImageView swift/ImageHost \
                     image-pipeline/ImageDecodeScheduler image-pipeline/ImageDiskCache image-pipeline/ImagePixels
IOS_NAV_SOURCES := swift/Navigation swift/BackStack swift/ModalPresent swift/WindowHost \
                   tool/tests/navigation/Walk tool/tests/navigation/WalkFieldReturn tool/tests/navigation/WalkBars
IOS_LIST_SOURCES := swift/Reports swift/RowRecycle swift/ScrollTouch swift/Wake swift/NativeInput \
                    list-placement/ListPlacement list-placement/AppliedPlacement
IOS_LIST_FLAGS := SCROLL REPORTS CLOCK CAPTURED_CLOCK CAPTURED_SHOWN NATIVE_HINTS
IOS_MODULE_SOURCES := native-views/NativeViewHost native-views/PresentationOwner native-views/NativeProviders \
                      native-views/NativeCalls native-views/NativeMount
IOS_FOLD = $(shell xcrun --sdk $(IOS_SDK) --show-sdk-version | awk -F. '{print ($$1 > 27 || ($$1 == 27 && $$2 >= 1)) ? "FoldHinge" : "FoldContinuous"}')

IOS_FLAGS := OBSERVATION
IOS_SOURCES := $(IOS_CORE_SOURCES)
ifneq ($(filter surface-meter surface-terminal plant-life chronobounce vector-swarm,$(IOS_PROFILE)),)
include apple/world.mk
else ifeq ($(IOS_PROFILE),frame)
include apple/modules.mk
else ifeq ($(IOS_PROFILE),sdk)
IOS_WIRE = $(IOS_HOST)/AppModules.swift
IOS_PROVIDERS = $(IOS_HOST)/libExactAppModules.a $(IOS_HOST)/libExactModules.a
else ifeq ($(IOS_PROFILE),duo-lab)
IOS_SOURCES += $(IOS_UI_SOURCES) $(IOS_NAV_SOURCES) $(IOS_IMAGE_SOURCES) $(IOS_LIST_SOURCES) \
               swift/HistoryPop swift/Viewport swift/ScrollButton swift/Field keyboard/LeavingField keyboard/KeyboardHost \
               swift/GestureScroll accessibility/Accessibility tool/tests/images/MixedChecks motion/GestureEvents \
               motion/NoReorder swift/GestureBridge transform/TransformHost transform/TransitionTiming haptics/HapticFeedback \
               native-views/NativeProviders native-views/NativeViewHost native-views/NativeMount swift/Chrome swift/ChromeBadge \
               swift/ControllerSample swift/ContentOwners controls/LinkFeedbackControl swift/Href fold/FoldHost fold/$(IOS_FOLD) \
               fonts/FontsHost system-bars/SystemBars tabs/TabBarHost scroll-edge/ScrollEdgeHost scroll-edge/ScrollGround \
               swift/NativeAppearance shadow/GroupOpacity search/SearchField search/HeaderSearch search/SearchFont \
               search/InsetSearchTextField native-views/HatchHost swift/TextArea swift/ButtonMenu swift/BarSelection \
               swift/GroupedLines list-placement/GroupedTitle swift/BarMenu swift/Dialogs swift/AlertUpdate \
               swift/ColourScopes swift/InsetTextField panes/SplitHost native-views/ExactHatchProvider
IOS_FLAGS += $(IOS_UI_FLAGS) $(IOS_LIST_FLAGS) NAVIGATION VIEWPORT FIELD FIELD_INPUT ACCESSIBILITY ACCEPTANCE IMAGES \
             NAV_CHROME HREFS VISUAL_STYLE COLOUR_SCOPES ALERTS
IOS_WIRE = $(IOS_HOST)/AppModules.swift $(IOS_SOURCE)/modules/apple/Keyboard.swift
IOS_PROVIDERS = $(addprefix $(IOS_HOST)/lib,ExactAppModules.a ExactModules.a LocalGuideList.a)
CPPFLAGS += -DAPPLE_SESSION_GESTURES=1
else ifeq ($(IOS_PROFILE),sdui-demo)
IOS_SOURCES += $(filter-out glass/ButtonConfiguration swift/ButtonCaption swift/Button,$(IOS_UI_SOURCES)) \
               $(IOS_NAV_SOURCES) swift/HistoryPop swift/NativeInput swift/ScrollTouch controls/LinkFeedbackControl \
               swift/Href accessibility/Accessibility transport/TransportHost
IOS_FLAGS += $(filter-out BUTTON,$(IOS_UI_FLAGS)) SCROLL NATIVE_HINTS HREFS ACCESSIBILITY NAVIGATION CAPTURED_SHOWN TRANSPORT
IOS_WIRE := ../../sdui/apple/SduiBridge.swift ../../sdui/apple/ExactSduiTreeView.swift
IOS_C_FLAGS := -Xcc -include -Xcc ../../sdui/include/exact_sdui.h
IOS_FRAMEWORKS := -framework WebKit
CPPFLAGS += -DEXACT_SDUI=1
else ifeq ($(IOS_PROFILE),badge)
IOS_SOURCES += $(filter-out glass/ButtonConfiguration swift/Button,$(IOS_UI_SOURCES)) $(IOS_MODULE_SOURCES) \
               vectors/Host swift/NativeInput swift/Wake keyboard/KeyboardHost
IOS_FLAGS += $(filter-out BUTTON,$(IOS_UI_FLAGS)) VECTORS NATIVE_HINTS CLOCK CAPTURED_CLOCK CAPTURED_SHOWN SCROLL
IOS_WIRE = $(IOS_HOST)/AppModules.swift
IOS_PROVIDERS = $(addprefix $(IOS_HOST)/lib,ExactAppModules.a ExactModules.a LocalCropper.a)
IOS_EMBED_FRAMEWORKS := TOCropViewController
# The embedded copy lacks the Objective-C headers required by the Swift importer.
IOS_VENDOR_PATH ?= $(IOS_SOURCE)/modules/cropper/ios/Frameworks/$(IOS_SDK)
ifeq ($(wildcard $(IOS_VENDOR_PATH)/TOCropViewController.framework/Modules/module.modulemap),)
$(error Follow apps/badge/README.md and set IOS_VENDOR_PATH to the Frameworks/$(IOS_SDK) folder in the temporary app)
endif
IOS_BUILD_FILES += $(IOS_VENDOR_PATH)/TOCropViewController.framework/TOCropViewController
IOS_FRAMEWORKS = -F"$(IOS_VENDOR_PATH)" -framework TOCropViewController -Xlinker -ObjC \
                 -Xlinker -rpath -Xlinker @executable_path/Frameworks
else ifeq ($(IOS_PROFILE),shop)
IOS_SOURCES += $(IOS_UI_SOURCES) $(IOS_NAV_SOURCES) $(IOS_IMAGE_SOURCES) $(IOS_LIST_SOURCES) \
               swift/HistoryPop swift/Viewport swift/ScrollButton swift/Field keyboard/LeavingField keyboard/KeyboardHost \
               swift/Snap swift/SnapRests swift/GestureScroll transport/TransportHost accessibility/Accessibility \
               tool/tests/images/MixedChecks vectors/Host selection/GlyphLayout selection/GlyphInks swift/GlyphTextView \
               $(IOS_MODULE_SOURCES) controls/LinkFeedbackControl swift/Href swift/Chrome swift/ChromeBadge \
               swift/NativeAppearance shadow/GroupOpacity swift/InsetTextField swift/Dialogs swift/AlertUpdate \
               search/SearchField search/InsetSearchTextField
IOS_FLAGS += $(IOS_UI_FLAGS) $(IOS_LIST_FLAGS) NAVIGATION VIEWPORT FIELD FIELD_INPUT SNAP TRANSPORT ACCESSIBILITY \
             ACCEPTANCE VECTORS IMAGES NAV_CHROME HREFS VISUAL_STYLE ALERTS
IOS_WIRE = $(IOS_HOST)/ExglWire.swift $(IOS_HOST)/AppModules.swift
IOS_PROVIDERS = $(addprefix $(IOS_HOST)/lib,ExactAppModules.a ExactModules.a LocalItemCode.a LocalItemEntry.a)
else ifneq ($(filter notes studio,$(IOS_PROFILE)),)
IOS_SOURCES += $(filter-out swift/Typography swift/TextMeasureTypography swift/Style,$(IOS_UI_SOURCES)) \
               swift/TextMeasureLabel swift/Field keyboard/LeavingField keyboard/KeyboardHost transport/TransportHost
IOS_FLAGS += $(filter-out TYPOGRAPHY APPEARANCE,$(IOS_UI_FLAGS)) CAPTURED_SHOWN FIELD FIELD_INPUT TRANSPORT
ifeq ($(IOS_PROFILE),notes)
IOS_SOURCES += swift/Style $(IOS_NAV_SOURCES) swift/HistoryPop
IOS_FLAGS += NAVIGATION APPEARANCE NOTES
else
IOS_SOURCES += swift/Wake accessibility/Accessibility
IOS_FLAGS += CLOCK CAPTURED_CLOCK ACCESSIBILITY
endif
else ifeq ($(IOS_PROFILE),stocktake)
IOS_SOURCES += $(filter-out glass/ButtonConfiguration swift/ButtonCaption swift/Button,$(IOS_UI_SOURCES)) \
               swift/Field swift/InsetTextField swift/ScrollTouch swift/Wake swift/NativeInput \
               keyboard/LeavingField keyboard/KeyboardHost $(IOS_MODULE_SOURCES)
IOS_FLAGS += $(filter-out BUTTON,$(IOS_UI_FLAGS)) SCROLL CLOCK CAPTURED_SHOWN CAPTURED_CLOCK FIELD FIELD_INPUT NATIVE_HINTS
IOS_WIRE = $(IOS_HOST)/AppModules.swift
IOS_PROVIDERS = $(addprefix $(IOS_HOST)/lib,ExactAppModules.a ExactModules.a LocalCamera.a LocalLabels.a LocalPasteboard.a LocalStock.a)
else ifeq ($(IOS_PROFILE),web-fixture)
IOS_SOURCES += $(IOS_UI_SOURCES) $(IOS_NAV_SOURCES) $(IOS_IMAGE_SOURCES) swift/NativeInput swift/Wake swift/Head \
               swift/HistoryPop swift/Field swift/FieldSubmit keyboard/LeavingField keyboard/KeyboardHost \
               controls/LinkFeedbackControl swift/Href accessibility/Accessibility tool/tests/images/MixedChecks
IOS_FLAGS += $(IOS_UI_FLAGS) CAPTURED_SHOWN CAPTURED_CLOCK FIELD FIELD_POLICY FIELD_INPUT NATIVE_HINTS \
             IMAGES HREFS NAVIGATION CLOCK ACCESSIBILITY ACCEPTANCE STATUS_ANNOUNCEMENTS DOCUMENT_HEAD LANDMARKS
IOS_C_FLAGS := -Xcc -DSCENE_ADMISSION
else ifeq ($(IOS_PROFILE),forma-starter)
IOS_SOURCES += $(IOS_UI_SOURCES) $(IOS_IMAGE_SOURCES) $(IOS_NAV_SOURCES) \
               accessibility/Accessibility tool/tests/images/MixedChecks
IOS_FLAGS += $(IOS_UI_FLAGS) IMAGES IMAGE_CONTROL_HIT ACCESSIBILITY NAVIGATION ACCEPTANCE CAPTURED_SHOWN
else ifeq ($(IOS_PROFILE),apple-images)
IOS_SOURCES += $(IOS_UI_SOURCES) $(IOS_IMAGE_SOURCES) swift/NativeInput swift/ImageLoad transport/TransportHost
IOS_FLAGS += $(IOS_UI_FLAGS) IMAGES NATIVE_HINTS TRANSPORT CAPTURED_SHOWN
else ifeq ($(IOS_PROFILE),apple-text)
IOS_SOURCES += $(IOS_UI_SOURCES) $(IOS_NAV_SOURCES) fonts/FontsHost swift/NativeAppearance \
               swift/Snap swift/SnapRests swift/ScrollTouch swift/ScrollButton shadow/GroupOpacity swift/GestureScroll
IOS_FLAGS += $(IOS_UI_FLAGS) SCROLL NATIVE_HINTS VISUAL_STYLE SNAP NAVIGATION
IOS_BUILD_FILES += apple/snap.h
IOS_BRIDGE := apple/snap.h
else ifeq ($(IOS_PROFILE),apple-tabs)
IOS_SOURCES += $(IOS_UI_SOURCES) $(IOS_NAV_SOURCES) swift/NativeInput swift/GestureScroll swift/HistoryPop transport/TransportHost
IOS_FLAGS += $(IOS_UI_FLAGS) NATIVE_HINTS BACK_GUARDS NAVIGATION TRANSPORT CAPTURED_SHOWN
else ifneq ($(filter apple-navigation navigation-forms,$(IOS_PROFILE)),)
IOS_SOURCES += $(IOS_UI_SOURCES) $(IOS_NAV_SOURCES) $(IOS_IMAGE_SOURCES) swift/NativeInput \
               controls/LinkFeedbackControl swift/Href swift/HistoryPop swift/Viewport swift/ContentOwners \
               swift/Chrome swift/ChromeBadge swift/ControllerSample swift/ScrollTouch swift/ScrollButton \
               keyboard/KeyboardHost fold/FoldHost fold/$(IOS_FOLD) fonts/FontsHost \
               accessibility/Accessibility tool/tests/images/MixedChecks
IOS_FLAGS += $(IOS_UI_FLAGS) NATIVE_HINTS HREFS NAVIGATION NAV_CHROME SCROLL VIEWPORT IMAGES \
             ACCESSIBILITY ACCEPTANCE CAPTURED_SHOWN
ifeq ($(IOS_PROFILE),apple-navigation)
IOS_SOURCES += swift/GestureScroll development/Visibility tool/tests/navigation/Checks tool/tests/navigation/HeaderChecks \
               tool/tests/navigation/LateScroll tool/tests/navigation/ModalRaceSupport tool/tests/navigation/NativeCard
IOS_FLAGS += BACK_GUARDS
else
IOS_SOURCES += swift/ControllerBar swift/Reports swift/RowRecycle swift/GroupedLines list-placement/GroupedTitle \
               swift/Field swift/FieldSubmit keyboard/LeavingField swift/ScrollPolicy swift/Select swift/Switch \
               controls/ControlLabel controls/SwitchSurround swift/Dialogs swift/AlertUpdate transport/TransportHost \
               transform/TransformHost transform/TransitionTiming
IOS_FLAGS += REPORTS FIELD FIELD_POLICY FIELD_INPUT SELECT_CONTROL ALERTS DIALOG_COMMANDS TRANSPORT
endif
else ifeq ($(IOS_PROFILE),product-tabs)
IOS_SOURCES += $(filter-out accessibility/TestIdentifiers,$(IOS_UI_SOURCES)) controls/LinkFeedbackControl \
               swift/Href swift/NativeInput swift/Dialogs swift/AlertUpdate controls/RepeatTap controls/RadioSegments \
               accessibility/Accessibility
IOS_FLAGS += $(filter-out TEST_IDENTIFIERS,$(IOS_UI_FLAGS)) HREFS NATIVE_HINTS ALERTS ACCESSIBILITY CAPTURED_SHOWN
else ifeq ($(IOS_PROFILE),apple-list)
IOS_SOURCES += $(filter-out swift/Style,$(IOS_UI_SOURCES)) $(IOS_LIST_SOURCES) swift/ScrollButton \
               swift/Field keyboard/LeavingField keyboard/KeyboardHost transport/TransportHost tool/tests/list/ListChecks
IOS_FLAGS += $(filter-out APPEARANCE,$(IOS_UI_FLAGS)) $(IOS_LIST_FLAGS) FIELD FIELD_INPUT TRANSPORT ACCEPTANCE
else ifeq ($(IOS_PROFILE),apple-gestures)
IOS_SOURCES += $(filter-out glass/ButtonConfiguration swift/ButtonCaption swift/Button,$(IOS_UI_SOURCES)) \
               $(IOS_LIST_SOURCES) motion/GestureEvents motion/AppleReorder motion/ReorderGesture swift/GestureBridge swift/GestureScroll \
               transform/TransformHost transform/TransitionTiming haptics/HapticFeedback haptics/PatternPlayback \
               accessibility/ElementActions
IOS_FLAGS += $(filter-out BUTTON,$(IOS_UI_FLAGS)) $(IOS_LIST_FLAGS)
CPPFLAGS += -DAPPLE_SESSION_GESTURES=1
else ifeq ($(IOS_PROFILE),apple-appearance)
IOS_SOURCES += $(IOS_UI_SOURCES) $(IOS_IMAGE_SOURCES) $(IOS_NAV_SOURCES) swift/NativeInput swift/NativeAppearance \
               swift/Reports swift/RowRecycle swift/Snap swift/SnapRests swift/SectionHeaders swift/GestureScroll \
               swift/ScrollTouch swift/ScrollButton swift/GroupedLines list-placement/SectionPinning \
               list-placement/GroupedTitle transform/TransitionTiming \
               hover/Hover hover/HoverBox transform/TransformHost shadow/GroupOpacity accessibility/Accessibility \
               tool/tests/appearance/Checks tool/tests/images/MixedChecks
IOS_FLAGS += $(IOS_UI_FLAGS) IMAGES SCROLL REPORTS NATIVE_HINTS NAVIGATION HOVER VISUAL_STYLE SNAP \
             ACCESSIBILITY ACCEPTANCE CAPTURED_SHOWN
else ifeq ($(IOS_PROFILE),tier2-text)
IOS_MANIFEST :=
IOS_MODULE := Tier2_text
IOS_SOURCES += $(filter-out accessibility/TestIdentifiers glass/ButtonConfiguration swift/ButtonCaption swift/Button,$(IOS_UI_SOURCES)) \
               fonts/FontsHost swift/ScrollTouch selection/GlyphLayout selection/GlyphInks swift/GlyphTextView
IOS_WIRE = $(IOS_HOST)/ExglWire.swift
IOS_FLAGS += $(filter-out TEST_IDENTIFIERS BUTTON,$(IOS_UI_FLAGS)) SCROLL CAPTURED_SHOWN
else ifeq ($(IOS_PROFILE),apple-vectors)
IOS_SOURCES += $(IOS_UI_SOURCES) vectors/Host swift/NativeAppearance shadow/GroupOpacity
IOS_FLAGS += $(IOS_UI_FLAGS) VECTORS NATIVE_HINTS VISUAL_STYLE CAPTURED_SHOWN
else ifneq ($(filter apple-fields apple-alerts,$(IOS_PROFILE)),)
IOS_SOURCES += $(IOS_UI_SOURCES) $(IOS_NAV_SOURCES) swift/Field keyboard/LeavingField keyboard/KeyboardHost
IOS_FLAGS += $(IOS_UI_FLAGS) FIELD FIELD_POLICY NATIVE_HINTS NAVIGATION CAPTURED_SHOWN
ifeq ($(IOS_PROFILE),apple-alerts)
IOS_SOURCES += swift/NativeInput swift/Dialogs swift/AlertUpdate swift/DialogOwner swift/ControllerSample \
               accessibility/Accessibility tool/tests/alerts/Checks
IOS_FLAGS += ALERTS ACCESSIBILITY ACCEPTANCE
else
IOS_SOURCES += swift/InsetTextField search/SearchField search/InsetSearchTextField
endif
else ifneq ($(IOS_PROFILE),hello)
IOS_PROFILE := auto
IOS_AUTO_SELECTION := $(IOS_HOST)/HostSources.mk
$(IOS_AUTO_SELECTION): $(IOS_HOST)/hello.plan $(EXACT_C) apple/profiles.mk
	@set -e; selection="$@.tmp.$$$$"; trap 'rm -f "$$selection"' EXIT; \
	    EXACT_ROOT="$(abspath ../..)" "$(EXACT_C)" mobile ios-sources "$<" "$(IOS_SOURCE)" > "$$selection"; \
	    mv "$$selection" "$@"
ifeq ($(wildcard $(IOS_AUTO_SELECTION)),)
-include $(IOS_AUTO_SELECTION)
else
include $(IOS_AUTO_SELECTION)
endif
IOS_BUILD_FILES += $(IOS_AUTO_SELECTION)
IOS_FLAGS += $(IOS_SDK_UI)
IOS_SOURCES += $(IOS_SDK_SWIFT)
CPPFLAGS += $(IOS_AUTO_CPP)
ifneq ($(filter DOCUMENT_HEAD COLOUR_SCOPES,$(IOS_FLAGS)),)
IOS_C_FLAGS += -Xcc -DSCENE_ADMISSION
endif
ifneq ($(filter SNAP,$(IOS_FLAGS)),)
ifeq ($(filter REPORTS,$(IOS_FLAGS)),)
IOS_BUILD_FILES += apple/snap.h
IOS_BRIDGE := apple/snap.h
endif
endif
ifneq ($(filter NAVIGATION,$(IOS_FLAGS)),)
IOS_SOURCES += $(IOS_NAV_SOURCES)
endif
ifneq ($(filter IMAGES,$(IOS_FLAGS)),)
IOS_SOURCES += $(IOS_IMAGE_SOURCES)
endif
ifeq ($(IOS_AUTO_TIER2),1)
IOS_WIRE = $(IOS_HOST)/ExglWire.swift
endif
endif

ifneq ($(filter swift/RowRecycle,$(IOS_SOURCES)),)
CPPFLAGS += -DAPPLE_SESSION_ROW_RECYCLE=1
endif
ifneq ($(filter swift/GroupedLines,$(IOS_SOURCES)),)
CPPFLAGS += -DEXACT_GROUPED_ROWS=1
endif
ifneq ($(filter swift/Switch,$(IOS_SOURCES)),)
CPPFLAGS += -DEXACT_SWITCH_CONTROL=1
endif
ifneq ($(filter duo-lab web-fixture,$(IOS_PROFILE)),)
IOS_SOURCES += scene/MarkdownWire fonts/MarkdownText
endif
ifneq ($(filter scene/MarkdownWire,$(IOS_SOURCES)),)
CPPFLAGS += -DEXACT_APPLE_MARKDOWN=1
endif

ifneq ($(filter badge shop stocktake frame,$(IOS_PROFILE)),)
IOS_C_FLAGS += -Xcc -include -Xcc Session.h $(if $(IOS_VENDOR_PATH),-F"$(IOS_VENDOR_PATH)")
CPPFLAGS += -DAPPLE_SESSION_APP_MODULES=1 -DCORE_ENGINE_APP_MODULES=1 -DCORE_PLAN_APP_MODULES=1 -DCORE_REGIONS_APP_MODULES=1
endif

ifneq ($(filter tier2-text shop,$(IOS_PROFILE))$(filter 1,$(IOS_AUTO_TIER2)),)
IOS_PRODUCT := tier2
IOS_FRAMEWORKS += -framework CoreText -framework CoreFoundation
CPPFLAGS += -DAPPLE_SESSION_TIER2_TEXT=1 -DEXACT_TIER2_TEXT=1
SCENE_ENV += CARGO_CFG_EXACT_TIER2_TEXT=1
endif

ifneq ($(filter VECTORS,$(IOS_FLAGS)),)
CPPFLAGS += -DEXACT_VECTORS=1
SCENE_ENV += CARGO_CFG_EXACT_VECTORS=1
# Tier 2 includes vectors in the base catalogue. The vectors variant omits glyph lines.
ifneq ($(IOS_PRODUCT),tier2)
IOS_OBSERVATION_TABLE := scene-images-vectors-admission.records
SCENE_FILES := Scene-images-vectors-admission.h Scene-images-vectors-admission.swift
IOS_SCENE := $(SCENE_DIR)/Scene-images-vectors-admission
endif
endif
