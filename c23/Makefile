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

build/contract: contract.c exact.h | build
	$(HOSTCC) $(CFLAGS) contract.c -o $@

# APP may change to an older file. Keep the generated header's timestamp
# stable when the program is unchanged.
generate: build/contract
	build/contract "$(APP)" > build/app.new
	@cmp -s build/app.new build/app.h || mv build/app.new build/app.h

build/app.h: generate
	@test -f $@

headless: build/exact
build/exact: exact.c exact.h headless.c build/app.h
	$(CC) $(CFLAGS) -Ibuild exact.c headless.c -o $@

web: build/web/app.wasm
	$(BUN) web/shell.mjs > build/web/index.html
	cp web/host.js build/web/
build/web/app.wasm: exact.c exact.h build/app.h
	mkdir -p build/web
	$(WASMCC) $(WASMFLAGS) -Ibuild exact.c -o $@

linux: build/exact-linux
build/exact-linux: desktop/linux.c exact.c exact.h build/app.h
	$(CC) $(CFLAGS) -I. -Ibuild -o $@ desktop/linux.c exact.c $$(pkg-config --cflags --libs gtk+-3.0)

windows: build/exact-windows.exe
build/exact-windows.exe: desktop/windows.c exact.c exact.h build/app.h
	$(WINCC) $(CFLAGS) -I. -Ibuild -o $@ desktop/windows.c exact.c -mwindows -lcomctl32 -lgdi32

macos ios ios-device: generate
	$(MAKE) -C apple $@

android: generate
	$(MAKE) -C android

CORPUS = ../semantics/corpus
CASES = counter actions/if-else actions/last-write-wins actions/let actions/params \
        actions/refused-taps actions/swap actions/input-change views/when-else \
        text/length text/trim text/templates text/concat text/search text/compare actions/else-if derives/chain \
        views/testid-dynamic fns/basic fns/in-actions text/template-escapes text/controls
.PHONY: test
test: build/contract
	@errors=0; for f in $(addprefix $(CORPUS)/,$(CASES)) tests/limits tests/lists; do \
		echo "$$f"; \
		mkdir -p build/tests && \
		build/contract "$$f.contract" > build/tests/app.h && \
		$(HOSTCC) $(CFLAGS) -DEX_TEST -Ibuild/tests exact.c headless.c -o build/tests/test && \
		build/tests/test || errors=1; \
	done; exit $$errors
