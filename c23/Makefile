BUN ?= bun
APP ?= ../apps/hello/app.contract
CFLAGS ?= -Os -Wall -Wextra -std=c23
HOSTCC ?= $(CC)
WINCC ?= x86_64-w64-mingw32-gcc
WASMCC ?= clang
WASM_OPT ?= -Oz
SDUI_BACKEND ?= local
export SDUI_BACKEND
WASMFLAGS ?= --target=wasm32 -std=c23 $(WASM_OPT) -nostdlib -ffreestanding -Wl,--no-entry,--strip-all,-z,stack-size=1048576
.PHONY: all generate headless web linux windows
.PHONY: generate-web
all: headless

build:
	mkdir -p $@

RUNTIME = viewport-segments.h tab-panels.h languages.h language-format.h language-fields.h localized-number.h localized-dates.h number-format.h input-time.h dates.h http-queue.h test-clock.h lowercase-data.h decimal.h parse-number.h trig.h persist.h releases.h report.h terminal.h local-chat.h chat-history.h chat-events.h playlist.h sdui.h sdui-data.h fieldbook.h fieldbook-events.h files.h files-events.h sheet.h sheet-events.h shop.h shop-events.h caltrain.h caltrain-events.h duo.h duo-events.h stock.h record-arrays.h exact.c exact.h navigation.h sources.h json.h forma.h presentation.h providers.h provider-events.h coins.h results.h layout.h device.h video.h cards.h row-templates.h feed.h stream.h geometry.h exclusions.h fences.h fence-events.h activities.h live-events.h storm.h storm-http.h services.h service-events.h component-events.h platform.h effects.h history.h live-store.h live-socket.h store-events.h shared.h capture.h capture-events.h reflow.h reflow-font.h reflow-prose.h reflow-cards.h reflow-columns.h
build/contract: compile-splits.h compile-box.h zone-names.h
build/contract: compile-atoms.h compile-local-reads.h compile-event-streams.h
build/contract: compile-unicode.h compile-elapsed.h
build/contract: compile-ids.h compile-inference.h compile-list-state.h
build/contract: compile-control-input.h compile-fragments.h
build/contract: compile-origin.h compile-account.h compile-identity.h compile-check.h
build/contract: compile-package-target.h compile-check-android.h
build/contract: compile-bake-inputs.h compile-local-resource.h
build/contract: compile-derives.h compile-catalog-data.h caltrain.h
build/contract: compile-ts-worker.h compile-worker-exports.h compile-worker.h compile-surfaces.h
RUNTIME += worker.h surfaces.h
RUNTIME += origin.h origin-events.h identity.h identity-events.h
RUNTIME += elapsed.h logical-box.h
build/contract: compile-hints.h compile-dialog-names.h compile-glyphs.h
build/contract: compile-web-styles.h compile-template.h
build/contract: compile-pagination.h compile-timeouts.h
build/contract: compile-structure.h compile-style-check.h compile-worker-check.h
build/contract: compile-command-args.h compile-command-checks.h
build/contract: compile-collections-check.h
build/contract: compile-gesture-check.h compile-operators.h compile-assert-check.h compile-task-checks.h
build/contract: compile-position.h compile-route-fragments.h route-path.h
RUNTIME += route-path.h
RUNTIME += pagination.h
RUNTIME += grapheme.h grapheme-data.h grapheme-rows.h accent.h accent-data.h
RUNTIME += normalize.h normalize-data.h compose-data.h
RUNTIME += element-lang.h canonical-locale.h
RUNTIME += real-math.h
RUNTIME += event-streams.h text-list.h
build/contract: Makefile contract.c compile-cldr.h compile-languages.h language-fields.h compile-oracle.h compile-observe.h compile-properties.h compile-static.h compile-delete.h exact.h decimal.h compile-symbols.h compile-persist.h compile-routes.h compile-sources.h compile-view.h compile-forma.h compile-providers.h compile-animation.h compile-media.h compile-svg.h compile-mutations.h compile-releases.h compile-arguments.h compile-device.h compile-video.h compile-modules.h compile-imports.h compile-activities.h compile-services.h compile-manifest.h compile-map.h compile-component-events.h compile-platform.h compile-indices.h compile-history.h compile-live-list.h compile-calls.h compile-duo.h compile-shop.h compile-output.h compile-functions.h compile-variant.h compile-context.h compile-attributes.h compile-disabled-look.h compile-pages.h compile-actions.h compile-reflow.h json.h | build
	$(HOSTCC) $(CFLAGS) contract.c -o $@

.PHONY: check
HOST ?= linux
check: build/contract
	build/contract --check "$(HOST)" "$(APP)"

# APP may change to an older file. Keep the generated header's timestamp
# stable when the program is unchanged.
# Web expands unkeyed stacks into multiple frames. Keep its header
# separate so building a native app cannot overwrite the Wasm input.
generate: header_dir = build
linux: host = linux
windows: host = windows
generate: contract_flags = $(if $(host),--target $(host))
generate-web: header_dir = build/wasm
generate-web: contract_flags = --web
define generate_header
	@mkdir -p $(header_dir)
	build/contract $(contract_flags) "$(APP)" > $(header_dir)/app.new
	@cd $(header_dir) && if cmp -s app.new app.h; then $(RM) app.new; else mv app.new app.h; fi
endef

generate generate-web: build/contract
	$(generate_header)

build/wasm/app.h: generate-web
	@test -f $@

build/app.h: generate
	@test -f $@

headless: build/exact
build/exact: $(RUNTIME) headless.c build/app.h
	$(CC) $(CFLAGS) -Ibuild exact.c headless.c -o $@ -lm

RUNTIME += wall-time.h zone-names.h
build/app.wasm: web-navigation.h
web: build/web/index.html
build/web/index.html: $(wildcard $(dir $(APP))*.json)
build/web/index.html: $(wildcard $(dir $(APP))modules/*/web/*.mjs)
build/web/index.html: $(wildcard ../web/src/wall-events.js ../web/src/utc-offset-at.js)
build/web/index.html: ../web/src/tab-recovery.js ../web/src/tab-keys.js ../web/src/grid-keys.js ../web/src/press-keys.js
build/web/index.html: ../web/src/atom-press.js ../web/src/media.js
build/web/index.html: ../web/src/intersect.js ../web/src/layout-pan.js ../web/src/press-haptic.js ../web/src/height-drag.js ../web/src/motion-runtime.js
web-file: build/web/index.html
	cp build/web/index.html build/exact.html
.PHONY: web-file
build/web/index.html: ../web/src/viewport-segments.js
build/web/index.html: $(wildcard $(dir $(APP))app.forma $(dir $(APP))*.contract $(dir $(APP))assets/icons/*.svg)
build/web/index.html: build/app.wasm build/web.flags $(wildcard web/*.mjs web/*.css) $(wildcard $(dir $(APP))deck/*) ../apps/sheet/app.ts ../apps/sheet/Stock.tsv $(wildcard $(dir $(APP))app.json) $(wildcard web/*.js) $(wildcard ../apps/sdui-demo/web/* ../web/sdui/src/*.mjs ../web/src/sdui/chart.mjs) ../web/src/viewport-posture.js ../web/src/viewport-resolution.js ../web/src/wheel.js ../web/src/pointer.js ../web/src/pointer-payload.js ../web/src/shortcuts.js ../web/src/resize.js ../web/src/snap-change.js ../web/src/control/retain-focus.js ../web/src/layout-motion.js ../web/src/exit.js ../web/src/dialog-close.js ../web/src/closing-exit.js ../web/src/alert.css ../web/src/route-sheet.css ../web/src/route-dialog.css ../web/src/route-sheet.js ../web/src/drag-velocity.js ../kernel/tables/schema.json
	mkdir -p build/web
	$(BUN) web/shell.mjs "$(APP)" > build/web/index.new
	mv build/web/index.new $@
# Keep unchanged builds cached, and recompile after switching optimization.
.PHONY: check-options
build/wasm.flags: flags = $(WASMCC) $(WASMFLAGS)
build/linux.flags: flags = $(CC) $(CFLAGS)
build/web.flags: flags = $(SDUI_BACKEND) $(wildcard $(dir $(APP))app.json)
build/wasm.flags build/linux.flags build/web.flags: check-options | build
	@printf '%s\n' '$(subst ','"'"',$(flags))' > $@.new
	@if cmp -s $@.new $@; then $(RM) $@.new; else mv $@.new $@; fi

build/app.wasm: build/wasm.flags $(RUNTIME) build/wasm/app.h
	$(WASMCC) $(WASMFLAGS) -Ibuild/wasm exact.c -o $@

build/web/index.html: ../web/src/tooltip.js
linux: build/exact-linux
.PHONY: test-linux-fieldbook-launch
test-linux-fieldbook-launch: APP = ../apps/fieldbook/app.contract
test-linux-fieldbook-launch: linux
	xvfb-run -a dbus-run-session -- python3 -B tests/fieldbook-launch.py build/exact-linux

.PHONY: linux-account-deb test-linux-account-package
linux-account-deb test-linux-account-package: APP = ../apps/notes/release/app.contract
linux-account-deb: linux
	python3 -B desktop/package-account.py build/app.h build/exact-linux build/account.deb

test-linux-account-package: linux
	python3 -B tests/account-package.py build/app.h build/exact-linux

build/exact-linux: build/linux.flags sheet.mjs ../apps/sheet/app.ts ../apps/sheet/Stock.tsv desktop/linux.c $(wildcard desktop/gtk-*.h) $(RUNTIME) build/app.h
	@set -e; http=''; if grep -q '^#define EX_LOCAL_RESOURCE ' build/app.h; then \
		http="-D_GNU_SOURCE -DEX_LOCAL_RESOURCE_HOST"; \
	elif grep -Eq '^#define (EX_HTTP_SOURCES|EX_STORM) ' build/app.h; then \
		http="-DEX_HTTP_HOST $$(pkg-config --cflags --libs libcurl)"; fi; \
	if grep -q '^#define EX_PERSIST ' build/app.h; then http="$$http -DEX_PERSIST_HOST"; fi; \
	if grep -q '^#define EX_ORIGIN ' build/app.h; then http="$$http -D_GNU_SOURCE"; fi; \
	if grep -q '^#define EX_ACCOUNT ' build/app.h; then http="$$http $$(pkg-config --cflags --libs libcurl gio-unix-2.0 gmodule-2.0)"; fi; \
	if grep -q '^#define EX_LISTEN ' build/app.h; then http="$$http -DEX_LISTEN_HOST"; fi; \
	if grep -q '^#define EX_IMAGES ' build/app.h && ! grep -q '^#define EX_MODERN ' build/app.h; then \
		http="$$http -DEX_MOTION_HOST $$(pkg-config --cflags --libs libwebpdemux)"; fi; \
	if grep -q '^#define EX_REFLOW ' build/app.h; then http="$$http -DEX_REFLOW_HOST $$(pkg-config --cflags --libs fontconfig)"; \
	elif grep -q '^#define EX_CANVAS ' build/app.h; then http="$$http -DEX_CANVAS_HOST $$(pkg-config --cflags --libs fontconfig)"; \
	elif grep -q '^#define EX_TYPE_TOUR ' build/app.h; then http="$$http -DEX_TYPE_TOUR_HOST $$(pkg-config --cflags --libs fontconfig)"; \
	elif grep -q '^#define EX_FACES ' build/app.h; then http="$$http -DEX_TYPE_HOST $$(pkg-config --cflags --libs fontconfig)"; fi; \
	if grep -q '^#define EX_SVG_ASSETS ' build/app.h; then http="$$http -DEX_SVG_ASSET_HOST $$(pkg-config --cflags --libs gmodule-2.0)"; fi; \
	if grep -q '^#define EX_STOCK ' build/app.h; then http="$$http -DEX_STOCK_HOST $$(pkg-config --cflags --libs gmodule-2.0 gio-unix-2.0)"; fi; \
	if grep -q '^#define EX_FRAME ' build/app.h; then http="$$http -DEX_FRAME_HOST $$(pkg-config --cflags --libs gmodule-2.0 gio-unix-2.0)"; fi; \
	if grep -q '^#define EX_KOMA ' build/app.h; then http="$$http -DEX_KOMA_HOST"; fi; \
	if grep -q '^#define EX_SENTRY ' build/app.h; then http="$$http -DEX_SENTRY_HOST $$(pkg-config --cflags --libs libcurl)"; fi; \
	if grep -q '^#define EX_WEBVIEW ' build/app.h; then http="$$http -DEX_WEBVIEW_HOST $$(pkg-config --cflags --libs webkit2gtk-4.1)"; fi; \
	if grep -q '^#define EX_VIEWER ' build/app.h; then http="$$http -DEX_VIEWER_HOST $$(pkg-config --cflags --libs libcurl)"; fi; \
	if grep -q '^#define EX_TERMINAL ' build/app.h; then http="$$http -DEX_TERMINAL_HOST"; fi; \
	if grep -q '^#define EX_LOCAL_CHAT ' build/app.h; then http="$$http -DEX_LOCAL_CHAT_HOST"; fi; \
	if grep -q '^#define EX_CHAT_HISTORY ' build/app.h; then http="$$http -DEX_CHAT_HISTORY_HOST $$(pkg-config --cflags --libs libwebp)"; fi; \
	if grep -q '^#define EX_PLAYER ' build/app.h; then http="$$http -DEX_PLAYER_HOST $$(pkg-config --cflags --libs gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0)"; fi; \
	if grep -q '^#define EX_SDUI ' build/app.h; then http="$$http -DEX_SDUI_HOST"; fi; \
	if grep -q '^#define EX_FIELDBOOK ' build/app.h; then http="$$http -DEX_FIELDBOOK_HOST"; fi; \
	if grep -q '^#define EX_FILES ' build/app.h; then http="$$http -DEX_FILES_HOST $$(pkg-config --cflags --libs libwebp)"; fi; \
	if grep -q '^#define EX_SHEET ' build/app.h; then $(BUN) sheet.mjs build/sheet.js --header; http="$$http -DEX_SHEET_HOST $$(pkg-config --cflags --libs javascriptcoregtk-4.1)"; fi; \
	if grep -q '^#define EX_SHOP ' build/app.h; then http="$$http -DEX_SHOP_HOST"; fi; \
	if grep -q '^#define EX_CALTRAIN ' build/app.h; then http="$$http -DEX_CALTRAIN_HOST"; fi; \
	if grep -q '^#define EX_DUO ' build/app.h; then http="$$http -DEX_DUO_HOST"; fi; \
	if grep -q '^#define EX_BADGE ' build/app.h; then http="$$http -DEX_BADGE_HOST"; fi; \
	if grep -q '^#define EX_MODERN ' build/app.h; then http="$$http -DEX_MODERN_HOST"; fi; \
	if grep -q '^#define EX_MAP ' build/app.h; then http="$$http -DEX_MAP_HOST $$(pkg-config --cflags --libs libcurl)"; fi; \
	if grep -q '^#define EX_FLOW ' build/app.h; then http="$$http -DEX_FLOW_HOST"; fi; \
	if grep -q '^#define EX_STREAMS ' build/app.h; then http="$$http -DEX_STREAM_HOST $$(pkg-config --cflags --libs libcurl)"; fi; \
	if grep -q '^#define EX_LIVE_LIST ' build/app.h; then http="$$http -DEX_LIVE_LIST_HOST -DEX_HISTORY_HOST $$(pkg-config --cflags --libs libcurl)"; fi; \
	if grep -q '^#define EX_HISTORY ' build/app.h; then http="$$http -DEX_HISTORY_HOST"; fi; \
	if grep -q '^#define EX_SHARED ' build/app.h; then http="$$http -DEX_SHARED_HOST"; \
	elif grep -q '^#define EX_EFFECTS ' build/app.h && ! grep -Eq '^#define (EX_LIVE_LIST|EX_FRAME|EX_WEBVIEW|EX_LOCAL_CHAT|EX_CHAT_HISTORY|EX_PLAYER|EX_FIELDBOOK|EX_FILES|EX_SHEET) ' build/app.h; then http="$$http -DEX_SURFACES_HOST"; fi; \
	if grep -q '^#define EX_LISTS ' build/app.h; then http="$$http -DEX_LIST_HOST"; fi; \
	if grep -q '^#define EX_VIDEO ' build/app.h && ! grep -q '^#define EX_PLAYER ' build/app.h; then http="$$http -DEX_VIDEO_HOST"; fi; \
	$(CC) $(CFLAGS) -I. -Ibuild -o $@ desktop/linux.c exact.c $$(pkg-config --cflags --libs gtk+-3.0) $$http -lm

windows: build/exact-windows.exe
build/exact-windows.exe: desktop/windows.c desktop/windows-http.h desktop/windows-persist.h desktop/native-http.h $(RUNTIME) build/app.h
	@set -e; extra=''; \
	if grep -Eq '^#define (EX_HTTP_SOURCES|EX_STORM) ' build/app.h; then extra="$$extra -DEX_HTTP_HOST -lwinhttp"; fi; \
	if grep -q '^#define EX_LOCAL_CHAT ' build/app.h; then extra="$$extra -DEX_LOCAL_CHAT_HOST"; fi; \
	if grep -q '^#define EX_TIMERS ' build/app.h; then extra="$$extra -DEX_TIMERS_HOST"; fi; \
	if grep -q '^#define EX_PERSIST ' build/app.h; then extra="$$extra -DEX_PERSIST_HOST -ladvapi32"; fi; \
	if grep -q '^#define EX_LOCAL_ONLY ' build/app.h; then extra="$$extra -DEX_LOCAL_ONLY_HOST -lole32"; fi; \
	$(WINCC) $(CFLAGS) -I. -Ibuild -o $@ desktop/windows.c exact.c -mwindows -lcomctl32 -lgdi32 $$extra -lm

# Use the original apps as the test inputs. Each one gets its own generated header.
APPS = hello duo-lab caltrain shop sheet files fieldbook sdui-demo player chat local-chat notes web-fixture surface-terminal live-video reading-room form-check sentry koma navigation-forms frame badge stocktake apple-gestures studio forma-starter apple-alerts apple-appearance apple-fields apple-images \
       apple-list apple-navigation apple-tabs apple-text apple-vectors \
       process-identity product-tabs surface-meter tier2-text
.PHONY: test test-linux test-web test-compiler test-corpus test-linux-persist test-verify-regressions compare-verify compare-verify-cli

.PHONY: test-android-images
test-android-images: build/contract
	mkdir -p build/android-images
	HOSTCC="$(HOSTCC)" python3 -B tests/android_symbols.py build/contract
	@set -e; for name in nodes wprops; do \
		build/contract --target android ../apps/web-fixture/$$name/app.contract > build/android-images/app.h; \
		$(HOSTCC) $(CFLAGS) -I. -Ibuild/android-images exact.c tests/android-images.c -o build/android-images/check -lm; \
		build/android-images/check $$name; \
	done

.PHONY: test-account-model
test-account-model: build/contract
	mkdir -p build/gtk/account/outcomes
	python3 -B tests/account_manifest.py build/contract --outcomes build/gtk/account/outcomes/app.h $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	build/contract --target linux ../apps/notes/release/app.contract > build/gtk/account/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/gtk/account tests/account-model.c exact.c -o build/gtk/account/model -lm
	build/gtk/account/model
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/gtk/account/outcomes -DTEST_OUTCOMES tests/account-model.c exact.c -o build/gtk/account/outcomes/model -lm
	build/gtk/account/outcomes/model

.PHONY: test-native-corpus audit-contract-native
test-native-corpus: build/contract
	@set -e; dir=build/native-corpus; mkdir -p "$$dir"; \
	python3 -B tests/surface_rows.py > "$$dir/rows.contract"; \
	for host in linux android; do \
		cases="let segments"; \
		if [ "$$host" = android ]; then \
			cases="$$cases accessibility tabs insets use/app instance instance-args list-construction lists"; \
			cases="$$cases empty-list records now-screen search routes canvas surface surface-empty surface-short surface-named rows"; \
		fi; \
		for name in $$cases; do \
			source="../contract/corpus/$$name.contract"; \
			case "$$name" in \
				accessibility|tabs) test=native-button-images ;; \
				segments) test=segments ;; \
				let|insets) test=native-$$name ;; \
				instance-args) test=worker-instance ;; \
				rows) test=native-surface; source="$$dir/rows.contract" ;; \
				surface*|canvas) test=native-surface ;; \
				*) test=worker ;; \
			esac; \
			build/contract --target "$$host" "$$source" > "$$dir/app.h"; \
			$(HOSTCC) $(CFLAGS) -I. -I"$$dir" exact.c "tests/$$test.c" -o "$$dir/check" -lm; \
			"$$dir/check" "$$name"; \
		done; \
	done

audit-contract-native: build/contract
	HOSTCC="$(HOSTCC)" python3 -B tests/native_corpus.py build/contract --rust "$(RUST_EXACT)"

test-compiler: build/contract test-android-images test-account-model test-native-corpus test-verify-regressions
	python3 -B tests/local_resource.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/check_targets.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/fixture_targets.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/rejections.py build/contract --all $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/view_checks.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/style_check.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/commands_check.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/tasks_check.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/asserts_check.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/providers_check.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/collection_checks.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 -B tests/route_fragments.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 -B tests/tap_positions.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/action_cycles.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")

	python3 -B tests/check_android.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/check_apps.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/package_targets.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/check_bake.py build/contract
	python3 -B tests/check_ts_worker.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/check_exports.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 -B tests/native_origin.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 -B tests/origin_corpus.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 -B tests/origin_books.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 -B tests/origin_keys.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 -B tests/native_editor.py build/contract
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 -B tests/native_fragments.py build/contract
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 -B tests/native_box.py build/contract
	mkdir -p build/input-events
	@set -e; for target in linux android macos ios; do \
		build/contract --target $$target ../apps/web-fixture/events/app.contract > build/input-events/app.h; \
		$(HOSTCC) $(CFLAGS) -I. -Ibuild/input-events exact.c tests/input-events.c -o build/input-events/check -lm; \
		build/input-events/check; \
	done
	mkdir -p build/grapheme
	build/contract ../apps/web-fixture/expr/graphemes.contract > build/grapheme/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/grapheme tests/grapheme.c -o build/grapheme/check -lm
	build/grapheme/check "$${EXACT_UCD_DIR:-../text/engine/tests/ucd}/GraphemeBreakTest.txt"
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/grapheme tests/normalize.c -o build/grapheme/normalize -lm
	build/grapheme/normalize $(if $(NORMALIZATION_TEST),"$(NORMALIZATION_TEST)")
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/grapheme tests/accent.c -o build/grapheme/accent -lm
	build/grapheme/accent
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/grapheme tests/canonical-locale.c -o build/grapheme/locale -lm
	build/grapheme/locale ../engine/stdlib/src/language_tags.tsv
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 tests/string_ops.py build/contract
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 tests/focus_route.py build/contract
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 tests/scalar_text.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 tests/id_types.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 -B tests/id_lists.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 tests/id_list_storage.py build/contract
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 -B tests/id_routes.py build/contract
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 tests/native_lists.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 tests/source_timeout.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 tests/web_styles.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	python3 tests/dialog_names.py build/contract
	mkdir -p build/stream
	build/contract --web ../web/tests/fixtures/live-replies/app.contract > build/stream/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/stream tests/stream-lists.c -o build/stream/check -lm
	build/stream/check
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 tests/asserts.py build/contract
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 tests/imports.py build/contract
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 tests/variants.py build/contract
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 tests/disabled_look.py build/contract
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 tests/derive_limits.py build/contract
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 tests/list_methods.py build/contract
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 tests/prop_defaults.py build/contract
	mkdir -p build/persist
	build/contract tests/persist/app.contract > build/persist/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/persist exact.c tests/persist.c -o build/persist/check -lm
	build/persist/check
	mkdir -p build/persist-records
	build/contract ../semantics/corpus/persist/records.contract > build/persist-records/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/persist-records exact.c tests/persist-records.c -o build/persist-records/check -lm
	build/persist-records/check
	mkdir -p build/http-queue
	build/contract ../apps/web-fixture/saves/app.contract > build/http-queue/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/http-queue exact.c tests/http-queue.c -o build/http-queue/check -lm
	build/http-queue/check
	mkdir -p build/http-pages
	build/contract --web ../engine/core-engine/tests/timeouts/app.contract > build/http-pages/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/http-pages exact.c tests/http-pages.c -o build/http-pages/check -lm
	build/http-pages/check
	mkdir -p build/http-members
	set -e; for fixture in src3-items turn-shop/back-members routed-items scalars; do \
		src=../apps/web-fixture/$$fixture/app.contract; \
		if test "$$fixture" = scalars; then src=tests/http/scalars.contract; fi; \
		build/contract --web "$$src" > build/http-members/app.h; \
		$(HOSTCC) $(CFLAGS) -I. -Ibuild/http-members exact.c tests/http-members.c -o build/http-members/check -lm; \
		build/http-members/check "$$fixture"; \
	done
	mkdir -p build/commands
	build/contract ../semantics/corpus/actions/commands.contract > build/commands/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/commands exact.c tests/commands.c -lm -o build/commands/check
	build/commands/check
	@set -e; for name in root components; do \
		dir=build/derive/$$name; mkdir -p "$$dir"; \
		build/contract --web ../contract/corpus/derive-form/$$name.contract > "$$dir/app.h"; \
		$(HOSTCC) $(CFLAGS) -I"$$dir" exact.c tests/derive.c -lm -o "$$dir/check"; \
		"$$dir/check"; \
	done
	mkdir -p build/selection
	build/contract --web ../contract/corpus/selection-count.contract > build/selection/app.h
	$(HOSTCC) $(CFLAGS) -Ibuild/selection exact.c tests/selection.c -lm -o build/selection/check
	build/selection/check
	mkdir -p build/records
	build/contract --test-oracle ../contract/corpus/records.contract > build/records/app.h
	$(HOSTCC) $(CFLAGS) -DEX_TEST -Ibuild/records exact.c tests/records.c -lm -o build/records/check
	build/records/check
	mkdir -p build/empty-list
	build/contract --test-oracle ../contract/corpus/empty-list.contract > build/empty-list/app.h
	$(HOSTCC) $(CFLAGS) -DEX_TEST -DEX_TEST_REPLY -Ibuild/empty-list exact.c tests/empty_list.c -lm -o build/empty-list/check
	build/empty-list/check
	mkdir -p build/surface-names
	build/contract --test-oracle ../semantics/corpus/components/view-surface-names.contract > build/surface-names/app.h
	$(HOSTCC) $(CFLAGS) -DEX_TEST -I. -Ibuild/surface-names exact.c tests/surface-names.c -o build/surface-names/check -lm
	build/surface-names/check
	mkdir -p build/scroll
	build/contract ../semantics/corpus/actions/scroll-into-view.contract > build/scroll/app.h
	$(HOSTCC) $(CFLAGS) -DEX_TEST -I. -Ibuild/scroll exact.c tests/scroll-into-view.c -o build/scroll/check -lm
	build/scroll/check
	mkdir -p build/http-post
	set -e; for fixture in branches app resource; do \
		build/contract --web ../apps/web-fixture/requests/$$fixture.contract > build/http-post/app.h; \
		$(HOSTCC) $(CFLAGS) -I. -Ibuild/http-post exact.c tests/http-post.c -o build/http-post/check -lm; \
		build/http-post/check "$$fixture"; \
	done
	mkdir -p build/dates
	build/contract tests/dates.contract > build/dates/app.h
	$(HOSTCC) $(CFLAGS) -DEX_TEST -I. -Ibuild/dates exact.c headless.c -o build/dates/check -lm
	build/dates/check
	mkdir -p build/numbers-format
	build/contract tests/numbers-format.contract > build/numbers-format/app.h
	$(HOSTCC) $(CFLAGS) -DEX_TEST -I. -Ibuild/numbers-format exact.c headless.c -o build/numbers-format/check -lm
	build/numbers-format/check
	mkdir -p build/languages
	build/contract ../apps/web-fixture/texts/app.contract > build/languages/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/languages exact.c tests/languages.c -o build/languages/check -lm
	build/languages/check
	mkdir -p build/labels
	build/contract ../semantics/corpus/views/labelled-controls.contract > build/labels/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/labels exact.c tests/labels.c -o build/labels/check -lm
	build/labels/check

C_EXACT ?= build/ported/compiler/exact-c

compare-verify:
	@test -n "$(RUST_EXACT)" || { echo "set RUST_EXACT to the prebuilt Rust exact executable" >&2; exit 2; }
	python3 -B tests/verify_compare.py \
		--rust-bin "$(abspath $(RUST_EXACT))" \
		--c-bin "$(abspath $(C_EXACT))" \
		--toolchain-root "$(abspath $(if $(EXACT_TOOLCHAIN_ROOT),$(EXACT_TOOLCHAIN_ROOT),..))" \
		$(if $(VERIFY_CASE),--case "$(VERIFY_CASE)")

compare-verify-cli:
	@test -n "$(RUST_EXACT)" || { echo "set RUST_EXACT to the prebuilt Rust exact executable" >&2; exit 2; }
	python3 -B tests/verify_cli.py \
		"$(abspath $(RUST_EXACT))" "$(abspath $(C_EXACT))" \
		$(if $(TEST_HARNESS),--harness "$(abspath $(TEST_HARNESS))") \
		$(if $(VERIFY_CASE),--case "$(VERIFY_CASE)")

VERIFY_REGRESSION_FLAGS = -ffp-contract=off -Ibuild/ported -Ivendor/brotli/include \
	-DEXACT_NATIVE=1 -DEXACT_COLLECTED=1 -DCONTRACT_TS_IMPORTS=1 \
	-DEXACT_IOS=1 -DCORE_ENGINE_DEVELOPMENT=1 -DCORE_ENGINE_EVENT_STREAMS=1 \
	-DCORE_ENGINE_APP_MODULES=1 -DCORE_PLAN_APP_MODULES=1 -DCORE_REGIONS_APP_MODULES=1 \
	-DEXACT_CANVAS_IMAGES=1 -DEXACT_TYPOGRAPHY=1 -DEXACT_BACKGROUND_LAYERS=1 \
	-DEXACT_HATCHES=1 -DEXACT_AUDIO=1 -DEXACT_FIELD_DECORATIONS=1 \
	-DKERNEL_STYLE_DECORATION_STYLES=1 -DEXACT_SCENE_ADMISSION=1 -DEXACT_TEXT_LANGUAGE=1
VERIFY_REGRESSION_LIBS = -lcurl -lm
ifeq ($(shell uname -s),Darwin)
VERIFY_REGRESSION_LIBS += -framework ImageIO -framework CoreGraphics -framework CoreFoundation \
	-framework JavaScriptCore -lobjc -lcompression
endif

test-verify-regressions: build/contract build/verify-regressions
	cd .. && EXACT_VERIFY_TEST_BINARY="$(CURDIR)/build/contract" c23/build/verify-regressions

VERIFY_REGRESSION_TEST_SOURCES := $(wildcard tests/verify/*.c tests/verify/*.h)

build/verify-regressions: build/verify-exact-state.o build/verify-support-outlet.o \
	build/verify-enum-properties.o tests/verify_regressions.c tests/verify_regressions.h \
	$(VERIFY_REGRESSION_TEST_SOURCES) \
	compiler/modules/modules.h compiler/selection/cli-verify.h \
	compiler/base/flags.h \
	compiler/selection/cli-verify.c compiler/selection/session-startup.h \
	compiler/selection/cli-session.h compiler/selection/cli-session-internal.h \
	compiler/selection/cli-session.c compiler/selection/cli-session-wait-input.inc \
	compiler/selection/cli-session-wait-test-data.inc \
	compiler/selection/session-serve.c compiler/selection/session-serve.h \
	compiler/selection/session-handles.c compiler/selection/session-handles.h \
	compiler/selection/session-state.c compiler/selection/session-state.h \
	compiler/selection/contract-test-run.c compiler/selection/contract-test-tree.c \
	compiler/selection/contract-test.h \
	compiler/selection/cli-verify-exact-state.h compiler/selection/verify/canonical.h \
	compiler/selection/contract-test-request.h compiler/selection/verify/authored.h \
	compiler/selection/verify/child_session.h compiler/selection/verify/served.h \
	compiler/selection/verify/verify_worker.h compiler/selection/verify/verify_protocol.h \
	compiler/selection/verify/verify_process_transport.h compiler/selection/verify/urls.h \
	compiler/selection/verify/symmetry.h compiler/selection/verify/failure_view.h \
	compiler/selection/verify/properties-cert-footprint.h \
	compiler/selection/verify/properties-cert-linear-producer.h \
	compiler/selection/verify/record-input.h \
	compiler/selection/verify/authored.c compiler/selection/verify/facts.c \
	compiler/selection/verify/failure-app-call.h \
	compiler/selection/verify/failure-app-call.inc \
	compiler/selection/verify/failure-session.inc \
	compiler/selection/verify/failure_replay.c compiler/selection/verify/key.c \
	compiler/selection/verify/lib.c compiler/selection/verify/properties-walk.inc \
	compiler/selection/verify/replay.c compiler/selection/verify/replay_observe.c \
	compiler/selection/verify/requests.c compiler/selection/verify/served.c \
	compiler/selection/verify/urls-replay.inc compiler/selection/verify/verify-key-port.inc \
	compiler/selection/verify/verify_lowering.h \
	compiler/selection/verify/verify_lowering_vm.inc compiler/selection/verify/walk.inc \
	compiler/driver/driver.h compiler/api/api.h compiler/plan/plan.h \
	compiler/selection/verify/walk.c \
	compiler/selection/verify/properties-cert-linear-state.c \
	compiler/selection/verify/properties-cert-linear-producer.c \
	compiler/selection/verify/symmetry.c compiler/selection/verify/symmetry_inputs.c \
	compiler/selection/verify/results.c compiler/selection/verify/restart-replay.c \
	../apps/notes/app.contract ../apps/web-fixture/routes/app.contract \
	../apps/hello/app.contract ../apps/caltrain/app.contract \
	../apps/navigation-forms/app.contract \
	../session/verify/tests/apps/call-data/Cargo.toml \
	../session/verify/tests/apps/call-data/src/lib.rs \
	../session/verify/tests/apps/image-routes/app.contract \
	../session/verify/tests/apps/edge/app.contract \
	../session/verify/tests/apps/unread-scene/app.contract \
	../session/verify/tests/apps/termination-within-bound/app.contract \
	../session/verify/tests/apps/unnamed/app.contract \
	../session/verify/tests/apps/catchall/app.contract \
	../contract/cli/tests/fixtures/termination/widget.txt \
	../contract/cli/tests/fixtures/termination/widget.json \
	../contract/cli/tests/fixtures/termination/activity.txt | build
	$(MAKE) -C compiler ../build/ported/compiler/libexact.a
	$(HOSTCC) $(CFLAGS) $(VERIFY_REGRESSION_FLAGS) tests/verify_regressions.c \
		build/verify-exact-state.o build/verify-support-outlet.o \
		build/verify-enum-properties.o build/ported/compiler/libexact.a \
		$(VERIFY_REGRESSION_LIBS) -o $@

build/verify-exact-state.o: tests/verify/session_verify_tests_exact_state.c \
	tests/verify/session_verify_tests_exact_state.h tests/verify/src_canonical.h \
	compiler/selection/cli-verify.c compiler/selection/cli-verify-exact-state.h \
	compiler/selection/verify/canonical.h | build
	$(HOSTCC) $(CFLAGS) $(VERIFY_REGRESSION_FLAGS) \
		-Dcli_verify_run=cli_verify_run_exact_state -c $< -o $@

build/verify-support-outlet.o: tests/verify/session_verify_tests_support_outlet.c \
	tests/verify/session_verify_tests_support_outlet.h \
	compiler/selection/cli-verify.c | build
	$(HOSTCC) $(CFLAGS) $(VERIFY_REGRESSION_FLAGS) \
		-Dcli_verify_run=cli_verify_run_support_outlet -c $< -o $@

build/verify-enum-properties.o: tests/verify/tests_support_enum_properties.c \
	tests/verify/tests_support_enum_properties.h compiler/selection/cli-verify.c | build
	$(HOSTCC) $(CFLAGS) $(VERIFY_REGRESSION_FLAGS) \
		-Dcli_verify_run=cli_verify_run_enum_properties -c $< -o $@

test-corpus: build/contract oracle.h test-sends.h test-clock.h
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS) -O0" python3 tests/corpus.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS) -O0" python3 -B tests/properties.py build/contract $(if $(RUST_EXACT),--rust "$(RUST_EXACT)")

test-linux-persist: build/contract
	mkdir -p build/gtk/persist
	build/contract --target linux tests/persist/app.contract > build/gtk/persist/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/gtk/persist -DEX_PERSIST_HOST -DEX_MODERN_HOST -DEX_GTK_TEST \
		desktop/linux.c tests/persist-gtk.c exact.c -o build/gtk/persist/check $$(pkg-config --cflags --libs gtk+-3.0) -lm
	@set -e; settings=$$(mktemp -d); export XDG_DATA_HOME="$$settings"; \
		trap '$(RM) -r "$$settings"' EXIT; \
		build/gtk/persist/check edit; build/gtk/persist/check reload

test: test-compiler test-shop-home
	@set -e; for name in $(APPS); do \
		dir=build/tests/$$name; mkdir -p "$$dir"; \
		build/contract "../apps/$$name/app.contract" > "$$dir/app.h"; \
		$(HOSTCC) $(CFLAGS) -I. -I"$$dir" exact.c tests/modern.c -o "$$dir/check" -lm; \
		"$$dir/check" "$$name"; \
	done

.PHONY: audit-web audit-contract-web compare-contract-web compare-web-controls compare-web-frames compare-nested-web survey-web audit-web-fixtures
audit-web-fixtures: build/contract
	$(BUN) tests/audit-web.mjs --fixtures --boot

survey-web: build/contract
	$(BUN) tests/audit-web.mjs --fixtures

compare-web-controls:
	$(BUN) tests/extra-roots.mjs
	$(BUN) tests/draft-record.mjs
	$(BUN) tests/unicode.mjs --compare
	$(BUN) tests/viewport-gated.mjs --compare
	$(BUN) tests/contract-views.mjs --compare-controls
	$(BUN) tests/local-read.mjs --compare
	$(BUN) tests/route-icons.mjs --compare
	$(BUN) tests/id-navigation.mjs
	$(BUN) tests/id-list-web.mjs
	$(BUN) tests/live-replies.mjs --compare
	$(BUN) tests/video-part-frames.mjs

.PHONY: test-web-video
test-web-video:
	$(BUN) tests/video-parts.mjs

compare-web-frames:
	$(BUN) tests/first-frames.mjs

compare-nested-web:
	$(BUN) tests/nested-frames.mjs

.PHONY: compare-host-web compare-engine-web
compare-host-web:
	$(BUN) tests/host-contracts.mjs
	$(BUN) tests/multi-window.mjs
	$(BUN) tests/window-session.mjs

compare-engine-web:
	$(BUN) tests/engine-frames.mjs
	$(BUN) tests/declared-source.mjs
	$(BUN) tests/source-timeouts.mjs

compare-contract-web:
	$(BUN) tests/audit-web.mjs --corpus --pixels

.PHONY: check-contract-web
check-contract-web: build/contract
	$(BUN) tests/audit-web.mjs --corpus --check

audit-contract-web:
	$(BUN) tests/audit-web.mjs --corpus

audit-web:
	$(BUN) tests/audit-web.mjs

test-web:
	mkdir -p build
	$(BUN) tests/unicode.mjs
	HOSTCC="$(HOSTCC)" $(BUN) tests/real-math.mjs
	HOSTCC="$(HOSTCC)" WASMCC="$(WASMCC)" $(BUN) tests/elapsed.mjs
	$(BUN) test tests/web-shortcuts.test.mjs
	$(BUN) tests/languages.mjs
	$(BUN) tests/clock-integrations.mjs
	$(BUN) tests/source-timeouts.mjs
	$(BUN) tests/members.mjs
	$(BUN) tests/reach.mjs
	$(BUN) tests/long-list.mjs
	$(BUN) tests/commands.mjs
	$(BUN) tests/scroll-into-view.mjs
	$(BUN) tests/timed-commands.mjs
	$(BUN) tests/location-values.mjs
	$(BUN) tests/expr.mjs
	$(BUN) tests/static-pages.mjs
	$(BUN) tests/snapshots.mjs
	$(BUN) tests/markdown.mjs
	$(BUN) tests/controls.mjs
	$(BUN) tests/tap-positions.mjs
	$(BUN) tests/contract-views.mjs
	$(BUN) tests/local-read.mjs
	$(BUN) tests/route-icons.mjs
	$(BUN) tests/live-replies.mjs
	$(BUN) tests/timers.mjs
	$(MAKE) web APP=tests/persist/app.contract
	$(BUN) tests/persist.mjs
	$(BUN) tests/persist-settings.mjs
	$(BUN) web/test.mjs $(APPS)

.PHONY: test-linux-events
test-linux-events: build/contract
	mkdir -p build/gtk/events
	build/contract --target linux ../apps/web-fixture/events/app.contract > build/gtk/events/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/gtk/events -DEX_MODERN_HOST -DEX_GTK_TEST \
		desktop/linux.c tests/input-events-gtk.c exact.c -o build/gtk/events/check $$(pkg-config --cflags --libs gtk+-3.0) -lm
	G_DEBUG=fatal-criticals build/gtk/events/check

.PHONY: test-linux-expr
test-linux-expr: build/contract
	mkdir -p build/gtk/expr
	build/contract --target linux ../apps/web-fixture/expr/app.contract > build/gtk/expr/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/gtk/expr -DEX_LIST_HOST -DEX_MODERN_HOST -DEX_GTK_TEST \
		desktop/linux.c tests/expr-gtk.c exact.c -o build/gtk/expr/check $$(pkg-config --cflags --libs gtk+-3.0) -lm
	G_DEBUG=fatal-criticals build/gtk/expr/check ../apps/web-fixture/expr/rows.json > build/gtk/expr/texts
	python3 -B tests/native_fragments.py --gtk build/gtk/expr/texts

.PHONY: test-linux-editor
test-linux-editor: build/contract
	python3 -B tests/native_editor.py --extract build/gtk/editor
	build/contract --target linux build/gtk/editor/app.contract > build/gtk/editor/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/gtk/editor -DEX_MODERN_HOST -DEX_SURFACES_HOST -DEX_GTK_TEST \
		desktop/linux.c tests/editor-gtk.c exact.c -o build/gtk/editor/check $$(pkg-config --cflags --libs gtk+-3.0) -lm
	G_DEBUG=fatal-criticals build/gtk/editor/check

.PHONY: test-linux-frame
test-linux-frame: build/contract
	mkdir -p build/gtk/geometry
	build/contract --target linux ../contract/corpus/let.contract > build/gtk/geometry/app.h
	$(HOSTCC) $(CFLAGS) -I. -Ibuild/gtk/geometry -DEX_MODERN_HOST -DEX_GTK_TEST \
		desktop/linux.c tests/native-let-gtk.c exact.c -o build/gtk/geometry/check $$(pkg-config --cflags --libs gtk+-3.0) -lm
	G_DEBUG=fatal-criticals build/gtk/geometry/check

.PHONY: test-linux-box
test-linux-box: build/contract
	@set -e; for name in inline original live class fallback; do \
		dir="build/gtk/logical-$$name"; \
		python3 -B tests/native_box.py --extract "$$dir" --case "$$name"; \
		build/contract --target linux "$$dir/app.contract" > "$$dir/app.h"; \
		$(HOSTCC) $(CFLAGS) -I. -I"$$dir" -DEX_MODERN_HOST -DEX_GTK_TEST \
			desktop/linux.c tests/logical-box-gtk.c exact.c -o "$$dir/check" $$(pkg-config --cflags --libs gtk+-3.0) -lm; \
		G_DEBUG=fatal-criticals "$$dir/check" "$$name"; \
	done

.PHONY: test-linux-fields
test-linux-fields: build/contract
	@set -e; for fixture in ../host/windows/tests/password.contract tests/input-hints.contract; do \
		name=$$(basename "$$fixture" .contract); dir="build/gtk/$$name"; mkdir -p "$$dir"; \
		build/contract --target linux "$$fixture" > "$$dir/app.h"; \
		$(HOSTCC) $(CFLAGS) -I. -I"$$dir" -DEX_MODERN_HOST -DEX_GTK_TEST \
			desktop/linux.c tests/editor-gtk.c exact.c -o "$$dir/check" $$(pkg-config --cflags --libs gtk+-3.0) -lm; \
		G_DEBUG=fatal-criticals "$$dir/check" "$$name"; \
	done

.PHONY: test-linux-disabled
test-linux-disabled: build/contract
	mkdir -p build/gtk/disabled
	awk '/^fn seeded_a_disabled_box_fades_unless_its_author_drew_that_state\(/ { test=1 } \
		test && sub(/^[[:space:]]*r##"/, "") { copy=1 } \
		copy && /^"##,/ { exit } copy' ../host/linux/tests/pixels.rs > build/gtk/disabled/pixels.contract
	@set -e; dir=build/gtk/disabled; for fixture in "$$dir/pixels.contract" tests/disabled-buttons.contract; do \
		build/contract --target linux "$$fixture" > "$$dir/app.h"; \
		$(HOSTCC) $(CFLAGS) -I. -I"$$dir" -DEX_MODERN_HOST -DEX_GTK_TEST \
			desktop/linux.c tests/disabled-gtk.c exact.c -o "$$dir/check" $$(pkg-config --cflags --libs gtk+-3.0) -lm; \
		G_DEBUG=fatal-criticals "$$dir/check" "$$(basename "$$fixture" .contract)"; \
	done

.PHONY: test-linux-local-resource
test-linux-local-resource: build/contract
	mkdir -p build/gtk/local-resource
	build/contract --target linux ../apps/notes/app.contract > build/gtk/local-resource/app.h
	$(HOSTCC) $(CFLAGS) -D_GNU_SOURCE -I. -Ibuild/gtk/local-resource tests/gtk-local-resource.c \
		-o build/gtk/local-resource/store $$(pkg-config --cflags --libs gtk+-3.0) -lm
	$(HOSTCC) $(CFLAGS) -D_GNU_SOURCE -I. -Ibuild/gtk/local-resource -DEX_MODERN_HOST \
		-DEX_LOCAL_RESOURCE_HOST -DEX_GTK_TEST desktop/linux.c tests/local-resource-gtk.c exact.c \
		-o build/gtk/local-resource/check $$(pkg-config --cflags --libs gtk+-3.0) -lm
	@set -e; data=$$(mktemp -d); trap 'rm -rf -- "$$data"' EXIT; \
		G_DEBUG=fatal-criticals XDG_DATA_HOME="$$data/unit" build/gtk/local-resource/store; \
		for phase in save reopen; do \
			G_DEBUG=fatal-criticals XDG_DATA_HOME="$$data/ui" build/gtk/local-resource/check $$phase; \
		done

.PHONY: test-linux-origin
test-linux-origin: build/contract
	mkdir -p build/gtk/origin
	build/contract --target linux ../apps/notes/fixtures/local/app.contract > build/gtk/origin/app.h
	$(HOSTCC) $(CFLAGS) -D_GNU_SOURCE -I. tests/gtk-origin-store.c -o build/gtk/origin/store $$(pkg-config --cflags --libs gtk+-3.0) -lm
	G_DEBUG=fatal-criticals build/gtk/origin/store
	$(HOSTCC) $(CFLAGS) -D_GNU_SOURCE -I. -Ibuild/gtk/origin -DEX_MODERN_HOST -DEX_LIST_HOST -DEX_GTK_TEST \
		desktop/linux.c tests/origin-gtk.c exact.c -o build/gtk/origin/check $$(pkg-config --cflags --libs gtk+-3.0) -lm
	@set -e; data=$$(mktemp -d); trap 'rm -rf -- "$$data"' EXIT; \
		for phase in add save reopen; do \
			G_DEBUG=fatal-criticals XDG_DATA_HOME="$$data" build/gtk/origin/check $$phase; \
		done
	@set -e; data=$$(mktemp -d); trap 'rm -rf -- "$$data"' EXIT; \
		for case in origin-collection origin-collection-set; do \
			dir=build/gtk/$$case; mkdir -p "$$dir" "$$data/$$case"; \
			cp ../contract/corpus/$$case.contract "$$dir/app.contract"; \
			echo '{"app":{"id":"com.exact.rows","name":"Notes"}}' > "$$dir/app.json"; \
			build/contract --target linux "$$dir/app.contract" > "$$dir/app.h"; \
			$(HOSTCC) $(CFLAGS) -D_GNU_SOURCE -I. -I"$$dir" -DEX_MODERN_HOST -DEX_LIST_HOST -DEX_GTK_TEST \
				desktop/linux.c tests/origin-rows-gtk.c exact.c -o "$$dir/check" $$(pkg-config --cflags --libs gtk+-3.0) -lm; \
			for phase in edit reopen; do \
				G_DEBUG=fatal-criticals XDG_DATA_HOME="$$data/$$case" "$$dir/check" $$phase; \
			done; \
		done
	mkdir -p build/gtk/books
	python3 -B tests/origin_books.py build/contract --gtk-header build/gtk/books/app.h
	$(HOSTCC) $(CFLAGS) -D_GNU_SOURCE -I. -Ibuild/gtk/books -DEX_MODERN_HOST -DEX_LIST_HOST -DEX_GTK_TEST \
		desktop/linux.c tests/origin-books-gtk.c exact.c -o build/gtk/books/check $$(pkg-config --cflags --libs gtk+-3.0) -lm
	@set -e; data=$$(mktemp -d); trap 'rm -rf -- "$$data"' EXIT; \
		G_DEBUG=fatal-criticals XDG_DATA_HOME="$$data" build/gtk/books/check

# These tests start a private bus and keyring. Only one issuer can own
# the original app's loopback port at a time.
.PHONY: test-linux-account test-linux-account-accessibility
test-linux-account: test-account-model
	HOSTCC="$(HOSTCC)" CFLAGS="$(CFLAGS)" python3 -B tests/gtk-account-oauth.py
	@set -e; for mode in memory service; do \
		opt=""; if [ "$$mode" = service ]; then opt="-DEX_ACCOUNT_SERVICE_TEST"; fi; \
		$(HOSTCC) $(CFLAGS) -D_GNU_SOURCE -I. $$opt tests/gtk-account-store.c -o build/gtk/account/$$mode \
			$$(pkg-config --cflags --libs gio-2.0 gmodule-2.0); \
	done
	G_DEBUG=fatal-criticals build/gtk/account/memory
	G_DEBUG=fatal-criticals sh tests/account-session.sh build/gtk/account/service
	$(HOSTCC) $(CFLAGS) -D_GNU_SOURCE -I. -Ibuild/gtk/account -DEX_MODERN_HOST -DEX_LIST_HOST -DEX_GTK_TEST \
		desktop/linux.c tests/account-gtk.c exact.c -o build/gtk/account/check \
		$$(pkg-config --cflags --libs gtk+-3.0 gio-unix-2.0 gmodule-2.0 libcurl) -lm
	G_DEBUG=fatal-criticals sh tests/account-session.sh xvfb-run -a python3 -B tests/account-gtk.py build/gtk/account/check

test-linux-account-accessibility: test-linux-account
	G_DEBUG=fatal-criticals sh tests/account-session.sh xvfb-run -a /usr/bin/python3 -B tests/account-accessibility.py build/gtk/account/check
	$(if $(RUST_IDP),G_DEBUG=fatal-criticals sh tests/account-session.sh xvfb-run -a /usr/bin/python3 -B tests/account-accessibility.py build/gtk/account/check "$(RUST_IDP)")

test-linux: test-linux-box test-linux-frame test-linux-persist test-linux-events test-linux-expr test-linux-editor test-linux-fields test-linux-disabled test-linux-origin test-linux-local-resource
	@set -e; for name in $(APPS); do \
		dir=build/gtk/$$name; mkdir -p "$$dir"; \
		build/contract --target linux "../apps/$$name/app.contract" > "$$dir/app.h"; \
		extra=""; deps="gtk+-3.0"; \
		if grep -q '^#define EX_HTTP_SOURCES ' "$$dir/app.h"; then \
			extra="$$extra -DEX_HTTP_HOST"; deps="$$deps libcurl"; fi; \
		if grep -q '^#define EX_PERSIST ' "$$dir/app.h"; then extra="$$extra -DEX_PERSIST_HOST"; fi; \
		if grep -q '^#define EX_LISTS ' "$$dir/app.h"; then extra="$$extra -DEX_LIST_HOST"; fi; \
		if grep -q '^#define EX_SVG_ASSETS ' "$$dir/app.h"; then extra="$$extra -DEX_SVG_ASSET_HOST"; deps="$$deps gmodule-2.0"; fi; \
		if grep -q '^#define EX_STOCK ' "$$dir/app.h"; then extra="$$extra -DEX_STOCK_HOST"; deps="$$deps gmodule-2.0 gio-unix-2.0"; fi; \
		if grep -q '^#define EX_FRAME ' "$$dir/app.h"; then extra="$$extra -DEX_FRAME_HOST"; deps="$$deps gmodule-2.0 gio-unix-2.0"; fi; \
		if grep -q '^#define EX_KOMA ' "$$dir/app.h"; then extra="$$extra -DEX_KOMA_HOST"; fi; \
		if grep -q '^#define EX_SENTRY ' "$$dir/app.h"; then extra="$$extra -DEX_SENTRY_HOST"; deps="$$deps libcurl"; fi; \
		if grep -q '^#define EX_WEBVIEW ' "$$dir/app.h"; then extra="$$extra -DEX_WEBVIEW_HOST"; deps="$$deps webkit2gtk-4.1"; fi; \
		if grep -q '^#define EX_VIEWER ' "$$dir/app.h"; then extra="$$extra -DEX_VIEWER_HOST"; deps="$$deps libcurl"; fi; \
		if grep -q '^#define EX_TERMINAL ' "$$dir/app.h"; then extra="$$extra -DEX_TERMINAL_HOST"; fi; \
		if grep -q '^#define EX_LOCAL_CHAT ' "$$dir/app.h"; then extra="$$extra -DEX_LOCAL_CHAT_HOST"; fi; \
		if grep -q '^#define EX_CHAT_HISTORY ' "$$dir/app.h"; then extra="$$extra -DEX_CHAT_HISTORY_HOST"; deps="$$deps libwebp"; fi; \
		if grep -q '^#define EX_PLAYER ' "$$dir/app.h"; then extra="$$extra -DEX_PLAYER_HOST"; deps="$$deps gstreamer-1.0 gstreamer-app-1.0 gstreamer-video-1.0"; fi; \
		if grep -q '^#define EX_SDUI ' "$$dir/app.h"; then extra="$$extra -DEX_SDUI_HOST"; fi; \
		if grep -q '^#define EX_FIELDBOOK ' "$$dir/app.h"; then extra="$$extra -DEX_FIELDBOOK_HOST"; fi; \
		if grep -q '^#define EX_FILES ' "$$dir/app.h"; then extra="$$extra -DEX_FILES_HOST"; deps="$$deps libwebp"; fi; \
		if grep -q '^#define EX_SHEET ' "$$dir/app.h"; then $(BUN) sheet.mjs "$$dir/sheet.js" --header; extra="$$extra -DEX_SHEET_HOST"; deps="$$deps javascriptcoregtk-4.1"; fi; \
		if grep -q '^#define EX_SHOP ' "$$dir/app.h"; then extra="$$extra -DEX_SHOP_HOST"; fi; \
		if grep -q '^#define EX_CALTRAIN ' "$$dir/app.h"; then extra="$$extra -DEX_CALTRAIN_HOST"; fi; \
		if grep -q '^#define EX_DUO ' "$$dir/app.h"; then extra="$$extra -DEX_DUO_HOST"; fi; \
		if grep -q '^#define EX_BADGE ' "$$dir/app.h"; then extra="$$extra -DEX_BADGE_HOST"; fi; \
		$(HOSTCC) $(CFLAGS) -I. -I"$$dir" -DEX_MODERN_HOST -DEX_GTK_TEST $$extra \
			desktop/linux.c desktop/linux-test.c exact.c -o "$$dir/check" \
			$$(pkg-config --cflags --libs $$deps) -lm; \
		"$$dir/check" "$$name"; \
	done

# Inventory the original entry points without substituting a demo when a
# feature is missing. Exit with a failure if any source cannot run.
.PHONY: examples
GAMES = chronobounce plant-life vector-swarm
examples: sources = $(filter-out $(addprefix ../apps/,$(addsuffix /app.contract,$(GAMES))),$(wildcard ../apps/*/app.contract))
examples: build/contract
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

.PHONY: test-samples
test-samples: build/contract
	@set -e; for name in notes apple-list apple-tabs; do \
		dir=build/samples/$$name; src=../apps/$$name; moved=$$dir/renamed; mkdir -p "$$moved"; \
		cp "$$src/app.json" "$$moved/"; \
		if test -f "$$src/app.forma"; then cp "$$src/app.forma" "$$moved/"; fi; \
		if test -d "$$src/data"; then cp -R "$$src/data" "$$moved/"; fi; \
		SAMPLE_DATA=1 build/contract "$$src/app.contract" > "$$dir/original.h"; \
		grep -q '^#define EX_SAMPLE_DATA ' "$$dir/original.h"; \
		sed 's|https://|https://other.|g' "$$src/app.contract" > "$$moved/app.contract"; \
		SAMPLE_DATA=1 build/contract "$$moved/app.contract" > "$$dir/remote.h"; \
		grep -q '^#define EX_HTTP_SOURCES ' "$$dir/remote.h"; \
		awk '/^  title: string,/ { print "  extra: string," } { print }' "$$src/app.contract" > "$$moved/app.contract"; \
		SAMPLE_DATA=1 build/contract "$$moved/app.contract" > "$$dir/remote.h"; \
		grep -q '^#define EX_HTTP_SOURCES ' "$$dir/remote.h"; \
		sed -e 's/allNotes(/rowsForUser(/g' -e 's/page(/nextRows(/g' -e 's/products(/inventory(/g' \
			"$$src/app.contract" > "$$moved/app.contract"; \
		SAMPLE_DATA=0 build/contract "$$moved/app.contract" > "$$dir/remote.h"; \
		grep -q '^#define EX_HTTP_SOURCES ' "$$dir/remote.h"; \
		SAMPLE_DATA=1 build/contract "$$moved/app.contract" > "$$dir/app.h"; \
		grep -q '^#define EX_SAMPLE_DATA ' "$$dir/app.h"; \
		$(HOSTCC) $(CFLAGS) -I. -I"$$dir" exact.c tests/samples.c -o "$$dir/check" -lm; \
		"$$dir/check" "$$name"; \
	done

.PHONY: test-shop-home
test-shop-home: build/contract
	@set -e; dir=build/shop-home; mkdir -p "$$dir"; \
	for mode in 1 0; do \
		SAMPLE_DATA=$$mode build/contract --target linux ../apps/shop/app.contract > "$$dir/app.h"; \
		$(HOSTCC) $(CFLAGS) -I. -I"$$dir" exact.c tests/shop-home.c -o "$$dir/check" -lm; \
		if test $$mode = 1; then "$$dir/check" local; else "$$dir/check"; "$$dir/check" full; fi; \
	done
