# The C publisher selects the scene catalogue independently of the Swift host.
ifneq ($(filter ios-app,$(MAKECMDGOALS)),)
APP ?= hello
IOS_APP := $(APP)
IOS_HOST := $(OUT)/ios-apps/$(IOS_APP)
else
IOS_APP := hello
IOS_HOST := $(OUT)/ios-host
endif
IOS_PROFILE ?= $(IOS_APP)
IOS_SOURCE := ../../apps/$(IOS_APP)
IOS_MANIFEST := $(IOS_SOURCE)/app.json
IOS_SCENE := $(SCENE_DIR)/Scene-images-admission
IOS_APP_SDK := $(shell xcrun --sdk $(IOS_SDK) --show-sdk-path)
IOS_SWIFTC := xcrun --sdk $(IOS_SDK) swiftc -target $(IOS_TARGET) -sdk $(IOS_APP_SDK)
IOS_OPT := -parse-as-library -Osize -whole-module-optimization -swift-version 5 \
           -module-cache-path "$(abspath $(IOS_HOST)/swift-cache)" \
           -Xfrontend -internalize-at-link -Xfrontend -mergeable-traps -Xfrontend -disable-reflection-metadata
IOS_BUILD_FILES := apple/hello.mk apple/profiles.mk $(DIR)/flags
IOS_BRIDGE := $(IOS_HOST)/Bridge.h
ifeq ($(IOS_APP),caltrain)
# apple/tool/src/build/app_bytecode.rs admits the native provider only through the resident host.
ifeq ($(wildcard $(IOS_SOURCE)/app.ts $(IOS_SOURCE)/app.ibc),)
$(error iOS release cannot answer app-source calls from board, defaultLocation, nearest, search, station, stations. Supply app.ts or precompiled app.ibc beside app.contract)
endif
$(error Caltrain bytecode requires the iOS app carrier)
endif
ifneq ($(filter ios-caltrain-lib,$(MAKECMDGOALS)),)
include apple/caltrain.mk
endif
IOS_PRODUCT ?= core
include apple/profiles.mk
include apple/providers.mk

IOS_MODULE ?= $(shell plutil -extract app.name raw $(IOS_MANIFEST) | tr -c '[:alnum:]_\n' '_')
IOS_SWIFT := $(addprefix ../../apple/,$(addsuffix .swift,$(IOS_SOURCES))) \
             $(IOS_HOST)/Links.swift $(IOS_SCENE).swift $(IOS_WIRE)
IOS_C_FLAGS += $(foreach flag,$(filter NATIVE_HINTS IMAGES VECTORS,$(IOS_FLAGS)),-Xcc -D$(flag))
ifneq ($(filter ACCESSIBILITY,$(IOS_FLAGS)),)
IOS_SWIFT += $(SCENE_DIR)/SceneAccessibility-images-admission.swift
SCENE_FILES += SceneAccessibility-images-admission.swift
endif

$(IOS_HOST)/Moments.swift: $(IOS_SWIFT) $(EXACT_C) $(IOS_BUILD_FILES)
	@mkdir -p $(@D)
	"$(EXACT_C)" mobile gen-moments "$@" $(filter %.swift,$^)

IOS_SWIFT += $(IOS_HOST)/Moments.swift

$(IOS_HOST)/Scene.h: $(IOS_SCENE).h $(IOS_BUILD_FILES)
	@mkdir -p $(@D)
	cp $< $@

$(IOS_HOST)/Clock.o: ../../apple/swift/Clock.c ../../apple/include/Clock.h $(IOS_BUILD_FILES)
	@mkdir -p $(@D)
	xcrun --sdk $(IOS_SDK) clang -target $(IOS_TARGET) -isysroot $(IOS_APP_SDK) \
	    -Oz -I../../apple/include -c $< -o $@

ifneq ($(filter TRANSPORT,$(IOS_FLAGS)),)
IOS_TRANSPORT := $(IOS_HOST)/libExactTransport.a
IOS_TRANSPORT_OWNER := $(if $(filter CAPTURED_SHOWN,$(IOS_FLAGS)),shown,session)
IOS_TRANSPORT_SELECTION := $(if $(filter shown,$(IOS_TRANSPORT_OWNER)),$(IOS_HOST)/CarrierSelection.swift)
$(IOS_TRANSPORT): ../../apple/transport/Carrier.swift ../../apple/transport/Carrier.h $(EXACT_C) $(IOS_BUILD_FILES)
	@mkdir -p $(@D)
	"$(EXACT_C)" mobile gen-carrier $(IOS_TRANSPORT_OWNER) "$(@D)"
	$(IOS_SWIFTC) $(IOS_OPT) -module-name ExactTransport -emit-library -static \
	    -emit-module -emit-module-path $(IOS_HOST)/ExactTransport.swiftmodule \
	    -import-objc-header $(IOS_HOST)/Carrier.h -I../../apple/include \
	    $(IOS_TRANSPORT_SELECTION) $< -o $@
endif

ifneq ($(filter VECTORS,$(IOS_FLAGS))$(filter sdui-demo,$(IOS_PROFILE)),)
IOS_VECTORS := $(IOS_HOST)/libExactVectors.a
IOS_VECTOR_SOURCES := ../../apple/vectors/swift/VectorRecord.swift ../../apple/vectors/swift/VectorView.swift
$(IOS_VECTORS): $(IOS_VECTOR_SOURCES) $(IOS_BUILD_FILES)
	@mkdir -p $(@D)
	$(IOS_SWIFTC) $(IOS_OPT) -module-name ExactVectors -emit-library -static \
	    -emit-module -emit-module-path $(IOS_HOST)/ExactVectors.swiftmodule $(IOS_VECTOR_SOURCES) -o $@
endif

$(IOS_HOST)/Host.o: $(IOS_SWIFT) $(IOS_HOST)/Scene.h $(IOS_HOST)/Bridge.h $(IOS_HOST)/Links.h \
        ../../apple/include/Session.h ../../apple/include/Clock.h $(IOS_BUILD_FILES) $(IOS_TRANSPORT) $(IOS_VECTORS) \
        $(IOS_MANIFEST)
	$(IOS_SWIFTC) $(IOS_OPT) -module-name "$(IOS_MODULE)" \
	    -import-objc-header $(IOS_BRIDGE) -I$(IOS_HOST) -I../../apple/include \
	    $(IOS_C_FLAGS) $(addprefix -D,$(IOS_FLAGS)) $(IOS_SWIFT) -emit-object -o $@
	@# Swift preserves the old timestamp when the object bytes match.
	@touch -c $@

IOS_INPUTS := $(IOS_HOST)/Host.o $(IOS_HOST)/Clock.o $(IOS_TRANSPORT) $(IOS_VECTORS) $(IOS_PROVIDERS) $(IOS_WORLD_INPUT)

ifeq ($(EXACT_DELIVERY),1)
IOS_DELIVERY_LIBS := $(SODIUM_PREFIX)/lib/libsodium.a
endif

$(IOS_HOST)/executable: $(IOS_INPUTS) $(LIB) $(IOS_DELIVERY_LIBS)
	@mkdir -p $(@D)
	$(IOS_SWIFTC) $^ $(IOS_FRAMEWORKS) -Xlinker -dead_strip -Xlinker -dead_strip_dylibs \
	    -Xlinker -no_adhoc_codesign -Xlinker -map -Xlinker $(IOS_HOST)/link.map -o $@
	xcrun strip $@

ifeq ($(IOS_APP),hello)
IOS_PLAN := $(OUT)/hello-ios.plan
else
IOS_PLAN := $(IOS_HOST)/hello.plan
IOS_PLAN_INPUTS := $(wildcard $(IOS_SOURCE)/*.contract $(IOS_SOURCE)/*.forma \
                    $(IOS_SOURCE)/modules/*/module.contract)
# Validate the snapshot even when a provider edit and its last build
# share the same timestamp on versions of Make with second precision.
ifneq ($(wildcard $(IOS_SOURCE)/rust),)
IOS_PLAN_INPUTS += force
endif
$(IOS_PLAN): $(IOS_SOURCE)/app.contract $(IOS_MANIFEST) $(IOS_PLAN_INPUTS) $(EXACT_C)
	@mkdir -p $(@D)
	$(EXACT_C) plan ios $< $@.new
	@if cmp -s $@.new $@; then rm -f $@.new; else mv $@.new $@; fi
endif

IOS_LINK_FILES := $(addprefix $(IOS_HOST)/,Bridge.h Links.h Links.swift $(if $(filter tier2,$(IOS_PRODUCT)),ExglWire.swift))
IOS_LINK_OPTIONS := $(IOS_PROFILE) $(IOS_PRODUCT) $(IOS_SDK) $(IOS_FLAGS)
$(IOS_HOST)/link-options: force
	@mkdir -p $(@D)
	@echo '$(IOS_LINK_OPTIONS)' > $@.new
	@cmp -s $@.new $@ || mv $@.new $@

ifneq ($(words $(wildcard $(IOS_LINK_FILES))),$(words $(IOS_LINK_FILES)))
$(IOS_HOST)/links-generated: force
endif
$(IOS_HOST)/links-generated: $(IOS_PLAN) $(IOS_HOST)/link-options $(IOS_BUILD_FILES) $(EXACT_C) \
                             $(SCENE_INPUTS) $(wildcard ../../apple/*/*.swift ../../apple/*/*/*.swift \
                             ../../apple/world/include/*.h $(IOS_SOURCE)/haptics/*.ahap $(IOS_SOURCE)/assets/fonts/*)
	@mkdir -p $(@D)
	EXACT_ROOT="$(abspath ../..)" "$(EXACT_C)" mobile ios-links "$(IOS_PLAN)" "$(IOS_SOURCE)" "$(@D)" $(IOS_LINK_OPTIONS)
	@touch $@

$(IOS_LINK_FILES): $(IOS_HOST)/links-generated
	@test -f "$@"

ifneq ($(strip $(IOS_PROVIDERS)),)
IOS_MODULE_FILES := $(IOS_HOST)/AppModules.swift $(IOS_HOST)/ExactModules.json $(IOS_PROVIDER_BINDINGS)
ifneq ($(words $(wildcard $(IOS_MODULE_FILES))),$(words $(IOS_MODULE_FILES)))
$(IOS_HOST)/modules-generated: force
endif
$(IOS_HOST)/modules-generated: $(IOS_PLAN) $(IOS_BUILD_FILES) $(EXACT_C) \
                               $(wildcard $(IOS_SOURCE)/modules/*/*/*.swift $(IOS_SOURCE)/modules/*/*.json)
	@mkdir -p $(@D)
	EXACT_ROOT="$(abspath ../..)" "$(EXACT_C)" mobile ios-modules "$(IOS_PLAN)" "$(IOS_SOURCE)" "$(@D)"
	@touch $@

$(IOS_MODULE_FILES): $(IOS_HOST)/modules-generated
	@test -s "$@"
endif

# Compile the asset catalogue separately so actool cannot replace an app resource.
define ios_catalogue
catalog="$$stage/Assets.xcassets"; \
icons=$$("$(EXACT_C)" mobile ios-icons "$(IOS_SOURCE)" "$$catalog"); \
if test "$$icons" = 1; then \
    set -- --compress-pngs --platform "$(IOS_SDK)" --minimum-deployment-target "$$minimum"; \
    families=$$(plutil -extract UIDeviceFamily json -o - "$$plist"); \
    case "$$families" in *1*) set -- "$$@" --target-device iphone ;; esac; \
    case "$$families" in *2*) set -- "$$@" --target-device ipad ;; esac; \
    if test -d "$$catalog/AppIcon.appiconset"; then set -- "$$@" --app-icon AppIcon; fi; \
    for item in "$$catalog"/*.appiconset; do \
        test -d "$$item" || continue; \
        icon=$$(basename "$$item" .appiconset); \
        if test "$$icon" != AppIcon; then set -- "$$@" --alternate-app-icon "$$icon"; fi; \
    done; \
    mkdir "$$stage/compiled"; \
    xcrun actool "$$@" "$$catalog" --compile "$$stage/compiled" --output-partial-info-plist "$$stage/icons.plist"; \
    test -f "$$stage/compiled/Assets.car" || exit 1; \
    for asset in "$$stage/compiled"/*; do \
        test ! -e "$$bundle/$${asset##*/}" || { echo "Asset collision: $$asset" >&2; exit 1; }; \
        mv "$$asset" "$$bundle/"; \
    done; \
else test "$$icons" = 0; fi
endef

.PHONY: ios-hello ios-app
ios-hello ios-app: $(IOS_HOST)/executable $(IOS_PLAN) $(IOS_MODULE_FILES)
	@set -eu; stage=$$(mktemp -d "$(abspath $(IOS_HOST))/.stage.XXXXXX"); \
	trap 'rm -rf "$$stage"' EXIT; plist="$$stage/Info.plist"; \
	"$(EXACT_C)" mobile ios-plist "$(IOS_PLAN)" "$(IOS_SOURCE)" "$$plist"; \
	name=$$(plutil -extract CFBundleExecutable raw "$$plist"); \
	case "$$name" in ""|*/*|.|..) echo 'Invalid bundle name' >&2; exit 1;; esac; \
	product="$(IOS_HOST)/$$name.app"; bundle="$$stage/$$name.app"; \
	mkdir "$$bundle"; \
	cp "$(IOS_HOST)/executable" "$$bundle/$$name"; \
	cp "$(IOS_PLAN)" "$$bundle/hello.plan"; \
	cp "$$plist" "$$bundle/Info.plist"; \
	if test "$(IOS_PROFILE)" = frame; then \
	    plutil -replace UIApplicationSceneManifest.UISceneConfigurations.UIWindowSceneSessionRoleApplication.0.UISceneDelegateClassName \
	        -string "$(IOS_MODULE).SceneDelegate" "$$bundle/Info.plist"; \
	fi; \
	minimum=$$(xcrun vtool -show-build "$$bundle/$$name" | awk -v sdk="$(IOS_SDK)" \
	    '$$1 == "platform" { platform = $$2 } $$1 == "minos" { min = $$2; count++ } \
	     END { expected = sdk == "iphoneos" ? "IOS" : "IOSSIMULATOR"; \
	           if (platform != expected || count != 1) exit 1; print min }') || \
	    { echo 'Expected a single deployment target matching $(IOS_SDK)' >&2; exit 1; }; \
	if test "$(IOS_SDK)" = iphoneos; then \
	    sdk=$$(xcrun --sdk iphoneos --show-sdk-version); \
	    build=$$(xcrun --sdk iphoneos --show-sdk-build-version); \
	    tools=$$(xcodebuild -version); \
	    xcode=$$(printf '%s\n' "$$tools" | awk '/^Xcode / { split($$2,v,"[.]"); printf "%02d%d%d",v[1],v[2],v[3] }'); \
	    xcode_build=$$(printf '%s\n' "$$tools" | awk '/^Build version / { print $$3 }'); \
	    test -n "$$xcode" && test -n "$$xcode_build" || exit 1; \
	    plutil -replace LSRequiresIPhoneOS -bool true "$$bundle/Info.plist"; \
	    plutil -replace CFBundleSupportedPlatforms -json '["iPhoneOS"]' "$$bundle/Info.plist"; \
	    plutil -replace DTSDKName -string "iphoneos$$sdk" "$$bundle/Info.plist"; \
	    plutil -replace DTSDKBuild -string "$$build" "$$bundle/Info.plist"; \
	    plutil -replace DTPlatformName -string iphoneos "$$bundle/Info.plist"; \
	    plutil -replace DTPlatformVersion -string "$$sdk" "$$bundle/Info.plist"; \
	    plutil -replace DTXcode -string "$$xcode" "$$bundle/Info.plist"; \
	    plutil -replace DTXcodeBuild -string "$$xcode_build" "$$bundle/Info.plist"; \
	fi; \
	plutil -replace MinimumOSVersion -string "$$minimum" "$$bundle/Info.plist"; \
	$(ios_catalogue); \
	if test -f "$(IOS_SOURCE)/PrivacyInfo.xcprivacy"; then cp "$(IOS_SOURCE)/PrivacyInfo.xcprivacy" "$$bundle/"; fi; \
	if test -d "$(IOS_SOURCE)/assets"; then cp -R "$(IOS_SOURCE)/assets" "$$bundle/"; fi; \
	"$(EXACT_C)" mobile ios-images "$(IOS_SOURCE)" "$$bundle"; \
	if test -d "$(IOS_SOURCE)/haptics"; then cp -R "$(IOS_SOURCE)/haptics" "$$bundle/"; fi; \
	streams=$$("$(EXACT_C)" mobile event-streams "$(IOS_PLAN)" "$(IOS_SOURCE)"); \
	"$(EXACT_C)" mobile gen-launch-exls "$(IOS_PLAN)" "$$bundle/launch.exls" "$$streams" >/dev/null; \
	"$(EXACT_C)" mobile bake-vectors-ios "$(IOS_PLAN)" "$$bundle/vectors.bin" >/dev/null; \
	case "$(IOS_PROFILE)" in \
	    apple-list) "$(EXACT_C)" mobile list-fixtures "$(IOS_SOURCE)" "$$bundle/fixtures.json" ;; \
	    notes) printf '[]' > "$$bundle/fixtures.json" ;; \
	esac; \
	if test -n "$(strip $(IOS_PROVIDERS))"; then cp "$(IOS_HOST)/ExactModules.json" "$$bundle/"; fi; \
	for sdk in $(IOS_EMBED_FRAMEWORKS); do \
	    framework="$$bundle/Frameworks/$$sdk.framework"; \
	    mkdir -p "$$bundle/Frameworks"; \
	    ditto "$(IOS_VENDOR_PATH)/$$sdk.framework" "$$framework"; \
	    rm -rf "$$framework/Headers" "$$framework/PrivateHeaders" "$$framework/Modules"; \
	    codesign --force --sign - --timestamp=none "$$framework"; \
	done; \
	codesign --force --sign - --timestamp=none "$$bundle"; \
	codesign --verify --deep --strict "$$bundle"; \
	if test -e "$$product" || test -L "$$product"; then \
	    test ! -L "$$product" && test -f "$$product/hello.plan" && test -f "$$product/Info.plist" || \
	        { echo "Unexpected output at $$product" >&2; exit 1; }; \
	    trap - EXIT; mv "$$product" "$$stage/previous"; \
	fi; \
	if ! mv "$$bundle" "$$product"; then \
	    if test -d "$$stage/previous"; then mv "$$stage/previous" "$$product"; fi; \
	    exit 1; \
	fi; \
	trap - EXIT; rm -rf "$$stage"
