# A development APK can use the connected device's first supported ABI.
development=$all_features
if [ -z "${abis+x}" ]; then
    abis=$app_abis
    if [ "$all_features" = 1 ] && { [ "$abis" = arm64-v8a,armeabi-v7a ] || [ "$abis" = armeabi-v7a,arm64-v8a ]; }; then
        adb="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}/platform-tools/adb"
        [ -x "$adb" ] || adb=adb
        device=$("$adb" shell getprop ro.product.cpu.abilist 2>/dev/null | tr -d '\r' || true)
        for name in $(printf '%s' "$device" | tr ',' ' '); do
            case "$name" in
                arm64-v8a|armeabi-v7a) abis=$name; break ;;
            esac
        done
    fi
fi
case "$abis" in
    arm64-v8a) ;;
    armeabi-v7a|armeabi-v7a,arm64-v8a|arm64-v8a,armeabi-v7a)
        if [ "$installed" = 1 ] || [ -n "$play_input$export_kit" ]; then
            echo "armeabi-v7a needs a direct APK build from source." >&2
            exit 2
        fi
        all_features=0 ;;
    *) echo "Invalid Android ABIs '$abis'. List arm64-v8a or armeabi-v7a once each, separated by commas." >&2; exit 2 ;;
esac

select_compiler() {
    case "$abi" in
        arm64-v8a)
            rust_target=aarch64-linux-android
            clang_target=$rust_target ;;
        armeabi-v7a)
            rust_target=armv7-linux-androideabi
            clang_target=armv7a-linux-androideabi ;;
    esac
    clang="$ndk/toolchains/llvm/prebuilt/$ndk_host/bin/$clang_target${api_level}-clang"
}

check_compilers() (
    [ "$installed" = 0 ] || exit 0
    for abi in $(printf '%s' "$abis" | tr ',' ' '); do
        select_compiler
        require_ndk
    done
)

select_target() {
    select_compiler
    rustflags=$common_flags
    page_size=16384
    if [ "$abi" = armeabi-v7a ]; then
        page_size=4096
        rustflags=$(printf '%s' "$common_flags" | sed 's/max-page-size=16384/max-page-size=4096/')
    fi
    suffix=$(printf '%s' "$rust_target" | tr '-' '_')
    upper=$(printf '%s' "$suffix" | tr '[:lower:]' '[:upper:]')
    export "CARGO_TARGET_${upper}_LINKER=$clang" "CC_$suffix=$clang" "AR_$suffix=$ar_bin"
}
