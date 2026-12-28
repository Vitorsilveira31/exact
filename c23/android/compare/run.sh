#!/usr/bin/env bash
# Compare original apps on the same Android API level, metrics and native Skia.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=${EXACT_ROOT:-$(cd "$here/../../.." && pwd)}
deps=${WIDGET_DEPS:-$root/c23/build/widget-deps}
sdk="$ANDROID_HOME/platforms/android-36/android.jar"
compiler=${KOTLINC:-kotlinc}
stdlib=${KOTLIN_STDLIB:-$(dirname "$(realpath "$(command -v "$compiler")")")/../lib/kotlin-stdlib.jar}
contract=${RUST_CONTRACT:-$root/target/host-dev/contract}
jni=${EXACT_ANDROID_JNI:?Set EXACT_ANDROID_JNI to the Linux libexact_android.so}
for file in "$sdk" "$stdlib" "$contract" "$jni" "$root/c23/build/contract"; do
    if [[ ! -r $file ]]; then echo "Missing $file" >&2; exit 2; fi
done
mkdir -p "$root/c23/build"
out=$(mktemp -d "${CAPTURE_DIR:-$root/c23/build}"/android-comparison.XXXXXXXX)
echo "Outputs in $out"
host="$out/host"
test="$out/test"
java="$out/java"
mkdir "$host" "$test" "$java"
javac --release 11 -encoding UTF-8 -cp "$sdk:$deps/*" -proc:none -d "$java" -h "$java" \
    "$root"/c23/android/*.java "$root"/c23/android/tests/*.java
javac --release 11 -encoding UTF-8 -cp "$sdk:$java:$deps/*" -proc:none -d "$test" \
    "$here"/{SurfaceCapture,C23Render}.java

# Compare canvas content and native single-line fields with the keyboard closed.
src="$root/android/hybrid/app/src/main/java/exact/android"
shopt -s globstar
sources=()
for path in "$src"/**/*.kt; do
    case ${path##*/} in
        Tier2Shaper.kt|InputEditTextStub.kt|GestureControllerStub.kt|ChildOrderStub.kt|VirtualHitTestStub.kt|\
        FieldLengthStub.kt|ExactPredictiveBackStub.kt|ExactVideoControlsStub.kt|PlaybackServiceStub.kt|\
        RouteSheetsStub.kt|WindowSchemeStub.kt|LayoutPanStub.kt|\
        ExactDialogHostStub.kt|KeyboardMotionStub.kt|NodeViewsStub.kt|\
        ImageDataStub.kt|FrameTabsStub.kt|OptionGroupsStub.kt|OptionLinesStub.kt) continue;;
    esac
    if [[ ${path%/*} == "$src" ]]; then
        sources+=("$path")
    else
        case $path in
            */dialogs/RouteSheets.kt|*/scheme/WindowScheme.kt|*/pan/LayoutPan.kt|\
            */dialogs/ExactDialogHost.kt|*/dialogs/Alerts.kt|*/dialogs/SheetDetentState.kt|\
            */dialogs/SheetPredictiveBackState.kt|*/keyboard/KeyboardMotion.kt|*/order/NodeViews.kt|\
            *Stub.kt|*/predictiveback/*.kt|*/ChildOrder.kt|*/VirtualHitTest.kt|*/FieldLength.kt) sources+=("$path");;
        esac
    fi
done
kotlin=("$compiler" -jvm-target 17 -no-stdlib -no-reflect)
"${kotlin[@]}" -cp "$sdk:$stdlib" "${sources[@]}" -d "$host"
classpath="$sdk:$stdlib:$host:$test"
for lib in "$deps"/*.jar; do
    [[ $lib == *android-all-* ]] || classpath="$classpath:$lib"
done
"${kotlin[@]}" -cp "$classpath" -Xfriend-paths="$host" "$here/RustRender.kt" -d "$test"

render() {
    local impl=$1 classes=$2 libs=$3 entry=$4
    java -XX:ActiveProcessorCount=1 -XX:TieredStopAtLevel=1 -cp "$test:$classes:$deps/*" \
        -Dnotes="$root/apps/notes/data/notes.json" \
        -DlistData="$root/apps/apple-list/data" \
        -Dcontract="$app" -Doutdir="$dir/$impl" -Dplan="$dir/app.plan" -Djava.library.path="$libs" \
        -Drobolectric.graphicsMode=NATIVE -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps" \
        org.junit.runner.JUnitCore "$entry"
}

for app in hello apple-tabs apple-alerts notes apple-fields apple-list studio apple-gestures; do
    dir="$out/$app"
    mkdir "$dir"
    source="$root/apps/$app/app.contract"
    "$contract" build "$source" --target android -o "$dir/app.plan" --json > "$dir/build.json"
    "$root/c23/build/contract" --target android "$source" > "$dir/app.h"
    "${CC:-cc}" -std=c23 -shared -fPIC -I"$root/c23" -I"$dir" -I"$java" \
        -I"$JAVA_HOME/include" -I"$JAVA_HOME/include/linux" \
        "$root/c23/exact.c" "$root/c23/android/bridge.c" -lm -o "$dir/libexact.so"
    render rust "$host:$stdlib" "$(dirname "$(realpath "$jni")")" exact.android.RustRender
    render c23 "$java" "$dir" dev.exact.c23.C23Render
done
python3 "$here/compare.py" "$out"
