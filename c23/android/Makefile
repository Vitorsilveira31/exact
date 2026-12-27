# Build only the selected ABI. A Contract edit relinks libexact.so and the APK.
ABI ?= arm64-v8a
SDK_PLATFORM ?= android-35
BUILD_TOOLS ?= 35.0.0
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
out := ../build/android
lib := $(out)/lib/$(ABI)/libexact.so

.PHONY: apk
apk: $(out)/$(ABI)/exact.apk

$(out)/dev_exact_c23_Native.h: Main.java Native.java Material.java Forma.java Orientation.java LocationProvider.java Charts.java Motion.java Svg.java SvgEffects.java VariableType.java Player.java Lists.java Streams.java TextFlow.java Fences.java Activities.java Storm.java People.java MapView.java Surfaces.java History.java Store.java Tour.java Shared.java CanvasGallery.java Reflow.java Makefile
	mkdir -p $(out)/classes
	javac --release 11 -cp "$(platform)" -d $(out)/classes -h $(out) Main.java Native.java Material.java Forma.java Orientation.java LocationProvider.java Charts.java Motion.java Svg.java SvgEffects.java VariableType.java Player.java Lists.java Streams.java TextFlow.java Fences.java Activities.java Storm.java People.java MapView.java Surfaces.java History.java Store.java Tour.java Shared.java CanvasGallery.java Reflow.java

$(out)/classes.dex: $(out)/dev_exact_c23_Native.h
	"$(tools)/d8" --lib "$(platform)" --min-api 30 --output $(out) $(out)/classes/dev/exact/c23/*.class

$(lib): bridge.c ../exact.c ../exact.h ../navigation.h ../sources.h ../json.h ../forma.h ../presentation.h ../providers.h ../provider-events.h ../coins.h ../results.h ../layout.h ../device.h ../video.h ../cards.h ../row-templates.h ../feed.h ../stream.h ../geometry.h ../exclusions.h ../fences.h ../fence-events.h ../activities.h ../live-events.h ../storm.h ../storm-http.h ../services.h ../service-events.h ../component-events.h ../platform.h ../effects.h ../history.h ../live-store.h ../live-socket.h ../store-events.h ../shared.h ../capture.h ../capture-events.h ../reflow.h ../reflow-font.h ../reflow-prose.h ../reflow-cards.h ../reflow-columns.h ../build/app.h $(out)/dev_exact_c23_Native.h
	mkdir -p $(@D)
	"$(clang)" -std=c23 -Wall -Wextra -Oz -fPIC -fvisibility=hidden -shared -s \
		-Wl,-z,max-page-size=16384,--no-undefined -I.. -I../build -I$(out) bridge.c ../exact.c -o $@ -lm

$(out)/debug.keystore:
	mkdir -p $(out)
	keytool -genkeypair -keystore $@ -keyalg RSA -keysize 2048 -validity 3650 \
		-alias androiddebugkey -storepass android -keypass android -dname "CN=Android Debug"

# Keep offline apps free of network permissions.
$(out)/AndroidManifest.xml: AndroidManifest.xml ../build/app.h Makefile
	mkdir -p $(@D)
	@if grep -Eq '^#define (EX_SOURCES|EX_REMOTE_VIDEO|EX_STREAMS|EX_STORM|EX_MAP|EX_LIVE_SOCKET) ' ../build/app.h; then \
		sed '/<application /i\    <uses-permission android:name="android.permission.INTERNET" />' $< > $@; \
	else cp $< $@; fi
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

$(out)/$(ABI)/exact.apk: $(lib) $(out)/classes.dex $(out)/debug.keystore $(out)/AndroidManifest.xml
	mkdir -p $(@D)
	"$(tools)/aapt2" link -I "$(platform)" --manifest $(out)/AndroidManifest.xml -o $(@D)/base.apk
	cd $(out) && zip -q -0 $(ABI)/base.apk classes.dex lib/$(ABI)/libexact.so
	"$(tools)/zipalign" -f -P 16 4 $(@D)/base.apk $(@D)/aligned.apk
	"$(tools)/apksigner" sign --ks $(out)/debug.keystore --ks-pass pass:android --out $@ $(@D)/aligned.apk
	"$(tools)/apksigner" verify $@
