# Shop item entry on Android

[ShopEntry.kt](ShopEntry.kt) mounts the original Kotlin item-entry view
in the C23 activity's API 35 window. A `ContextThemeWrapper` gives the
Kotlin view the DeviceDefault light theme of its hybrid host.
It compares the 370 × 44
pixel surfaces with the field empty and after typing. It also compares
the input type, keyboard action and prompt. Submitting from the keyboard
or button must set the search query to the result of the original Kotlin
item-code module. The button case includes accented letters and ß to
check that only ASCII letters change case. A hardware Enter key must
submit once on release and preserve the provider's Unicode trimming rules.
The test uses the local catalogue without a network connection.
Remote search results and the Rust scene renderer remain outside this
component test, which is excluded from the full-screen comparison count.

Follow the [widget setup](../tests/README.md), build the C23 compiler
and set `KOTLINC` and `KOTLIN_STDLIB` as in the [comparison setup](README.md).
Run in Bash from `c23/` with Android SDK platform 36 installed.

```bash
export PATH="$JAVA_HOME/bin:$PATH"
export SDK_PLATFORM=android-36
bash android/tests/widgets.sh shop
deps=${WIDGET_DEPS:-$PWD/build/widget-deps}
sdk="$ANDROID_HOME/platforms/$SDK_PLATFORM/android.jar"
widgets="$PWD/build/widgets"
out="$widgets/shop"
javac --release 11 -proc:none -cp "$sdk:$deps/*" -d "$out" android/compare/SurfaceCapture.java
classpath="$sdk:$KOTLIN_STDLIB:$out:$widgets"
for jar in "$deps"/*.jar; do
    [[ $jar == *android-all-* || $jar == *kotlin-stdlib* ]] || classpath="$classpath:$jar"
done
"$KOTLINC" -jvm-target 17 -no-stdlib -no-reflect -cp "$classpath" -d "$out" \
    ../android/hybrid/app/src/main/java/exact/android/nativeviews/ExactNativeApi.kt \
    ../apps/shop/modules/item-entry/android/ItemEntry.kt \
    ../apps/shop/modules/item-code/android/ItemCode.kt android/compare/ShopEntry.kt
java -cp "$out:$widgets:$KOTLIN_STDLIB:$deps/*" -Dcontract=shop -Doutdir="$out" \
    -Djava.library.path="$out" -Drobolectric.offline=true -Drobolectric.dependency.dir="$deps" \
    org.junit.runner.JUnitCore dev.exact.c23.ShopEntry
```

## Emulator replay

The full-screen comparison uses an ARM64 API 37 emulator with a 402 × 968
display at 160 dpi. The Rust host uses Tier 2 text. Its HTTP origin serves
the [recorded catalogue](../../../apps/shop/data) from loopback and returns
HTTP 204 for image requests. The C23 host reads the bundled catalogue.
This compares the image placeholders and their layout. It does not exercise
photo decoding or a live store.

Capture Home, open Cart, open Search and return to Home. Open Outer Layers
and then Hearthline Jacket. Check the expected labels before capturing each
screen. Compare two consecutive stable frames in each host, excluding only
the Android system bars. The six pairs cover 402 × 920 RGBA pixels each.
Keep them separate from the Robolectric suite and the component test.
