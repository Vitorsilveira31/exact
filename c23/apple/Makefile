# The parent makefile generates ../build/app.h before selecting a destination.
.PHONY: macos ios ios-device package
macos ios ios-device:
	$(MAKE) destination=$@ package

BUNDLE_ID ?= org.exact.c23
CSTD ?= c23
ARCH ?= $(shell uname -m)
out := ../build/$(destination)
app := $(out)/ExactC23.app
info := $(app)/Info.plist
bin := $(app)/ExactC23

ifeq ($(destination),macos)
sdk := macosx
triple := $(ARCH)-apple-macosx14.0
framework := AppKit
info := $(app)/Contents/Info.plist
bin := $(app)/Contents/MacOS/ExactC23
platform := "LSMinimumSystemVersion":"14.0","CFBundleSupportedPlatforms":["MacOSX"],"NSPrincipalClass":"NSApplication"
else
framework := UIKit
ifeq ($(destination),ios-device)
sdk := iphoneos
triple := arm64-apple-ios17.0
family := iPhoneOS
else
sdk := iphonesimulator
triple := $(ARCH)-apple-ios17.0-simulator
family := iPhoneSimulator
endif
platform := "MinimumOSVersion":"17.0","CFBundleSupportedPlatforms":["$(family)"],"DTPlatformName":"$(sdk)", \
	"UIDeviceFamily":[1,2],"UILaunchScreen":{},"UIApplicationSceneManifest":{"UIApplicationSupportsMultipleScenes":false}
endif

compiler = xcrun --sdk $(sdk) clang -target $(triple) -I.. -I../build -Wall -Wextra -Oz

features := $(shell sed -nE 's/^\#define (EX_HTTP_SOURCES|EX_STORM|EX_LOCAL_CHAT|EX_LOCAL_ONLY|EX_TIMERS|EX_PERSIST) [0-9]+$$/\1/p' ../build/app.h)
ifneq ($(filter EX_HTTP_SOURCES EX_STORM,$(features)),)
apple_flags += -DEX_HTTP_HOST
transport := ,"NSAppTransportSecurity":{"NSExceptionDomains":{"127.0.0.1":{"NSExceptionAllowsInsecureHTTPLoads":true}}}
endif
apple_flags += $(addsuffix _HOST,$(addprefix -D,$(filter EX_LOCAL_CHAT EX_LOCAL_ONLY EX_TIMERS EX_PERSIST,$(features))))

$(out)/core.o: ../exact.c ../decimal.h ../parse-number.h ../persist.h ../releases.h ../report.h ../terminal.h ../local-chat.h ../chat-history.h ../chat-events.h ../playlist.h ../sdui.h ../sdui-data.h ../fieldbook.h ../fieldbook-events.h ../files.h ../files-events.h ../sheet.h ../sheet-events.h ../shop.h ../shop-events.h ../caltrain.h ../caltrain-events.h ../duo.h ../duo-events.h ../stock.h ../record-arrays.h ../exact.h ../navigation.h ../sources.h ../json.h ../forma.h ../presentation.h ../providers.h ../provider-events.h ../coins.h ../results.h ../layout.h ../device.h ../video.h ../cards.h ../row-templates.h ../feed.h ../stream.h ../geometry.h ../exclusions.h ../fences.h ../fence-events.h ../activities.h ../live-events.h ../storm.h ../storm-http.h ../services.h ../service-events.h ../component-events.h ../platform.h ../effects.h ../history.h ../live-store.h ../live-socket.h ../store-events.h ../shared.h ../capture.h ../capture-events.h ../reflow.h ../reflow-font.h ../reflow-prose.h ../reflow-cards.h ../reflow-columns.h ../build/app.h Makefile
	mkdir -p $(@D)
	$(compiler) -std=$(CSTD) -c $< -o $@

$(out)/apple.o: main.m http.h ../desktop/native-http.h ../exact.h ../build/app.h Makefile
	mkdir -p $(@D)
	$(compiler) $(apple_flags) -fobjc-arc -c $< -o $@

$(bin): $(out)/core.o $(out)/apple.o
	mkdir -p $(@D)
	$(compiler) $^ -framework $(framework) -framework Foundation -Wl,-dead_strip -o $@

metadata = {"CFBundleName":"ExactC23","CFBundleExecutable":"ExactC23", \
	"CFBundlePackageType":"APPL","CFBundleIdentifier":"$(BUNDLE_ID)", \
	"CFBundleVersion":"1","CFBundleShortVersionString":"0.1",$(platform)$(transport)}

package: $(bin)
	printf '%s\n' '$(metadata)' | plutil -convert xml1 -o $(info) -
	plutil -lint $(info)
ifneq ($(destination),ios-device)
	codesign --force --sign - $(app)
	codesign --verify --strict $(app)
endif
