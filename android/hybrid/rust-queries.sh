# The live queries of an app whose data is a Rust crate. `build.sh` sources this file once
# `plan-features.sh` has read the app's features. An app without such a crate takes none of these steps.

rust_queries=0
if grep -qx 'rust_queries=1' "$stage/providers.meta"; then
    if [ "$installed" = 1 ] || [ -n "$export_kit" ]; then
        echo "Live Rust queries need a standalone Android build from a checkout or exports from app.ts." >&2
        exit 1
    fi
    rust_queries=1
    has_ibc=0
    all_features=0
fi

query_flags() {
    if [ "$rust_queries" = 1 ]; then
        # The outer library exports JNI methods from its host dependency and unwinds a query panic.
        rustflags="--cfg exact_rust_sources $rustflags"
        exclude_libs=""
        frame_flags=""
    else
        rustflags="$rustflags -C force-unwind-tables=no"
        frame_flags=" -C link-arg=-Wl,--no-eh-frame-hdr"
    fi
}

# Links the app's data crate and the host into one library.
query_library() (
    export EXACT_ROOT="$root" EXACT_ANDROID_QUERY_TARGET="${rust_target:-aarch64-linux-android}" RUSTFLAGS="$rustflags"
    # The query builder runs Cargo in the app's data crate.
    target_dir=${CARGO_TARGET_DIR:-$root/target}
    case "$target_dir" in
        /*) ;;
        *) target_dir="$PWD/$target_dir" ;;
    esac
    if [ -n "${EXACT_ANDROID_TOOLS:-}" ]; then
        set -- "$EXACT_ANDROID_TOOLS" --android-tool exact-android-tool
    else
        set -- "$target_dir/host-dev/exact-android-tool"
    fi
    # shellcheck disable=SC2086
    set -- "$@" build-queries "$app_dir" "$stage" "$target_dir" "$profile" $cargo_feature_flags
    run_locked_cdylib_build "$android_lock" "$stage/unstripped/libexact_android.so" "$links" "$jni_map_file" "$@"
)
