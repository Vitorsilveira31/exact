# Builds a library for each of the app's modules in Rust (LLP 1172.008.003 D3). `build.sh` sources
# this file when the staged Kotlin calls one.

echo "[2d/6] Building the app's modules in Rust..." >&3
require_ndk
CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER="$clang" CC_aarch64_linux_android="$clang" \
    CXX_aarch64_linux_android="$clang++" AR_aarch64_linux_android="$ar_bin" ANDROID_NDK_ROOT="$ndk" \
    host_tool exact-android-tool build-rust-modules "$stage/assets/app.plan" "$app_dir" \
    "$storage/rust" "$stage/unstripped"
for library in "$stage/unstripped"/libexact_module_*.so; do
    "$strip_bin" --strip-all -o "$stage/lib/arm64-v8a/${library##*/}" "$library"
done
