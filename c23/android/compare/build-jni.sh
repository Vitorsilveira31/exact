#!/usr/bin/env bash
# Build the Rust reference libraries for the host JVM. Never used by a C23 APK.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "${EXACT_ROOT:-$here/../../..}"
export CARGO_INCREMENTAL=0 CARGO_PROFILE_DEV_DEBUG=0
export CARGO_TARGET_DIR=${CARGO_TARGET_DIR:-$PWD/target}
export RUSTFLAGS="--cfg exact_android_canvas --cfg exact_android_open_url --cfg exact_android_haptics
--cfg exact_android_share --cfg exact_orientationlock --cfg exact_native --cfg exact_android_child_order
--cfg exact_back_fence --cfg exact_field_length --cfg exact_android_diagnostics --cfg exact_dynamic_colours
--cfg exact_dialogs --cfg exact_invokers --cfg exact_single_line_inputs --cfg exact_vectors --cfg exact_canvas_images
--cfg exact_typography --cfg exact_vector_images --cfg exact_text_decoration --cfg exact_material_type
--cfg exact_hrefs --cfg exact_android_image_events --cfg exact_android_image_sizes --cfg exact_route_sheets"
RUSTFLAGS=${RUSTFLAGS//$'\n'/ }
options=(--offline --locked -j 1 -p exact-android --lib)
if [[ $# -gt 1 || ($# == 1 && $1 != --providers-only && $1 != --modules-only) ]]; then
    echo "Usage: bash build-jni.sh [--providers-only|--modules-only]" >&2
    exit 2
fi
library=$(rustc --print file-names --crate-type cdylib --crate-name exact_android - </dev/null)
if [[ $# == 0 ]]; then cargo build "${options[@]}"; fi

# Isolate Cargo's output so enabling the worker cannot overwrite the plain JNI.
if [[ ${1:-} != --providers-only ]]; then
    RUSTFLAGS="$RUSTFLAGS --cfg exact_scene_admission --cfg exact_local_calls --cfg exact_native_views --cfg exact_wall_clock" \
        cargo build "${options[@]}" --features ibex-carrier,app-modules,clipboard-writer \
            --target-dir "$CARGO_TARGET_DIR/modules"
    mkdir -p "$CARGO_TARGET_DIR/debug/modules"
    cp "$CARGO_TARGET_DIR/modules/debug/$library" "$CARGO_TARGET_DIR/debug/modules/"
    if [[ $# != 0 ]]; then exit 0; fi
fi

# The source registry belongs to the app's cdylib. Compile the shared host
# once, then link the actual rlibs from this build, ignoring stale variants.
RUSTFLAGS+=" --cfg exact_rust_sources --cfg exact_scene_admission --cfg exact_android_shortcuts"
RUSTFLAGS+=" --cfg exact_key_routes --cfg exact_field_commands --cfg exact_list_reveals"
RUSTFLAGS+=" --cfg exact_context_events --cfg exact_popovers --cfg exact_popover_anchor"
mkdir -p "$CARGO_TARGET_DIR/debug"
out=$(cd "$CARGO_TARGET_DIR/debug" && pwd)
manifest=$(mktemp "$out/providers.XXXXXXXX")
trap 'rm -f -- "$manifest"' EXIT
cargo rustc "${options[@]}" --features clipboard-writer --crate-type rlib \
    --message-format=json-render-diagnostics > "$manifest"
python3 - "$manifest" "$here" "$out" "$library" <<'PY'
from pathlib import Path
import json, subprocess, sys

manifest, here, out, library = map(Path, sys.argv[1:])
with manifest.open() as stream:
    libs = [(row["target"]["name"], Path(file)) for row in map(json.loads, stream)
            if row["reason"] == "compiler-artifact"
            for file in row["filenames"] if file.endswith((".rlib", library.suffix))]
# Cargo can put each dependency in a separate output directory.
args = ["rustc", "--edition=2021", "--crate-type=cdylib", "-Cstrip=symbols"]
args.extend(f"-Ldependency={d}" for d in sorted({p.parent for _, p in libs}))
for crate in ("exact_android", "exact_plan"):
    paths = {path for name, path in libs if name == crate and path.suffix == ".rlib"}
    if len(paths) != 1:
        sys.exit(f"Expected one {crate} rlib, found {paths}")
    args.extend(["--extern", f"{crate}={paths.pop()}"])
for app in ("koma", "files"):
    (out / app).mkdir(exist_ok=True)
    result = subprocess.run([*args, "--cfg", app, here / "provider.rs",
                             "-o", out / app / library])
    if result.returncode:
        sys.exit(result.returncode)
PY
