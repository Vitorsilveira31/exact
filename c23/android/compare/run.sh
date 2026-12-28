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
android_tool=${EXACT_ANDROID_TOOL:-$(dirname "$contract")/exact-android-tool}
core_link=${EXACT_CORE_LINK:-$(dirname "$contract")/exact-core-link}
jni=${EXACT_ANDROID_JNI:?Set EXACT_ANDROID_JNI to the Linux libexact_android.so}
for file in "$sdk" "$stdlib" "$contract" "$android_tool" "$core_link" "$jni" "$root/c23/build/contract"; do
    if [[ ! -r $file ]]; then echo "Missing $file" >&2; exit 2; fi
done
mkdir -p "$root/c23/build"
out=$(mktemp -d "${CAPTURE_DIR:-$root/c23/build}"/android-comparison.XXXXXXXX)
echo "Outputs in $out"
java="$out/java"
mkdir "$java"
apps=(sdui-demo apple-images apple-navigation product-tabs apple-appearance apple-list apple-text forma-starter studio notes apple-vectors hello apple-tabs apple-alerts apple-fields apple-gestures)
# All plans that use named Material styles request the same window sample.
# Generate the Kotlin side of the JNI signature as android/hybrid/build.sh does.
sizes=
for app in "${apps[@]}"; do
    dir="$out/$app"
    mkdir "$dir"
    "$contract" build "$root/apps/$app/app.contract" --target android -o "$dir/app.plan" --json > "$dir/build.json"
    row=$("$core_link" --material-sp "$dir/app.plan")
    if [[ $row != 0 ]]; then
        if [[ ! $row =~ ^[0-9]+(,[0-9]+)*$ || (-n $sizes && $row != "$sizes") ]]; then
            echo "Unexpected Material sizes for $app" >&2
            exit 1
        fi
        sizes=$row
    fi
done
test -n "$sizes"
cp "$root/android/hybrid/app/src/material/WindowFont.kt" "$out/WindowFont.kt"
printf '\nprivate val materialSp = intArrayOf(%s)\n' "$sizes" >> "$out/WindowFont.kt"

# Compare canvas content and native single-line fields with the keyboard closed.
src="$root/android/hybrid/app/src/main/java/exact/android"
shopt -s globstar
javac --release 11 -encoding UTF-8 -cp "$sdk:$deps/*" -proc:none -d "$java" -h "$java" \
    "$root"/c23/android/*.java "$root"/c23/android/tests/*.java

# Match the Kotlin sources selected by android/hybrid/build.sh for this plan.
# Reuse identical combinations. The stub and real implementations can have
# different Kotlin signatures, so compile RustRender against each host.
compile_host() {
    local sources path kotlin classpath lib
    mkdir "$host" "$test"
    sources=("$out/WindowFont.kt")
    for path in "$src"/**/*.kt; do
        case ${path##*/} in
            ExactDynamicPaletteStub.kt) [[ $palette == 0 ]] || path="$src/colours/ExactDynamicPalette.kt"
                sources+=("$path"); continue;;
            ProgressStub.kt) [[ $progress == 0 ]] || path="$src/controls/Progress.kt"
                sources+=("$path"); continue;;
            LinkRoleStub.kt) [[ $links == 0 ]] || path="$src/links/LinkRole.kt"
                sources+=("$path"); continue;;
            WindowFont.kt|ExactSymbolStub.kt|ExactExternalLinkStub.kt|\
            ExactVectorRendererStub.kt|TextDecorationStub.kt|SceneOverflowStub.kt|WheelScrollStub.kt|ScrollSnapStub.kt|\
            Tier2Shaper.kt|InputEditTextStub.kt|GestureControllerStub.kt|ChildOrderStub.kt|VirtualHitTestStub.kt|\
            FieldLengthStub.kt|ExactPredictiveBackStub.kt|ExactVideoControlsStub.kt|PlaybackServiceStub.kt|\
            RouteSheetsStub.kt|WindowSchemeStub.kt|LayoutPanStub.kt|\
            ExactDialogHostStub.kt|KeyboardMotionStub.kt|NodeViewsStub.kt|\
            ImageStoreStub.kt|ImageEventsStub.kt|ImageSizesStub.kt|\
            ImageDataStub.kt|FrameTabsStub.kt|OptionGroupsStub.kt|OptionLinesStub.kt) continue;;
        esac
        if [[ ${path%/*} == "$src" ]]; then
            sources+=("$path")
        else
            case $path in
                */images/*.kt|*/symbols/ExactSymbolRenderer.kt|*/links/ExactExternalLink.kt|\
                */vectors/ExactVectorRenderer.kt|*/text/TextDecoration.kt|\
                */scroll/SceneOverflow.kt|*/scroll/WheelScroll.kt|*/scroll/ScrollSnap.kt|\
                */dialogs/RouteSheets.kt|*/scheme/WindowScheme.kt|*/pan/LayoutPan.kt|\
                */dialogs/ExactDialogHost.kt|*/dialogs/Alerts.kt|*/dialogs/SheetDetentState.kt|\
                */dialogs/SheetPredictiveBackState.kt|*/keyboard/KeyboardMotion.kt|*/order/NodeViews.kt|\
                *Stub.kt|*/predictiveback/*.kt|*/ChildOrder.kt|*/VirtualHitTest.kt|*/FieldLength.kt) sources+=("$path");;
            esac
        fi
    done
    kotlin=("$compiler" -jvm-target 17 -no-stdlib -no-reflect)
    "${kotlin[@]}" -cp "$sdk:$stdlib" "${sources[@]}" -d "$host"
    javac --release 11 -encoding UTF-8 -cp "$sdk:$java:$deps/*" -proc:none -d "$test" \
        "$here"/{SurfaceCapture,C23Render}.java "$here/../tests/PhotoData.java"

    classpath="$sdk:$stdlib:$host:$test"
    for lib in "$deps"/*.jar; do
        [[ $lib == *android-all-* ]] || classpath="$classpath:$lib"
    done
    "${kotlin[@]}" -cp "$classpath" -Xfriend-paths="$host" "$here"/{RustRender,ImageRun}.kt -d "$test"
}

render() {
    local impl=$1 classes=$2 libs=$3 entry=$4
    java -XX:ActiveProcessorCount=1 -XX:TieredStopAtLevel=1 -cp "$test:$classes:$deps/*" \
        -Dnotes="$root/apps/notes/data/notes.json" \
        -DlistData="$root/apps/apple-list/data" \
        -Dcontract="$app" -Doutdir="$dir/$impl" -Dplan="$dir/app.plan" -Djava.library.path="$libs" \
        -Drobolectric.graphicsMode=NATIVE -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps" \
        org.junit.runner.JUnitCore "$entry"
}

for app in "${apps[@]}"; do
    dir="$out/$app"
    source="$root/apps/$app/app.contract"
    flags=$("$core_link" --has-colour-roles --has-progress --has-link-role "$dir/app.plan")
    [[ $flags =~ ^[01]\ [01]\ [01]$ ]] || { echo "Unexpected host features for $app" >&2; exit 1; }
    read -r palette progress links <<< "$flags"
    host="$out/host-$palette$progress$links"
    test="$out/test-$palette$progress$links"
    if [[ ! -d $host ]]; then compile_host; fi
    if [[ $app == apple-vectors ]]; then
        mkdir "$dir/assets"
        "$android_tool" bake-vectors "$dir/app.plan" "$dir/assets/vectors.bin"
        "$JAVA_HOME/bin/jar" --create --file "$dir/vectors.apk" --no-manifest -C "$dir" assets
    fi
    if [[ $app == apple-images ]]; then
        mkdir -p "$dir/assets/app_assets"
        cp "$root/apps/$app/assets/sample.png" "$dir/assets/app_assets/"
        "$JAVA_HOME/bin/jar" --create --file "$dir/images.apk" --no-manifest -C "$dir" assets
    fi
    "$root/c23/build/contract" --target android "$source" > "$dir/app.h"
    "${CC:-cc}" -std=c23 -shared -fPIC -I"$root/c23" -I"$dir" -I"$java" \
        -I"$JAVA_HOME/include" -I"$JAVA_HOME/include/linux" \
        "$root/c23/exact.c" "$root/c23/android/bridge.c" -lm -o "$dir/libexact.so"
    render rust "$host:$stdlib" "$(dirname "$(realpath "$jni")")" exact.android.RustRender
    render c23 "$java" "$dir" dev.exact.c23.C23Render
done
python3 "$here/compare.py" "$out"
