# The parent makefile generates app.h in the destination directory.
.PHONY: package

BUNDLE_ID ?= org.exact.c23
CSTD ?= c23
ARCH ?= $(shell uname -m)
out ?= ../build/$(destination)
app := $(out)/ExactC23.app
info := $(app)/Info.plist
bin := $(app)/ExactC23

ifeq ($(destination),macos)
sdk := macosx
triple := $(ARCH)-apple-macosx14.0
framework := AppKit -framework QuartzCore
info := $(app)/Contents/Info.plist
bin := $(app)/Contents/MacOS/ExactC23
platform := "LSMinimumSystemVersion":"14.0","CFBundleSupportedPlatforms":["MacOSX"],"NSPrincipalClass":"NSApplication"
else
framework := UIKit -framework CoreGraphics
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

compiler = xcrun --sdk $(sdk) clang -target $(triple) -I.. -I$(out) -Wall -Wextra -Oz

features := $(shell sed -nE 's/^\#define (EX_HTTP_SOURCES|EX_STORM|EX_LOCAL_CHAT|EX_LOCAL_ONLY|EX_TIMERS|EX_PERSIST) [0-9]+$$/\1/p' $(out)/app.h)
styles := $(shell sed -nE 's/^.*=\(Style\)\{"([a-zA-Z-]+)",.*/\1/p' $(out)/app.h)
ifneq ($(strip $(filter background-color,$(styles)) $(shell grep -m1 -o '\.inset=1;' $(out)/app.h)),)
apple_flags += -DEX_APPLE_SURFACES
endif
ifneq ($(shell grep -m1 '^styles0\[.*"max-width"' $(out)/app.h),)
apple_flags += -DEX_APPLE_ROOT_LIMIT
ifeq ($(filter -DEX_APPLE_SURFACES,$(apple_flags)),)
apple_flags += -DEX_APPLE_SURFACES
endif
endif
ifneq ($(shell grep -m1 -o '\.kind=4,' $(out)/app.h),)
apple_flags += -DEX_APPLE_FIELDS
endif
ifneq ($(filter justify-content,$(styles)),)
apple_flags += -DEX_APPLE_JUSTIFY
endif
ifneq ($(filter flex-direction,$(styles)),)
apple_flags += -DEX_APPLE_DIRECTION
endif
ifneq ($(filter gesture,$(styles)),)
apple_flags += -DEX_APPLE_GESTURES
endif
ifneq ($(filter href,$(styles)),)
apple_flags += -DEX_APPLE_LINKS -DEX_APPLE_COLORS=1
endif
ifneq ($(filter font-family font-style,$(styles)),)
apple_flags += -DEX_APPLE_FACES -DEX_APPLE_TEXT=1
endif
ifneq ($(shell grep -m1 -o '\.svg=1;' $(out)/app.h),)
apple_flags += -DEX_APPLE_VECTORS
endif
ifneq ($(destination),macos)
ifneq ($(filter text-decoration-line text-decoration,$(styles)),)
apple_flags += -DEX_APPLE_DECORATIONS
endif
ifneq ($(filter -DEX_APPLE_VECTORS -DEX_APPLE_SURFACES,$(apple_flags)),)
framework += -framework QuartzCore
endif
endif
ifeq ($(destination),macos)
ifneq ($(shell grep -m1 -o '^\#define EX_VIEWER ' $(out)/app.h),)
framework += -framework ImageIO -framework AVFoundation -framework VideoToolbox -framework CoreMedia -framework CoreVideo
endif
ifneq ($(filter viewport-fit,$(styles)),)
apple_flags += -DEX_APPLE_WINDOW_FIT
endif
ifneq ($(shell grep -m1 -o '^\#define EX_SVG_ASSETS ' $(out)/app.h),)
apple_flags += -DEX_APPLE_SVG_ASSETS
endif
ifneq ($(filter listStyle,$(styles)),)
apple_flags += -DEX_APPLE_GROUPED
endif
ifneq ($(shell grep -m1 -o '\.tag="paragraph"' $(out)/app.h),)
apple_flags += -DEX_APPLE_INLINE_RUNS
ifeq ($(filter -DEX_APPLE_FACES,$(apple_flags)),)
apple_flags += -DEX_APPLE_FACES -DEX_APPLE_TEXT=1
endif
endif
ifneq ($(filter text-wrap,$(styles)),)
# Keep native labels for a literal auto, including octal-escaped strings.
# A computed wrap style can change to balance on a later frame.
ifneq ($(shell grep -F '{"text-wrap",' $(out)/app.h | grep -F -m1 -v -e '{"text-wrap","auto"}' -e '{"text-wrap","\141\165\164\157"}'),)
apple_flags += -DEX_APPLE_BALANCED_WRAP
endif
endif
paragraph := $(filter line-height letter-spacing text-decoration text-decoration-line text-overflow font-style white-space min-height line-clamp,$(styles))
ifneq ($(strip $(paragraph) $(filter -DEX_APPLE_INLINE_RUNS -DEX_APPLE_BALANCED_WRAP,$(apple_flags))),)
apple_flags += -DEX_APPLE_TYPOGRAPHY
endif
ifneq ($(shell grep -m1 -E -o '\.role="(tablist|radiogroup)"' $(out)/app.h),)
apple_flags += -DEX_APPLE_SEGMENTS
endif
ifneq ($(shell grep -m1 -o '\.tag="progress"' $(out)/app.h),)
apple_flags += -DEX_APPLE_PROGRESS
endif
ifneq ($(shell grep -m1 -o '\.nav_key=' $(out)/app.h),)
apple_flags += -DEX_APPLE_NAV
endif
endif
ifneq ($(filter appearance commandfor,$(styles)),)
apple_flags += -DEX_APPLE_BARE
endif
ifneq ($(filter scroll-snap-type,$(styles)),)
apple_flags += -DEX_APPLE_SNAP
endif
ifneq ($(filter EX_HTTP_SOURCES EX_STORM,$(features)),)
apple_flags += -DEX_HTTP_HOST
transport := ,"NSAppTransportSecurity":{"NSExceptionDomains":{"127.0.0.1":{"NSExceptionAllowsInsecureHTTPLoads":true}}}
endif
apple_flags += $(addsuffix _HOST,$(addprefix -D,$(filter EX_LOCAL_CHAT EX_LOCAL_ONLY EX_TIMERS EX_PERSIST,$(features))))

-include $(out)/core.d $(out)/apple.d

$(out)/core.o: ../exact.c $(out)/app.h Makefile
	$(compiler) -MMD -MP -std=$(CSTD) -c $< -o $@

$(out)/apple.o: main.m $(out)/app.h Makefile
	$(compiler) -MMD -MP $(apple_flags) -fobjc-arc -c $< -o $@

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
