# Run from the checkout root with make -f host/trials/watchos/Makefile.
src := host/trials/watchos
out := target/watch-trial
contract := target/debug/contract build
export CARGO_TARGET_DIR := target
flags := ['--cfg','exact_root_settings','--cfg','exact_canvas_images','--cfg','exact_typography']

.PHONY: test companion observe

define copy_scene
import json, pathlib, shutil
with open("$(out)/build.jsonl") as build:
    scene, = (pathlib.Path(row["out_dir"]) for row in map(json.loads, build)
              if row["reason"] == "build-script-executed" and "#exact-scene@" in row["package_id"])
for file in ("Scene.h", "Scene.swift"):
    shutil.copy(scene / file.replace("Scene", "Scene-images-typography"), "$(out)/" + file)
endef
export copy_scene

test:
	mkdir -p $(out)
	cargo build --locked -p contract
	cargo rustc --config "build.rustflags=$(flags)" --locked -p exact-apple-session --lib --crate-type staticlib --message-format=json-render-diagnostics > $(out)/build.jsonl
	python3 -c "$$copy_scene"
	$(contract) $(src)/Counter.contract -o $(out)/counter.plan
	$(contract) $(src)/Styled.contract -o $(out)/styled.plan
	$(contract) $(src)/Alarm.contract -o $(out)/alarm.plan
	$(contract) $(src)/workout/app.contract --entry watch -o $(out)/workout.plan
	swiftc -D WATCH_IMAGES -D WATCH_SYNC -I $(out) -import-objc-header apple/include/Session.h $(out)/Scene.swift \
		apple/watch/PhoneLink.swift apple/watch/WatchDriver.swift $(src)/Conformance.swift target/debug/libexact_apple_session.a -o $(out)/check
	$(out)/check $(out)/counter.plan $(out)/styled.plan $(out)/workout.plan $(out)/alarm.plan

companion:
	cargo build --locked -p exact-cli
	cd $(src)/workout && $(CURDIR)/target/debug/exact build ios --sdk simulator --out $(CURDIR)/$(out)

observe: companion
	python3 $(src)/observe.py
