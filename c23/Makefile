BUN ?= bun
APP ?= ../apps/hello/app.contract
CFLAGS ?= -Os -Wall -Wextra -std=c23
HOSTCC ?= $(CC)
WINCC ?= x86_64-w64-mingw32-gcc
WASMCC ?= clang
WASMFLAGS ?= --target=wasm32 -std=c23 -Oz -nostdlib -ffreestanding -Wl,--no-entry,--strip-all
.PHONY: all generate headless web linux windows macos ios ios-device android
all: headless

build:
	mkdir -p $@

RUNTIME = exact.c exact.h navigation.h sources.h json.h forma.h presentation.h providers.h provider-events.h coins.h results.h layout.h device.h video.h cards.h row-templates.h feed.h stream.h geometry.h exclusions.h fences.h fence-events.h activities.h live-events.h storm.h storm-http.h services.h service-events.h component-events.h platform.h effects.h history.h live-store.h live-socket.h store-events.h shared.h capture.h capture-events.h reflow.h reflow-font.h reflow-prose.h reflow-cards.h reflow-columns.h
build/contract: contract.c exact.h compile-routes.h compile-sources.h compile-view.h compile-forma.h compile-providers.h compile-animation.h compile-media.h compile-svg.h compile-mutations.h compile-device.h compile-video.h compile-modules.h compile-imports.h compile-activities.h compile-services.h compile-map.h compile-component-events.h compile-platform.h compile-indices.h compile-history.h compile-live-list.h compile-calls.h compile-reflow.h json.h | build
	$(HOSTCC) $(CFLAGS) contract.c -o $@

# APP may change to an older file. Keep the generated header's timestamp
# stable when the program is unchanged.
generate: build/contract
	build/contract "$(APP)" > build/app.new
	@if cmp -s build/app.new build/app.h; then $(RM) build/app.new; else mv build/app.new build/app.h; fi

build/app.h: generate
	@test -f $@

headless: build/exact
build/exact: $(RUNTIME) headless.c build/app.h
	$(CC) $(CFLAGS) -Ibuild exact.c headless.c -o $@ -lm

web: build/web/index.html build/web/host.js
.PHONY: web-file
web-file: build/exact.html
build/exact.html: build/web/index.html
	$(BUN) web/shell.mjs --inline > $@.new
	mv $@.new $@

build/web/index.html build/web/host.js &: build/web/app.wasm web/host.js web/lists.js web/streams.js web/services.js web/surfaces.js web/transcript.js web/store.js web/shared.js web/canvas.js ../apps/canvas-gallery/app.ts ../apps/canvas-gallery/fixtures.ts ../host/web/menu-rows.js ../host/web/navigation/popover.js ../host/web/navigation/layers.js ../packages/contacts/web/index.js ../packages/calendar/web/index.js ../packages/maps/web/index.js web/flow.js web/screens.js web/shell.mjs web/media.js ../host/web/media-glue.js \
                      ../host/web/symbol-geometry.js ../host/web/navigation/lists.js \
                      ../host/web/navigation/routes.js ../host/web/navigation/tab-bar.js \
                      ../host/web/navigation/page-scroll.js ../host/web/navigation/sheet-stack.js ../host/web/navigation/facts.js \
                      ../host/web/index.html ../host/web/look.mjs \
                      ../host/web/neutral.css ../host/web/scheme.js ../kernel/tables/schema.json \
                      ../host/web-js/page-style.mjs ../scripts/scheme-colours.mjs
	$(BUN) web/shell.mjs > build/web/index.new
	mv build/web/index.new build/web/index.html
build/web/app.wasm: $(RUNTIME) build/app.h
	mkdir -p build/web
	$(WASMCC) $(WASMFLAGS) -Ibuild exact.c -o $@

linux: build/exact-linux
build/exact-linux: desktop/linux.c desktop/gtk-theme.h desktop/gtk-listen.h desktop/gtk-charts.h desktop/gtk-motion.h desktop/gtk-svg.h desktop/gtk-type.h desktop/gtk-video.h desktop/gtk-lists.h desktop/gtk-stream.h desktop/gtk-flow.h desktop/gtk-map.h desktop/gtk-surfaces.h desktop/gtk-http.h desktop/gtk-history.h desktop/gtk-store.h desktop/gtk-tour.h desktop/gtk-fonts.h desktop/gtk-shared.h desktop/gtk-canvas.h desktop/gtk-reflow.h $(RUNTIME) build/app.h
	@set -e; http=''; if grep -Eq '^#define (EX_SOURCES|EX_STORM) ' build/app.h; then \
		http="-DEX_HTTP_HOST $$(pkg-config --cflags --libs libcurl)"; fi; \
	if grep -q '^#define EX_LISTEN ' build/app.h; then http="$$http -DEX_LISTEN_HOST"; fi; \
	if grep -q '^#define EX_IMAGES ' build/app.h; then \
		http="$$http -DEX_MOTION_HOST $$(pkg-config --cflags --libs libwebpdemux)"; fi; \
	if grep -q '^#define EX_REFLOW ' build/app.h; then http="$$http -DEX_REFLOW_HOST $$(pkg-config --cflags --libs fontconfig)"; \
	elif grep -q '^#define EX_CANVAS ' build/app.h; then http="$$http -DEX_CANVAS_HOST $$(pkg-config --cflags --libs fontconfig)"; \
	elif grep -q '^#define EX_TYPE_TOUR ' build/app.h; then http="$$http -DEX_TYPE_TOUR_HOST $$(pkg-config --cflags --libs fontconfig)"; \
	elif grep -q '^#define EX_FACES ' build/app.h; then http="$$http -DEX_TYPE_HOST $$(pkg-config --cflags --libs fontconfig)"; fi; \
	if grep -q '^#define EX_MAP ' build/app.h; then http="$$http -DEX_MAP_HOST $$(pkg-config --cflags --libs libcurl)"; fi; \
	if grep -q '^#define EX_FLOW ' build/app.h; then http="$$http -DEX_FLOW_HOST"; fi; \
	if grep -q '^#define EX_STREAMS ' build/app.h; then http="$$http -DEX_STREAM_HOST $$(pkg-config --cflags --libs libcurl)"; fi; \
	if grep -q '^#define EX_LIVE_LIST ' build/app.h; then http="$$http -DEX_LIVE_LIST_HOST -DEX_HISTORY_HOST $$(pkg-config --cflags --libs libcurl)"; fi; \
	if grep -q '^#define EX_HISTORY ' build/app.h; then http="$$http -DEX_HISTORY_HOST"; fi; \
	if grep -q '^#define EX_SHARED ' build/app.h; then http="$$http -DEX_SHARED_HOST"; \
	elif grep -q '^#define EX_EFFECTS ' build/app.h && ! grep -q '^#define EX_LIVE_LIST ' build/app.h; then http="$$http -DEX_SURFACES_HOST"; fi; \
	if grep -q '^#define EX_LISTS ' build/app.h; then http="$$http -DEX_LIST_HOST"; fi; \
	if grep -q '^#define EX_VIDEO ' build/app.h; then http="$$http -DEX_VIDEO_HOST"; fi; \
	$(CC) $(CFLAGS) -I. -Ibuild -o $@ desktop/linux.c exact.c $$(pkg-config --cflags --libs gtk+-3.0) $$http -lm

windows: build/exact-windows.exe
build/exact-windows.exe: desktop/windows.c $(RUNTIME) build/app.h
	$(WINCC) $(CFLAGS) -I. -Ibuild -o $@ desktop/windows.c exact.c -mwindows -lcomctl32 -lgdi32 -lm

macos ios ios-device: generate
	$(MAKE) -C apple $@

android: generate
	$(MAKE) -C android

CORPUS = ../semantics/corpus
CASES = counter actions/if-else actions/last-write-wins actions/let actions/params \
        actions/refused-taps actions/swap actions/input-change views/when-else \
        text/length text/trim text/templates text/concat text/search text/compare actions/else-if derives/chain \
        views/testid-dynamic components/props fns/basic fns/in-actions text/template-escapes text/controls \
        routes/tabs routes/verbs routes/fragment resources/module
.PHONY: test
test: build/contract
	@errors=0; for f in $(addprefix $(CORPUS)/,$(CASES)) tests/limits tests/lists; do \
		echo "$$f"; \
		mkdir -p build/tests && \
		build/contract "$$f.contract" > build/tests/app.h && \
		$(HOSTCC) $(CFLAGS) -DEX_TEST -Ibuild/tests exact.c headless.c -o build/tests/test -lm && \
		build/tests/test || errors=1; \
	done; \
	build/contract ../apps/weather-now/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/weather.c -o build/tests/weather -lm && \
	build/tests/weather || errors=1; \
	for app in theme-fixture forma-host; do \
		build/contract ../apps/$$app/app.contract > build/tests/app.h && \
		$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/forma.c -o build/tests/forma -lm && \
		build/tests/forma "$$app" || errors=1; \
	done; \
	build/contract ../apps/orientation-fixture/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/orientation.c -o build/tests/orientation -lm && \
	build/tests/orientation || errors=1; \
	for app in listen-fixture module-fixture; do \
		build/contract ../apps/$$app/app.contract > build/tests/app.h && \
		$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/providers.c -o build/tests/providers -lm && \
		build/tests/providers "$$app" || errors=1; \
	done; \
	build/contract ../apps/sparkline/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/sparkline.c -o build/tests/sparkline -lm && \
	build/tests/sparkline || errors=1; \
	build/contract ../apps/motion-gallery/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/motion.c -o build/tests/motion -lm && \
	build/tests/motion || errors=1; \
	build/contract ../apps/svg-gallery/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/svg.c -o build/tests/svg -lm && \
	build/tests/svg || errors=1; \
	build/contract ../apps/update-lab/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/lab.c -o build/tests/lab -lm && \
	build/tests/lab || errors=1; \
	build/contract ../apps/variable-type/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/type.c -o build/tests/type -lm && \
	build/tests/type || errors=1; \
	build/contract ../apps/video-player/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/video.c -o build/tests/video -lm && \
	build/tests/video || errors=1; \
	build/contract ../apps/carousel/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/carousel.c -o build/tests/carousel -lm && \
	build/tests/carousel || errors=1; \
	build/contract ../apps/stream-fixture/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/stream.c -o build/tests/stream -lm && \
	build/tests/stream || errors=1; \
	build/contract ../apps/textflow/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/flow.c -o build/tests/flow -lm && \
	build/tests/flow || errors=1; \
	build/contract ../apps/geofence-fixture/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/fence.c -o build/tests/fence -lm && \
	build/tests/fence || errors=1; \
	build/contract ../apps/activity-fixture/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/activity.c -o build/tests/activity -lm && \
	build/tests/activity || errors=1; \
	build/contract ../apps/completion-storm/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/storm.c -o build/tests/storm -lm && \
	build/tests/storm || errors=1; \
	build/contract ../apps/contacts-calendar-fixture/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/people.c -o build/tests/people -lm && \
	build/tests/people || errors=1; \
	build/contract ../apps/map-demo/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/map.c -o build/tests/map -lm && \
	build/tests/map || errors=1; \
	build/contract ../apps/unsaid/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/unsaid.c -o build/tests/unsaid -lm && \
	build/tests/unsaid || errors=1; \
	build/contract ../apps/messages-stress/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/history.c -o build/tests/history -lm && \
	build/tests/history || errors=1; \
	for socket in "" "ws://127.0.0.1:48732"; do \
		MESSAGE_SOCKET="$$socket" build/contract ../apps/large-live-list/app.contract > build/tests/app.h && \
		$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/live.c -o build/tests/live -lm && \
		build/tests/live || errors=1; \
	done; \
	build/contract ../apps/typetour/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/tour.c -o build/tests/tour -lm && \
	build/tests/tour || errors=1; \
	build/contract ../apps/shared-elements/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/shared.c -o build/tests/shared -lm && \
	build/tests/shared || errors=1; \
	build/contract ../apps/canvas-gallery/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/canvas.c -o build/tests/canvas -lm && \
	build/tests/canvas || errors=1; \
	build/contract ../apps/reflow/app.contract > build/tests/app.h && \
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/tests exact.c tests/reflow.c -o build/tests/reflow -lm && \
	build/tests/reflow || errors=1; \
	exit $$errors

# Inventory the original entry points without substituting a demo when a
# feature is missing. Exit with a failure if any source cannot run.
.PHONY: examples specimens
examples: sources = ../apps/*/app.contract ../examples/*/app.contract
specimens: sources = ../apps/material-specimens/specimens/*.contract
examples specimens: build/contract
	@mkdir -p build/$@
	@passed=0; total=0; for f in $(sources); do \
		total=$$((total + 1)); \
		if build/contract "$$f" > build/$@/app.h && \
		   $(HOSTCC) $(CFLAGS) -Ibuild/$@ exact.c headless.c -o build/$@/run -lm && \
		   build/$@/run > build/$@/tree; then \
			echo "Headless launch: $$f"; \
			passed=$$((passed + 1)); \
		fi; \
	done; echo "$$passed/$$total entry points launched"; test "$$passed" -eq "$$total"
