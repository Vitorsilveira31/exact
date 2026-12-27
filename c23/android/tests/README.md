# Android widget tests

Run in `c23/` on Linux with Make, a C23 compiler, Maven, unzip, JDK 21
and Android SDK platform 35 (`JAVA_HOME` and `ANDROID_HOME` set).
The APK build has no Maven or Robolectric dependency.
Use Maven once to populate the test classpath, including Android 15.
AndroidX supplies its classes inside AAR archives.

```sh
deps=$PWD/build/widget-deps
mvn -B -f android/tests/pom.xml org.apache.maven.plugins:maven-dependency-plugin:3.8.1:copy-dependencies \
  -DoutputDirectory="$deps"
for lib in "$deps"/*.aar; do
    unzip -p "$lib" classes.jar > "${lib%.aar}.jar"
done
```

Compile the Activity and JNI declarations once. Each Contract has its own
shared library and JVM so no state or native bindings carry between cases.

The tests exercise light and dark vector pixels, tab navigation and history,
alert cancellation and resizing, per-field keyboard hints, hover events,
line clamping, text spans and reflow at three widths. Apple Tabs and
Apple Images use test connections installed before Activity startup.
The image case delays one reply to verify cancellation, shares downloads
across rows and tests native decoding, tint, scaling and removal. Process
Identity checks two refreshes without opening a connection.
Surface Meter checks pixels, taps, two-finger zoom and the unscaled level.
Apple List holds the first page pending during search, tests the 300 ms
delay and cancellation, then scrolls two synthetic pages of 30 rows each.
Apple Navigation follows internal links, button and system Back, header
visibility, scrolling and both adjustable sheets without opening an external URL.
Studio injects a local socket substitute before startup. It checks board
refreshes, delayed polling, HTTP 409, card selection and the JSON edit body.
Apple Gestures dispatches synthetic touch and multitouch events, including
hold cancellation, the inner scroll handoff and a drag to an empty list.

```sh
make build/contract
deps=$PWD/build/widget-deps
out=$PWD/build/widgets
mkdir -p "$out"
javac --release 11 -encoding UTF-8 -cp "$ANDROID_HOME/platforms/android-35/android.jar:$deps/*" \
    -proc:none -d "$out" -h "$out" android/*.java android/tests/*.java

run_widget_test() {
    source="../apps/$1/app.contract"
    dir="$out/$1"
    graphics=LEGACY
    case "$1" in apple-text|apple-vectors|apple-images|tier2-text|surface-meter) graphics=NATIVE ;; esac
    mkdir -p "$dir"
    build/contract "$source" > "$dir/app.h" &&
    cc -std=c23 -shared -fPIC -I. -I"$dir" -I"$out" -I"$JAVA_HOME/include" \
        -I"$JAVA_HOME/include/linux" exact.c android/bridge.c -lm -o "$dir/libexact.so" &&
    java -cp "$out:$deps/*" -Dcontract="$1" -Djava.library.path="$dir" \
        -Drobolectric.graphicsMode="$graphics" \
        -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps" \
        org.junit.runner.JUnitCore dev.exact.c23.Widgets
}
errors=0
for name in hello forma-starter apple-text apple-vectors apple-tabs product-tabs \
            apple-alerts apple-appearance apple-fields tier2-text process-identity apple-images \
            surface-meter apple-list apple-navigation studio apple-gestures; do
    echo "$name"
    run_widget_test "$name" || errors=1
done
test "$errors" = 0
```

Robolectric exercises the actual Activity, Android widgets and compiled C23
runtime through JNI. These checks cover behavior and selected layout and
pixel properties. Device rendering, the software keyboard and visual
parity still need verification on Android hardware.
