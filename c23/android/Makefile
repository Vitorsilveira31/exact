.DEFAULT_GOAL := apk
# Build only the selected ABI. A Contract edit relinks libexact.so and the APK.
ABI ?= arm64-v8a
SDK_PLATFORM ?= android-35
BUILD_TOOLS ?= 35.0.0
BUN ?= bun
tools := $(ANDROID_HOME)/build-tools/$(BUILD_TOOLS)
platform := $(ANDROID_HOME)/platforms/$(SDK_PLATFORM)/android.jar
host := $(shell uname -s | tr A-Z a-z)-x86_64
ifeq ($(ABI),arm64-v8a)
target := aarch64-linux-android
else ifeq ($(ABI),x86_64)
target := x86_64-linux-android
else
$(error Set ABI to arm64-v8a or x86_64)
endif
clang := $(ANDROID_NDK_HOME)/toolchains/llvm/prebuilt/$(host)/bin/$(target)30-clang
sources := $(filter-out ExactApplication.java,$(wildcard *.java))
# Duo Lab expands to thousands of nodes. Keep its Android build responsive
# by skipping costly LLVM optimization of the generated render functions.
NDK_OPT ?= $(if $(shell grep -s '^.define EX_DUO ' ../build/app.h),-O0,-Oz)
out := ../build/android
lib := $(out)/lib/$(ABI)/libexact.so

# Separate bytecode directories prevent a previous Stocktake build from
# leaving scanner classes or ZXing in the next app's APK.
java := $(out)/java
classpath := $(platform)
ifneq ($(shell grep -s '^.define EX_SHEET ' ../build/app.h),)
worksheet := $(out)/sheet-assets/sheet.js
assets := -A $(out)/sheet-assets
$(worksheet): ../sheet.mjs ../../apps/sheet/app.ts ../../apps/sheet/Stock.tsv
	mkdir -p $(@D)
	"$(BUN)" ../sheet.mjs "$@"
endif
ifneq ($(shell grep -s '^.define EX_STOCK ' ../build/app.h),)
java := $(out)/java-stock
ZXING ?= ../../apps/stocktake/modules/labels/android/core-3.5.3.jar
zxing_sha := 8d8064c1636fdaef7189dd9055c7d59950a8940a12f2293956446ec3c109fd82
sources += $(wildcard stock/*.java)
classpath := $(platform):$(ZXING)
extra := $(ZXING)
.PHONY: check-zxing
check-zxing:
	@echo "$(zxing_sha)  $(ZXING)" | shasum -a 256 -c -
$(java)/dev_exact_c23_Native.h: $(ZXING) | check-zxing
endif

.PHONY: apk
apk: $(out)/$(ABI)/exact.apk

# Changing the optimization level alone must also relink an existing APK.
ndkflags := $(out)/$(ABI)/ndk-flags
.PHONY: check-flags
$(ndkflags): check-flags
	@mkdir -p $(@D)
	@if ! printf '%s\n' '$(NDK_OPT)' | cmp -s - $@; then printf '%s\n' '$(NDK_OPT)' > $@; fi
$(lib): $(ndkflags) ../logical-box.h ../worker.h ../surfaces.h

# A replacement source can have an older timestamp. Share the selected
# implementation between javac and the manifest, including the default.
APPLICATION_SOURCE ?=
export APPLICATION_SOURCE
selection := $(out)/application-selection
.PHONY: check-application
$(selection): check-application
	@mkdir -p $(@D)
	@set -e; selected=default; \
	if test -n "$$APPLICATION_SOURCE"; then \
		case "$$APPLICATION_SOURCE" in /ExactApplication.java|/*/ExactApplication.java) ;; \
			*) echo 'APPLICATION_SOURCE must be an absolute path to ExactApplication.java' >&2; exit 2 ;; esac; \
		test -f "$$APPLICATION_SOURCE" || { echo "Missing $$APPLICATION_SOURCE" >&2; exit 2; }; \
		selected=$$(shasum -a 256 "$$APPLICATION_SOURCE"); \
	fi; \
	if ! printf '%s\n' "$$selected" | cmp -s - "$@"; then printf '%s\n' "$$selected" > "$@"; fi

.DELETE_ON_ERROR:
$(java)/dev_exact_c23_Native.h: $(sources) Makefile
	mkdir -p $(java)/classes
	find $(java)/classes -type f -name '*.class' -delete
	javac --release 11 -proc:none -encoding UTF-8 -cp "$(classpath)" -d $(java)/classes -h $(java) $(sources)
	touch $@

# Changing only the application keeps the host classes and JNI library.
ifneq ($(APPLICATION_SOURCE),)
application_classes := $(java)/application/dev/exact/c23/*.class
endif
$(java)/classes.dex: $(java)/dev_exact_c23_Native.h $(selection)
	mkdir -p $(java)/application
	find $(java)/application -type f -name '*.class' -delete
ifneq ($(APPLICATION_SOURCE),)
	# Check the public constructor and superclass outside the DEX package.
	printf '%s\n' 'class ApplicationCheck { android.app.Application app = new dev.exact.c23.ExactApplication(); }' > $(java)/application/ApplicationCheck.java
	javac --release 11 -proc:none -encoding UTF-8 -cp "$(classpath):$(java)/classes" -d $(java)/application \
		"$$APPLICATION_SOURCE" $(java)/application/ApplicationCheck.java
endif
	"$(tools)/d8" --lib "$(platform)" --min-api 30 --output $(java) $(java)/classes/dev/exact/c23/*.class $(application_classes) $(extra)

$(lib): bridge.c ../decimal.h ../parse-number.h ../persist.h ../duo.h ../duo-events.h ../caltrain.h ../caltrain-events.h ../shop.h ../shop-events.h ../sheet.h ../sheet-events.h ../files.h ../files-events.h ../fieldbook.h ../fieldbook-events.h ../sdui.h ../sdui-data.h ../playlist.h ../chat-history.h ../chat-events.h ../local-chat.h ../terminal.h ../report.h ../stock.h ../releases.h ../exact.c ../record-arrays.h ../exact.h ../navigation.h ../sources.h ../json.h ../forma.h ../presentation.h ../providers.h ../provider-events.h ../coins.h ../results.h ../layout.h ../device.h ../video.h ../cards.h ../row-templates.h ../feed.h ../stream.h ../geometry.h ../exclusions.h ../fences.h ../fence-events.h ../activities.h ../live-events.h ../storm.h ../storm-http.h ../services.h ../service-events.h ../component-events.h ../platform.h ../effects.h ../history.h ../live-store.h ../live-socket.h ../store-events.h ../shared.h ../capture.h ../capture-events.h ../reflow.h ../reflow-font.h ../reflow-prose.h ../reflow-cards.h ../reflow-columns.h ../build/app.h $(java)/dev_exact_c23_Native.h
	mkdir -p $(@D)
	"$(clang)" -std=c23 -Wall -Wextra $(NDK_OPT) -fPIC -fvisibility=hidden -shared -s \
		-Wl,-z,max-page-size=16384,--no-undefined -I.. -I../build -I$(java) bridge.c ../exact.c -o $@ -lm

$(out)/debug.keystore:
	mkdir -p $(out)
	keytool -genkeypair -keystore $@ -keyalg RSA -keysize 2048 -validity 3650 \
		-alias androiddebugkey -storepass android -keypass android -dname "CN=Android Debug"

# Keep offline apps free of network permissions.
$(out)/AndroidManifest.xml: AndroidManifest.xml ../build/app.h Makefile $(selection)
	mkdir -p $(@D)
	@if grep -Eq '^#define (EX_HTTP_SOURCES|EX_REMOTE_VIDEO|EX_STREAMS|EX_STORM|EX_MAP|EX_LIVE_SOCKET|EX_SENTRY|EX_VIEWER) ' ../build/app.h; then \
		sed '/<application /i\    <uses-permission android:name="android.permission.INTERNET" />' $< > $@; \
	else cp $< $@; fi
ifneq ($(APPLICATION_SOURCE),)
	sed 's/<application /<application android:name="dev.exact.c23.ExactApplication" /' $@ > $@.app
	mv $@.app $@
endif
	@if grep -q '^#define EX_SHEET ' ../build/app.h; then \
		sed -i '/<\/activity>/i\            <intent-filter>\n                <action android:name="android.intent.action.VIEW" />\n                <category android:name="android.intent.category.DEFAULT" />\n                <data android:scheme="content" android:mimeType="text/csv" />\n                <data android:scheme="content" android:mimeType="text/tab-separated-values" />\n            </intent-filter>' $@; \
	fi
	@if grep -Eq '^#define (EX_STOCK|EX_FRAME) ' ../build/app.h; then \
		sed -i '/<application /i\    <uses-permission android:name="android.permission.CAMERA" />\n    <uses-feature android:name="android.hardware.camera" android:required="false" />' $@; \
	fi
	@if grep -Eq '^#define (EX_GEO|EX_FENCES) ' ../build/app.h; then \
		sed -i '/<application /i\    <uses-permission android:name="android.permission.ACCESS_COARSE_LOCATION" />\n    <uses-permission android:name="android.permission.ACCESS_FINE_LOCATION" />' $@; \
	fi
	@if grep -q '^#define EX_FENCES ' ../build/app.h; then \
		sed -i '/<application /i\    <uses-permission android:name="android.permission.ACCESS_BACKGROUND_LOCATION" />\n    <uses-permission android:name="android.permission.POST_NOTIFICATIONS" />' $@; \
		sed -i '/<activity /i\        <receiver android:name=".Fences" android:exported="false" />' $@; \
	fi
	@if grep -q '^#define EX_ACTIVITIES ' ../build/app.h; then \
		sed -i '/<application /i\    <uses-permission android:name="android.permission.POST_NOTIFICATIONS" />' $@; \
	fi
	@if grep -q '^#define EX_CONTACTS ' ../build/app.h; then \
		sed -i '/<application /i\    <uses-permission android:name="android.permission.READ_CONTACTS" />\n    <uses-permission android:name="android.permission.READ_CALENDAR" />\n    <uses-permission android:name="android.permission.WRITE_CALENDAR" />' $@; \
	fi

$(out)/$(ABI)/exact.apk: $(lib) $(java)/classes.dex $(out)/debug.keystore $(out)/AndroidManifest.xml $(worksheet)
	mkdir -p $(@D)
	"$(tools)/aapt2" link -I "$(platform)" --manifest $(out)/AndroidManifest.xml $(assets) -o $(@D)/base.apk
	cp $(java)/classes.dex $(out)/classes.dex
	cd $(out) && zip -q -0 $(ABI)/base.apk classes.dex lib/$(ABI)/libexact.so
	"$(tools)/zipalign" -f -P 16 4 $(@D)/base.apk $(@D)/aligned.apk
	"$(tools)/apksigner" sign --ks $(out)/debug.keystore --ks-pass pass:android --out $@ $(@D)/aligned.apk
	"$(tools)/apksigner" verify $@
