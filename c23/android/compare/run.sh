#!/usr/bin/env bash
# Compare original apps on the same Android API level, metrics and native Skia.
set -euo pipefail
modules=(process-identity frame stocktake)
apps=("${modules[@]}" sentry koma sdui-demo apple-images apple-navigation product-tabs apple-appearance
      apple-list apple-text forma-starter studio notes apple-vectors hello apple-tabs apple-alerts apple-fields apple-gestures)
# The separate Files diagnostic must never contribute to the original app totals.
if [[ $# == 1 && $1 == --probe-files ]]; then
    apps=(files)
elif [[ $# == 1 && $1 == --modules-only ]]; then
    apps=("${modules[@]}")
elif [[ $# == 1 && $1 == --fixtures ]]; then
    apps=(web-fixture/tabs web-fixture/texts web-fixture/dialog-command)
elif [[ $# -gt 1 && $1 == --apps ]]; then
    seen=
    for app in "${@:2}"; do
        if [[ ! $app =~ ^[a-z0-9-]+$ || " ${apps[*]} " != *" $app "* ]]; then
            echo "Unknown comparison app: $app" >&2
            exit 2
        fi
        if [[ " $seen " == *" $app "* ]]; then
            echo "Repeated comparison app: $app" >&2
            exit 2
        fi
        seen+=" $app"
    done
    apps=("${@:2}")
elif [[ $# != 0 ]]; then
    echo "Usage: bash run.sh [--probe-files|--modules-only|--fixtures|--apps APP [APP ...]]" >&2
    exit 2
fi

here=$(cd "$(dirname "$0")" && pwd)
root=${EXACT_ROOT:-$(cd "$here/../../.." && pwd)}
deps=${WIDGET_DEPS:-$root/c23/build/widget-deps}
sdk="$ANDROID_HOME/platforms/android-36/android.jar"
compiler=${KOTLINC:-kotlinc}
stdlib=${KOTLIN_STDLIB:-$(dirname "$(realpath "$(command -v "$compiler")")")/../lib/kotlin-stdlib.jar}
contract=${RUST_CONTRACT:-$root/target/host-dev/contract}
android_tool=${EXACT_ANDROID_TOOL:-$(dirname "$contract")/exact-android-tool}
core_link=${EXACT_CORE_LINK:-$(dirname "$contract")/exact-core-link}
case $(uname -s) in
    Linux) platform=linux; suffix=so ;;
    Darwin) platform=darwin; suffix=dylib ;;
    *) echo "Run the Android comparisons on Linux or macOS." >&2; exit 2 ;;
esac
library=libexact_android.$suffix
jni=${EXACT_ANDROID_JNI:?Set EXACT_ANDROID_JNI to the host $library}
export PATH="$JAVA_HOME/bin:$PATH"
for file in "$sdk" "$stdlib" "$contract" "$android_tool" "$core_link" "$jni" "$root/c23/build/contract"; do
    if [[ ! -r $file ]]; then echo "Missing $file" >&2; exit 2; fi
done
mkdir -p "$root/c23/build"
out=$(mktemp -d "${CAPTURE_DIR:-$root/c23/build}"/android-comparison.XXXXXXXX)
echo "Outputs in $out"
java="$out/java"
mkdir "$java"
# All plans that use named Material styles request the same window sample.
# Generate the Kotlin side of the JNI signature as android/hybrid/build.sh does.
sizes=
plans=("${apps[@]}")
if [[ " ${apps[*]} " != *" apple-text "* ]]; then plans+=(apple-text); fi
for app in "${plans[@]}"; do
    dir="$out/$app"
    mkdir -p "$dir"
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
# The Bash shipped with macOS lacks globstar. Keep the source list ordered.
find -H "$src" -type f -name '*.kt' -print0 | LC_ALL=C sort -z > "$out/host-sources"
javac --release 11 -encoding UTF-8 -cp "$sdk:$deps/*" -proc:none -d "$java" -h "$java" \
    "$root"/c23/android/*.java "$root"/c23/android/tests/*.java
if [[ " ${apps[*]} " == *" stocktake "* ]]; then
    ZXING=${ZXING:-$root/apps/stocktake/modules/labels/android/core-3.5.3.jar}
    echo "8d8064c1636fdaef7189dd9055c7d59950a8940a12f2293956446ec3c109fd82  $ZXING" | shasum -a 256 -c -
    javac --release 11 -cp "$sdk:$ZXING:$java" -proc:none -d "$java" "$root"/c23/android/stock/*.java
fi

# Match the Kotlin sources selected by android/hybrid/build.sh for this plan.
# Reuse identical combinations. The stub and real implementations can have
# different Kotlin signatures, so compile RustRender against each host.
compile_host() {
    local sources path kotlin classpath lib tests extra=
    mkdir "$host" "$test"
    sources=("$out/WindowFont.kt")
    if [[ $app == stocktake ]]; then extra=:$ZXING; fi
    if [[ $app == sentry ]]; then sources+=("$src/clock/ExactWallClock.kt"); fi
    if [[ -d $dir/src ]]; then
        sources+=("$src/localcalls/ExactLocalCalls.kt")
        find "$dir/src" -type f -name '*.kt' -print0 | LC_ALL=C sort -z > "$dir/module-sources"
        while IFS= read -r -d '' path; do sources+=("$path"); done < "$dir/module-sources"
        if [[ -f $dir/src/nv_entry.kt ]]; then
            sources+=("$src"/nativeviews/*.kt)
        else
            sources+=("$src/nativeviews/ExactNativeApi.kt" "$src/ibex/ExactIbexBoot.kt")
        fi
    fi
    if [[ $linked == 1 ]]; then
        sources+=("$src/sources/RustSources.kt" "$src"/keyboard/{Shortcuts,KeyNames,KeySurface}.kt
            "$src/fields/FieldCommands.kt" "$src/lists/ListReveals.kt" "$src/press/ContextPress.kt"
            "$src/gestures/TapPositions.kt" "$src"/dialogs/{Popover,PopoverAnchor}.kt)
    fi
    while IFS= read -r -d '' path; do
        case ${path##*/} in
            ExactLocalCallsStub.kt) [[ ! -d $dir/src ]] || continue;;
            ExactWallClockStub.kt) [[ $app != sentry ]] || continue;;
            ExactIbexBootStub.kt) [[ ! -f $dir/app.ibc ]] || continue;;
            ExactNativeViewHostStub.kt) [[ ! -f $dir/src/nv_entry.kt ]] || continue;;
            RustSourcesStub.kt|ShortcutsStub.kt|KeySurfaceStub.kt|FieldCommandsStub.kt|ListRevealsStub.kt|\
            ContextPressStub.kt|TapPositionsStub.kt|PopoverStub.kt|PopoverAnchorStub.kt)
                [[ $linked == 0 ]] || continue
                sources+=("$path"); continue;;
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
    done < "$out/host-sources"
    kotlin=("$compiler" -jvm-target 17 -no-stdlib -no-reflect)
    "${kotlin[@]}" -cp "$sdk:$stdlib$extra" "${sources[@]}" -d "$host"
    javac --release 11 -encoding UTF-8 -cp "$sdk:$java:$deps/*" -proc:none -d "$test" \
        "$here"/{SurfaceCapture,C23Render,FilesRun,FrameExercise,StockRun}.java "$here/../tests/PhotoData.java"

    classpath="$sdk:$stdlib:$host:$test:$java"
    for lib in "$deps"/*.jar; do
        [[ $lib == *android-all-* ]] || classpath="$classpath:$lib"
    done
    tests=("$here"/{RustRender,ImageRun,NativeViewsRun}.kt)
    if [[ $app == process-identity ]]; then tests+=("$here"/{ModuleRun,IdentityRun}.kt); fi
    if [[ $app == sentry ]]; then tests+=("$here"/{ModuleRun,ReporterRun,ReporterProvider}.kt); fi
    "${kotlin[@]}" -cp "$classpath" -Xfriend-paths="$host" "${tests[@]}" -d "$test"
}

render() {
    local impl=$1 classes=$2 libs=$3 entry=$4
    java -XX:ActiveProcessorCount=1 -XX:TieredStopAtLevel=1 -cp "$test:$classes:$deps/*" \
        -Dnotes="$root/apps/notes/data/notes.json" \
        -DlistData="$root/apps/apple-list/data" \
        -Dcontract="$app" -Doutdir="$dir/$impl" -Dplan="$plan" -Djava.library.path="$libs" \
        -Drobolectric.graphicsMode=NATIVE -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps" \
        org.junit.runner.JUnitCore "$entry"
}

for app in "${apps[@]}"; do
    dir="$out/$app"
    source="$root/apps/$app/app.contract"
    flags=$("$core_link" --has-colour-roles --has-progress --has-link-role --has-app-sources "$dir/app.plan")
    [[ $flags =~ ^[01]\ [01]\ [01]\ [01]$ ]] || { echo "Unexpected host features for $app" >&2; exit 1; }
    read -r palette progress links linked <<< "$flags"
    variant=$palette$progress$links$linked
    runtime=
    if [[ $app == process-identity || $app == sentry || $app == frame || $app == stocktake ]]; then
        # GeneratedLocalCalls belongs to exactly one app. A worker's exports
        # come from the IBC file rather than a linked Rust source registry.
        variant=$app
        stage=("$dir/app.plan" "$root/apps/$app" "$dir/src")
        if [[ $app == process-identity || $app == sentry ]]; then
            [[ -s $dir/app.ibc ]] || { echo 'Missing app.ibc. Check the TypeScript tools.' >&2; exit 2; }
            stage+=("$dir/app.ibc")
            linked=0
        fi
        if [[ $app == stocktake ]]; then runtime=:$ZXING; fi
        if [[ $app == sentry ]]; then
            # Only test the startup reply. Never link or initialize a reporter SDK.
            mkdir "$dir/src"
            cp "$root/android/tool/src/LocalValues.kt" "$dir/src/"
        else
            "$android_tool" stage-native-views "${stage[@]}"
        fi
    fi
    host="$out/host-$variant"
    test="$out/test-$variant"
    if [[ ! -d $host ]]; then compile_host; fi
    if [[ $app == apple-vectors || $app == frame ]]; then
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
        -I"$JAVA_HOME/include" -I"$JAVA_HOME/include/$platform" \
        "$root/c23/exact.c" "$root/c23/android/bridge.c" -lm -o "$dir/libexact.$suffix"
    libs=$(dirname "$(realpath "$jni")")
    if [[ -d $dir/src ]]; then
        libs="$libs/modules"
        [[ -r "$libs/$library" ]] || { echo "Missing JNI for local modules" >&2; exit 2; }
    elif [[ $linked == 1 ]]; then
        libs="$libs/$app"
        [[ -r "$libs/$library" ]] || { echo "Missing linked provider for $app" >&2; exit 2; }
    fi
    plan="$dir/app.plan"
    if [[ $app == files ]]; then
        # Reproduce the refusal on the original plan before isolating its
        # fragment binding. Keep the original plan and C23 input unchanged.
        if render rust "$host:$stdlib" "$libs" exact.android.RustRender >"$dir/original.log" 2>&1; then
            echo "The original Files plan now opens. Include it in the ordinary comparison." >&2
            exit 1
        fi
        grep -F 'implement missing format-7 constructs: {"value.prop.href": 1}' "$dir/original.log" || {
            cat "$dir/original.log" >&2
            exit 1
        }
        echo 'Diagnostic only. Removing #reader from a temporary Rust input.' >&2
        mkdir "$dir/probe"
        cp "$root/apps/files/app.json" "$dir/probe/"
        sed 's/href="#reader"/href=""/' "$source" > "$dir/probe/app.contract"
        "$contract" build "$dir/probe/app.contract" --target android -o "$dir/probe/app.plan" --json >"$dir/probe/build.json"
        [[ $flags == "$("$core_link" --has-colour-roles --has-progress --has-link-role --has-app-sources "$dir/probe/app.plan")" ]]
        plan="$dir/probe/app.plan"
    fi
    if [[ $app == process-identity ]]; then
        # Run both hosts in one sandbox with the process-scoped module.
        render rust "$host:$stdlib:$java" "$libs:$dir" exact.android.IdentityRun
        continue
    fi
    entry=exact.android.RustRender
    if [[ $app == sentry ]]; then entry=exact.android.ReporterRun; fi
    render rust "$host:$stdlib$runtime" "$libs" "$entry"
    plan="$dir/app.plan"
    render c23 "$java$runtime" "$dir" dev.exact.c23.C23Render
done
python3 "$here/compare.py" "$out" "$@"
