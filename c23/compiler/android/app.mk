# Build a Contract app with the C engine and the Kotlin host chosen by its plan.
ANDROID_CORE_LINK ?=
ANDROID_APPS ?= ../../apps
ANDROID_JOBS ?= 2
# Set to 1 to let system Back select the first tab from a secondary tab root.
ANDROID_BACK_TO_FIRST_TAB ?= 0
# Local replay uses a separate APK. ANDROID_ORIGIN is the optional FROM=TO
# prefix pair read by ExactPreloadCache for preload and ordinary requests.
export ANDROID_ALLOW_CLEARTEXT ?= 0
ifneq ($(origin ANDROID_ORIGIN),undefined)
override ANDROID_ORIGIN := $(value ANDROID_ORIGIN)
export ANDROID_ORIGIN
endif
WORLD_C ?= $(if $(WORLD_ARCHIVE),0,$(if $(filter chronobounce vector-swarm plant-life,$(APP)),1,0))
# Sequential builds with identical engine switches can share the compiled objects.
ANDROID_PROFILE_DIR ?= $(OUT)/profiles/$(APP)
ifneq ($(strip $(WORLD_GAME)),)
include android/world.mk
endif
ifeq ($(EXACT_DELIVERY),1)
include android/delivery.mk
endif
ifneq ($(ANDROID_JNI_MAP),)
$(DIR)/libexact_android.so: $(ANDROID_JNI_MAP)
endif

# Caltrain links the six native queries registered by hybrid-caltrain.c.
ANDROID_CALTRAIN_DIR := $(OUT)/profiles/caltrain
ANDROID_CALTRAIN_FEATURES := CALTRAIN RUST_SOURCES ANDROID_CHILD_ORDER ANDROID_IMAGE_SIZES \
    ANDROID_SHORTCUTS APP_SCHEME BACK_FENCE CLOCK DYNAMIC_COLOURS FIELD_SCHEME MATERIAL_TYPE \
    SINGLE_LINE_INPUTS WALL_CLOCK

.PHONY: android-caltrain-lib
android-caltrain-lib:
	$(MAKE) PLATFORM=android DIR="$(ANDROID_CALTRAIN_DIR)" ANDROID_GESTURES=0 \
		CPPFLAGS="$(patsubst %,-DEXACT_%=1,$(ANDROID_CALTRAIN_FEATURES))" \
		"$(ANDROID_CALTRAIN_DIR)/libexact_android.so"

$(DIR)/libexact_sound.so: $(wildcard android/sound/*.c android/sound/*.h) android/app.mk
	@mkdir -p $(@D)
	$(CC) -std=c23 -ffp-contract=off -O2 -fPIC -fvisibility=hidden -shared \
		-Wl,--no-undefined,-z,max-page-size=16384,-soname,libexact_sound.so \
		$(filter %.c,$^) -laaudio -lm -o $@

# The source and feature selections are still part of the hybrid builder. Reuse
# both sections verbatim and refuse a changed boundary before executing either.
define android_selections
awk '/^EXACT_EVENT_STREAMS=/{select=1; starts++} \
     /^if ! cmp -s "\$$stage\/jni\.map"/{select=0; ends++} \
     select {print} \
     END {if (starts != 1 || ends != 1 || select) exit 1}' "$$recipe" > "$$stage/features.sh"; \
awk '/^has_ibc=\$$app_ibc /{select=1; starts++} \
     /^\. .*\/package-apk\.sh"/{select=0; ends++} \
     select {print} \
     END {if (starts != 1 || ends != 1 || select) exit 1}' "$$recipe" > "$$stage/kotlin.sh"
endef

# The C engine uses one scene layout for every Android app. The remaining
# switches follow the same query results as the Kotlin sources.
define android_profile
stub_gestures=0; if test "$$gestures" = 0; then stub_gestures=1; fi; \
if test "$$has_dialogs" = 1; then has_route_sheets=1; fi; \
if test "$$field_length" = 1; then rustflags="$$rustflags --cfg exact_field_length"; fi; \
if test "$$viewport_scheme" = 1; then rustflags="$$rustflags --cfg exact_viewport_scheme"; fi; \
printf '%s\n' "$$rustflags $$cargo_feature_flags" | awk '{ \
    for (i=1; i<=NF; i++) { \
        if ($$i == "--cfg") {name=$$(++i)} \
        else if ($$i == "--features") {name="android_" $$(++i); gsub(/-/, "_", name)} \
        else continue; \
        if (name ~ /^exact_(android_canvas|native|typography|canvas_images|scene_admission|text_language|no_scene_colours)$$/) continue; \
        if (name !~ /^(exact|android)_[a-z0-9_]+$$/) exit 1; \
        print "-D" toupper(name) "=1" \
    }}' > "$$stage/switches"; \
if test "$$has_paragraphs" = 1; then printf '%s\n' "-DANDROID_TEXT_LANGUAGE=$$has_text_language" >> "$$stage/switches"; fi; \
if test "$$has_select$$has_toggles" != 00; then echo '-DCORE_ENGINE_FORM_CONTROLS=1' >> "$$stage/switches"; fi; \
if test "$$has_native_views$$has_local_calls" != 00; then \
	printf '%s\n' -DCORE_ENGINE_APP_MODULES=1 -DCORE_PLAN_APP_MODULES=1 -DCORE_REGIONS_APP_MODULES=1 >> "$$stage/switches"; \
fi; \
LC_ALL=C sort -u "$$stage/switches" | paste -sd ' ' - > "$$output/flags"; \
cp "$$stage/providers.meta" "$$stage/plan-queries" "$$stage/plan-flags" "$$output/"
endef

.PHONY: android-app
ANDROID_CONTRACTS = $(wildcard $(ANDROID_APPS)/*/app.contract)
ANDROID_NAMES = $(notdir $(patsubst %/,%,$(dir $(ANDROID_CONTRACTS))))
android-app: $(ANDROID_CORE_LINK) $(EXACT_C)
	@$(if $(and $(filter 1,$(words $(APP))),$(filter $(ANDROID_NAMES),$(APP))),:,echo 'Set APP to a directory name containing app.contract under ANDROID_APPS' >&2; exit 2)
	@$(if $(and $(filter 1,$(words $(ANDROID_BACK_TO_FIRST_TAB))),$(filter 0 1,$(ANDROID_BACK_TO_FIRST_TAB))),:,echo 'Set ANDROID_BACK_TO_FIRST_TAB to 0 or 1' >&2; exit 2)
	@set -eu; exec 3>&1; root="$(abspath ../..)"; export EXACT_ROOT="$$root"; \
	app_dir="$(abspath $(ANDROID_APPS)/$(APP))"; output="$(abspath $(OUT))/apps/$(APP)"; \
	storage="$(abspath $(ANDROID_APK))"; profile=release; out_apk="$$output/$(APP).apk"; \
	allow_cleartext="$$ANDROID_ALLOW_CLEARTEXT"; origin_set=0; \
	case "$$allow_cleartext" in \
		0) ;; \
		1) \
			if test "$${ANDROID_PROFILE:-local}" != local || test -n "$${ANDROID_PLAY_INPUT:-}"; then \
				echo "Release and Play builds do not allow local HTTP or origin rewrites" >&2; exit 2; \
			fi; \
			profile=local; out_apk="$$output/$(APP)-local.apk" ;; \
		*) echo "Set ANDROID_ALLOW_CLEARTEXT to 0 or 1" >&2; exit 2 ;; \
	esac; \
	if test "$${ANDROID_ORIGIN+x}" = x; then \
		if test "$$allow_cleartext" != 1; then \
			echo "ANDROID_ORIGIN requires ANDROID_ALLOW_CLEARTEXT=1 for local development" >&2; exit 2; \
		fi; \
		origin_from=$${ANDROID_ORIGIN%%=*}; origin_to=$${ANDROID_ORIGIN#*=}; \
		case "$$ANDROID_ORIGIN" in \
			*[[:space:][:cntrl:]]*) ;; \
			*=*) if test -n "$$origin_from" && test -n "$$origin_to"; then origin_set=1; fi ;; \
		esac; \
		if test "$$origin_set" != 1; then \
			echo "ANDROID_ORIGIN takes FROM=TO with two nonempty URL prefixes" >&2; exit 2; \
		fi; \
	fi; \
	mkdir -p "$$storage" "$$output"; \
	stage=$$(mktemp -d "$$output/.stage.XXXXXX"); trap 'rm -rf "$$stage"' EXIT; \
	mkdir -p "$$stage/assets" "$$stage/classes" "$$stage/dex" "$$stage/unstripped" "$$stage/lib/arm64-v8a"; \
	host_tmp=$${TMPDIR:-/tmp}; export TMPDIR="$$stage"; recipe="$$root/android/hybrid/build.sh"; \
	$(android_selections); \
	"$(EXACT_C)" plan android "$$app_dir/app.contract" "$$stage/assets/app.plan"; \
	if test "$$origin_set" = 1; then \
		printf '%s\n%s\n' "$$origin_from" "$$origin_to" > "$$stage/assets/exact-origin.txt"; \
	fi; \
	build_tools="$(ANDROID_BUILD_TOOLS)" android_jar="$(ANDROID_JAR)" r8_jar="$(R8_JAR)"; \
	ndk="$(ANDROID_NDK)" ndk_host="$(notdir $(patsubst %/,%,$(dir $(NDK_BIN))))"; \
	require_ndk() { test -x "$$clang" || { echo "Missing $$clang" >&2; exit 1; }; }; \
	require_build_tools() { test -x "$$build_tools/$$1"; }; \
	$(android_tools); \
	installed=0 use_core=1 world_game= play_input= pkg_override= export_kit=; \
	all_features=0 force_tier2=0 back_to_first_tab=$(ANDROID_BACK_TO_FIRST_TAB); \
	. "$(ANDROID_HYBRID)/kotlin.sh"; require_kotlin; \
	. "$(ANDROID_HYBRID)/delivery.sh"; \
	host_tool exact-android-tool hybrid-manifest "$$app_dir" apk > "$$stage/settings"; \
	IFS=: read -r pkg version_code version_name app_name < "$$stage/settings"; \
	host_tool exact-android-tool gen-world-table "$$app_dir" "$$stage/world-table" > "$$stage/world-table.meta"; \
	world_game=$$(sed -n 's/^world_stem=//p' "$$stage/world-table.meta"); \
	world_crate=$$(sed -n 's/^world_package=//p' "$$stage/world-table.meta"); \
	world_multi_touch=$$(sed -n 's/^world_multi_touch=//p' "$$stage/world-table.meta"); \
	set --; . "$$stage/features.sh"; \
	if test -f "$$nv_stage/src/RustModule.kt"; then echo "This app needs an app-owned Rust library." >&2; exit 1; fi; \
	streams=; if test "$$has_event_streams" = 1; then \
		streams="$$output/event-streams"; printf '%s' "$$EXACT_EVENT_STREAMS" > "$$streams"; \
	fi; \
	$(android_profile); \
	profile_dir="$(ANDROID_PROFILE_DIR)"; set -- "$$profile_dir/libexact_android.so"; \
	if test "$$has_sounds" = 1; then set -- "$$@" "$$profile_dir/libexact_sound.so"; fi; \
	if test "$$has_delivery" = 1; then set -- "$$@" "$$profile_dir/libexact_delivery.so"; fi; \
	use_game_baker=0; unset EXACT_GAME_BAKER; \
	if test -n "$$world_game"; then \
	    if test "$(WORLD_C)" = 1; then \
	        use_game_baker=1; \
	        export EXACT_SPIRV_VAL="$${EXACT_SPIRV_VAL:-$(abspath $(OUT))/spirv/build/tools/spirv-val}"; \
	        test -x "$$EXACT_SPIRV_VAL" || { echo "Missing $$EXACT_SPIRV_VAL" >&2; exit 1; }; \
	    else export CARGO_TARGET_DIR="$(abspath $(OUT))/world-cache"; fi; \
	    if test "$$use_game_baker" = 0 && test "$$(uname -s)" = Darwin; then \
	        if test -z "$${EXACT_METAL_TOOLCHAIN:-}"; then \
	            metallib=$$(TMPDIR="$$host_tmp" xcrun --sdk macosx --find metallib); \
	            EXACT_METAL_TOOLCHAIN=$${metallib%/*}; \
	        fi; \
	        if test -z "$${EXACT_METAL_SDK_MACOSX:-}"; then \
	            EXACT_METAL_SDK_MACOSX=$$(TMPDIR="$$host_tmp" xcrun --sdk macosx --show-sdk-path); \
	        fi; \
	        export EXACT_METAL_TOOLCHAIN EXACT_METAL_SDK_MACOSX; \
	        export CLANG_MODULE_CACHE_PATH="$${CLANG_MODULE_CACHE_PATH:-$(abspath $(OUT))/world-cache/clang}"; \
	    fi; \
		set -- "$$@" "$$profile_dir/libexact_surface.so"; \
	fi; \
	sed 's/global:/global: EXACT_*;/' "$$stage/jni.map" > "$$stage/exports"; \
	cmp -s "$$stage/exports" "$$output/jni.map" || mv "$$stage/exports" "$$output/jni.map"; \
	$(MAKE) -j$(ANDROID_JOBS) PLATFORM=android DIR="$$profile_dir" CPPFLAGS="$$(cat "$$output/flags")" \
		ANDROID_JNI_MAP="$$output/jni.map" LDFLAGS="$(LDFLAGS) -Wl,--version-script=$$output/jni.map" \
		WORLD_GAME="$$world_game" WORLD_CRATE="$$world_crate" WORLD_MULTI_TOUCH="$$world_multi_touch" \
		WORLD_STAGE="$$stage" WORLD_API="$$api_level" WORLD_C="$(WORLD_C)" \
		EXACT_DELIVERY="$$has_delivery" ANDROID_GESTURES="$$gestures" STREAM_ROWS="$$streams" "$$@"; \
	if test "$$use_game_baker" = 1; then export EXACT_GAME_BAKER="$$stage/game-baker"; fi; \
	for lib do \
		name=$${lib##*/}; \
		if test "$$name" != libexact_surface.so; then cp "$$lib" "$$stage/unstripped/"; fi; \
		"$(NDK_BIN)/llvm-strip" --strip-all -o "$$stage/lib/arm64-v8a/$$name" "$$stage/unstripped/$$name"; \
	done; \
	. "$$stage/kotlin.sh"; \
	. "$(ANDROID_HYBRID)/package-apk.sh"; \
	cp "$$stage/assets/app.plan" "$$stage/dex/classes.dex" "$$output/"
