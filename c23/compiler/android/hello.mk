# Hello uses the hybrid host's literal text profile and its release packager.
ANDROID_APK := $(OUT)/apk
ANDROID_HYBRID := ../../android/hybrid
ANDROID_KT := $(ANDROID_HYBRID)/app/src/main/java/exact/android
ANDROID_KOTLIN := $(filter-out $(addprefix $(ANDROID_KT)/,GestureController.kt InputEditText.kt Tier2Shaper.kt),$(wildcard $(ANDROID_KT)/*.kt)) \
                  $(ANDROID_KT)/gestures/GestureControllerStub.kt $(ANDROID_KT)/fields/InputEditTextStub.kt
ANDROID_TOOL ?=
ANDROID_BUILD_TOOLS ?= $(shell ls -d "$(ANDROID_SDK)"/build-tools/* | sort -V | tail -1)
ANDROID_JAR ?= $(shell ls -d "$(ANDROID_SDK)"/platforms/android-* | sort -V | tail -1)/android.jar
R8_JAR ?= $(ANDROID_BUILD_TOOLS)/lib/d8.jar
ANDROID_HELLO := ../../apps/hello

.PHONY: android-hello
android-hello: $(ANDROID_APK)/Hello.apk

# A caller may select the Rust packager for comparison.
define android_tools
export ANDROID_BUILD_TOOLS="$(abspath $(ANDROID_BUILD_TOOLS))" ANDROID_NDK="$(abspath $(ANDROID_NDK))" \
       NDK_BIN="$(abspath $(NDK_BIN))"; \
host_tool() ( tool=$$1; shift; case "$$tool" in \
    exact-android-tool) exec $(if $(strip $(ANDROID_TOOL)),"$(abspath $(ANDROID_TOOL))","$(abspath $(EXACT_C))" mobile) "$$@" ;; \
    exact-core-link) exec $(if $(strip $(ANDROID_CORE_LINK)),"$(abspath $(ANDROID_CORE_LINK))","$(abspath $(EXACT_C))" select) "$$@" ;; \
    *) echo "Unexpected host tool $$tool" >&2; exit 1 ;; esac )
endef

$(ANDROID_APK)/classes.dex: $(ANDROID_KOTLIN) $(ANDROID_HYBRID)/app/proguard-rules.pro \
                           $(ANDROID_HYBRID)/compile/compile-only.txt $(ANDROID_HYBRID)/kotlin.sh \
                           $(ANDROID_HYBRID)/host-products.sh android/hello.mk
	@mkdir -p $(@D)
	@set -eu; root="$(abspath ../..)"; \
	stage=$$(mktemp -d "$(abspath $(@D))/.classes.XXXXXX"); \
	trap 'rm -rf "$$stage"' EXIT; \
	. "$(ANDROID_HYBRID)/kotlin.sh"; require_kotlin; \
	. "$(ANDROID_HYBRID)/host-products.sh"; \
	mkdir "$$stage/classes" "$$stage/dex"; \
	compile_kotlin java -classpath "$(ANDROID_JAR):$$kotlin_stdlib" -d "$$stage/classes" $(ANDROID_KOTLIN); \
	has_image_sizes=0 has_frames=0 has_field_commands=0 has_list_reveals=0 has_placement=0 has_native_views=0; \
	omit_compile_only; \
	(cd "$$stage/classes" && zip -q -r "$$stage/app-classes.jar" .); \
	java -cp "$(R8_JAR)" com.android.tools.r8.R8 --release --min-api 29 --lib "$(ANDROID_JAR)" \
		--pg-conf "$(ANDROID_HYBRID)/app/proguard-rules.pro" --output "$$stage/dex" \
		"$$stage/app-classes.jar" "$$kotlin_stdlib"; \
	mv "$$stage/dex/classes.dex" "$@"

$(ANDROID_APK)/Hello.apk: $(OUT)/hello-android.plan $(ANDROID_APK)/classes.dex $(DIR)/libexact_android.so \
                         $(ANDROID_HELLO)/app.json $(ANDROID_HYBRID)/app/src/main/AndroidManifest.xml \
                         $(ANDROID_HYBRID)/package-apk.sh $(ANDROID_HYBRID)/delivery.sh $(EXACT_C) android/hello.mk
	@set -eu; exec 3>&1; root="$(abspath ../..)"; export EXACT_ROOT="$$root"; \
	storage="$(abspath $(@D))"; out_apk="$(abspath $@)"; app_dir="$(abspath $(ANDROID_HELLO))"; \
	stage=$$(mktemp -d "$$storage/.package.XXXXXX"); \
	trap 'rm -rf "$$stage"' EXIT; \
	nv_stage="$$stage/providers"; \
	mkdir -p "$$stage/assets" "$$stage/dex" "$$stage/unstripped" "$$stage/lib/arm64-v8a"; \
	cp "$(OUT)/hello-android.plan" "$$stage/assets/app.plan"; cp "$(ANDROID_APK)/classes.dex" "$$stage/dex/"; \
	cp "$(DIR)/libexact_android.so" "$$stage/unstripped/"; \
	"$(NDK_BIN)/llvm-strip" --strip-all -o "$$stage/lib/arm64-v8a/libexact_android.so" "$$stage/unstripped/libexact_android.so"; \
	build_tools="$(ANDROID_BUILD_TOOLS)" android_jar="$(ANDROID_JAR)"; \
	$(android_tools); \
	"$(EXACT_C)" mobile hybrid-manifest "$$app_dir" apk > "$$stage/settings"; \
	IFS=: read -r pkg version_code version_name app_name < "$$stage/settings"; \
	. "$(ANDROID_HYBRID)/delivery.sh"; \
	api_level=29 profile=release dev_host=0 has_native_views=0 has_colour_roles=0; \
	has_background_playback=0 has_media_artwork=0 has_images=0 has_video=0 has_audio=0 has_fonts=0 has_sounds=0; \
	allow_cleartext=0 world_game= play_input= pkg_override= export_kit=; \
	. "$(ANDROID_HYBRID)/package-apk.sh"

include android/app.mk
