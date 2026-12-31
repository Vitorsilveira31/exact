#!/usr/bin/env bash
# Run from c23/ via make test-android. A fresh JVM loads each app's JNI.
set -eu
deps=${WIDGET_DEPS:-$PWD/build/widget-deps}
if [[ ! -d "$deps" || $# == 0 ]]; then
    echo 'Provide the offline Robolectric dependencies and apps described in android/tests/README.md' >&2
    exit 2
fi
export PATH="$JAVA_HOME/bin:$PATH"
sdk="$ANDROID_HOME/platforms/${SDK_PLATFORM:-android-35}/android.jar"
case $(uname -s) in
    Darwin) jni=darwin; suffix=dylib ;;
    Linux) jni=linux; suffix=so ;;
    *) echo 'Run the widget tests on Linux or macOS.' >&2; exit 2 ;;
esac
if [[ ! -r "$sdk" ]]; then
    echo "Missing $sdk. Set SDK_PLATFORM to an installed Android platform." >&2
    exit 2
fi
read -r -a compiler <<< "${HOSTCC:-cc}"
out=$PWD/build/widgets
mkdir -p "$out"
ZXING=${ZXING:-../apps/stocktake/modules/labels/android/core-3.5.3.jar}
javac --release 11 -encoding UTF-8 -cp "$sdk:$deps/*" \
    -proc:none -d "$out" -h "$out" android/*.java android/tests/*.java

run_widget_test() {
    source="../apps/$1/app.contract"
    suite=Widgets
    if test "$1" = selection; then source=android/tests/selection.contract; fi
    if test "$1" = persist; then
        source=tests/persist/app.contract
        suite=SettingsFixture
    fi
    if test "$1" = input-hints; then source=tests/input-hints.contract; suite=InputHintsFixture; fi
    if test "$1" = tap-positions; then source=../contract/tests/fixtures/tap-positions.contract; suite=TapPositionsFixture; fi
    if test "$1" = password; then source=../host/windows/tests/password.contract; suite=InputHintsFixture; fi
    case "$1" in worker-use|worker-empty-list|worker-instance|worker-instance-args|worker-list-construction|worker-lists|worker-now-screen|worker-records|worker-routes|worker-search)
        source="../contract/corpus/${1#worker-}.contract"
        if test "$1" = worker-use; then source=../contract/corpus/use/app.contract; fi
        suite=WorkerFixture
        ;;
    esac
    case "$1" in surface-empty|surface-short|surface-named|surface|canvas)
        source="../contract/corpus/$1.contract"
        suite=SurfaceFixture
        ;;
    esac
    case "$1" in corpus-let|corpus-insets|corpus-accessibility|corpus-tabs)
        source="../contract/corpus/${1#corpus-}.contract"
        suite=ActionsFixture
        ;;
    esac
    if test "$1" = web-fixture/events; then suite=EventsFixture; fi
    if test "$1" = web-fixture/expr; then suite=ExprFixture; fi
    case "$1" in web-fixture/nodes|web-fixture/wprops) suite=ImageSourcesFixture ;; esac
    dir="$out/$1"
    graphics=LEGACY
    case "$1" in corpus-accessibility|corpus-tabs|selection) graphics=NATIVE ;; esac
    if [[ "$suite" = SurfaceFixture ]]; then graphics=NATIVE; fi
    extra=
    if test "$1" = stocktake; then
        echo "8d8064c1636fdaef7189dd9055c7d59950a8940a12f2293956446ec3c109fd82  $ZXING" | shasum -a 256 -c - || return 1
        javac --release 11 -cp "$sdk:$ZXING:$out" \
            -proc:none -d "$out" android/stock/*.java || return 1
        graphics=NATIVE
        extra=:$ZXING
    fi
    # Native font metrics are needed for the Forma button heights and icon bounds.
    case "$1" in apple-text|apple-vectors|apple-images|apple-navigation|forma-starter|product-tabs|tier2-text|surface-meter|badge|frame|live-video|surface-terminal|web-fixture|chat|sdui-demo|fieldbook|files|shop|caltrain|duo-lab) graphics=NATIVE ;; esac
    mkdir -p "$dir" || return 1
    if test "$1" = item-entry; then
        # Supply the original module declarations and implementations without the shop catalog.
        cp android/tests/item-entry/app.{contract,json} "$dir/" || return 1
        mkdir -p "$dir/modules" || return 1
        cp -R ../apps/shop/modules/item-{entry,code} "$dir/modules/" || return 1
        source="$dir/app.contract"
    fi
    case "$1" in logical-box-inline|logical-box-original|logical-box-live|logical-box-class|logical-box-fallback)
        python3 -B tests/native_box.py --extract "$dir" --case "${1#logical-box-}" || return 1
        source="$dir/app.contract"
        suite=LogicalBoxFixture
        ;;
    esac
    if [[ "$1" = editor || "$1" = editor-multiline ]]; then
        args=(--extract "$dir")
        if [[ "$1" = editor-multiline ]]; then args+=(--multiline); fi
        python3 -B tests/native_editor.py "${args[@]}" || return 1
        source="$dir/app.contract"
        suite=EditorFixture
    fi
    if test "$1" = sheet; then
        "${BUN:-bun}" sheet.mjs "$dir/sheet.js" || return 1
        (cd "$dir" && "${BUN:-bun}" -e '
            import "./sheet.js";
            const {calculate,sortRows,stock}=globalThis.exactSheet;
            const text="2\t3\n1\t1";
            const cell={row:0,column:0,text:"=B1+3",fill:"",height:1,width:1};
            const order=sortRows(["2","1"]);
            const sorted={...cell,height:2,text:order.ascending,fill:"sort"};
            const table=edits=>calculate(text,edits,false,[],0);
            if (!calculate(stock,[],false,[],0).rows.length) throw Error("Missing Stock.tsv");
            await Bun.write("replies.json",JSON.stringify({input:{text,csv:false},
                order,initial:table([]),sorted:table([sorted]),edited:table([cell]),
                cleared:table([{...cell,text:"",fill:"clear"}])}));
        ') || return 1
    fi
    build/contract --target android "$source" > "$dir/app.h" || return 1
    "${compiler[@]}" -std=c23 -shared -fPIC -I. -I"$dir" -I"$out" -I"$JAVA_HOME/include" \
        -I"$JAVA_HOME/include/$jni" exact.c android/bridge.c -lm -o "$dir/libexact.$suffix" || return 1
    cases=false
    if test "$1" = koma; then cases="false true"; fi
    for button in $cases; do
        java -cp "$out:$deps/*$extra" -Dcontract="$1" -Djava.library.path="$dir" \
            -Dkoma.button="$button" -Drobolectric.graphicsMode="$graphics" \
            -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps" \
            org.junit.runner.JUnitCore "dev.exact.c23.$suite" || return 1
    done
}
errors=0
for name in "$@"; do
    if [[ ! $name =~ ^(web-fixture/(events|expr|nodes|wprops)|[a-z0-9][a-z0-9-]*)$ ]]; then
        echo "Invalid example name: $name" >&2
        exit 2
    fi
    echo "$name"
    if [[ "$name" = logical-box ]]; then
        for kind in inline original live class fallback; do
            run_widget_test "logical-box-$kind" || errors=1
        done
        continue
    fi
    run_widget_test "$name" || errors=1
    if [[ "$name" = shop ]]; then
        run_widget_test item-entry || errors=1
    fi
    if [[ "$name" = tier2-text ]]; then
        run_widget_test selection || errors=1
    fi
    if [[ "$name" = editor ]]; then
        run_widget_test input-hints || errors=1
        run_widget_test password || errors=1
    fi
done
exit "$errors"
