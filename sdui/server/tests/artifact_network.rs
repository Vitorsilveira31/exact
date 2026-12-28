//! Opens the artifact sheet of each mobile host on a simulator or an emulator. A document in it must
//! not reach a server on the same device (`LLP 1020` §2), and the app hears only the document's own
//! texts, within their limits (`LLP 1020` §3).

use std::fs;
use std::path::Path;
use std::process::Command;
use std::sync::Mutex;

/// Builds and runs the app in an empty folder with the bridge in it. The host library is a stub that
/// counts its calls, because the sheet uses none of its answers.
const IOS: &str = r#"
sdk=$(xcrun --sdk iphonesimulator --show-sdk-path)
target=arm64-apple-ios16.0-simulator
swift() { xcrun swiftc -sdk "$sdk" -target $target -parse-as-library -swift-version 5 "$@"; }
header=$root/sdui/include/exact_sdui.h
sed -n 's/.*\(exact_sdui_[a-z0-9_]*\)(.*/long \1_calls; long \1(void) { return ++\1_calls; }/p' \
  "$header" > stubs.c
printf '#include "%s"\nextern long exact_sdui_dismiss_artifact_sheet_calls;\n' "$header" > stubs.h
xcrun clang -isysroot "$sdk" -target $target -c stubs.c
swift -module-name ExactVectors -emit-library -static -emit-module \
  "$root/apple/vectors/swift/VectorRecord.swift" "$root/apple/vectors/swift/VectorView.swift"
mkdir -p Sheet.app
cat > Sheet.app/Info.plist <<'PLIST'
<plist version="1.0"><dict>
  <key>CFBundleExecutable</key><string>Sheet</string>
  <key>CFBundleIdentifier</key><string>com.exact.artifactsheet</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleVersion</key><string>1</string>
  <key>CFBundleShortVersionString</key><string>1</string>
  <key>UIApplicationSceneManifest</key><dict/>
  <key>UILaunchScreen</key><dict/>
</dict></plist>
PLIST
swift -import-objc-header stubs.h -I . stubs.o libExactVectors.a \
  bridge.swift "$root/sdui/apple/ArtifactSheetTests.swift" \
  "$root/host/macos/tests/NetworkRoads.swift" -o Sheet.app/Sheet
cp demo.html Sheet.app
codesign --force --sign - Sheet.app
xcrun simctl install "$device" Sheet.app
xcrun simctl launch --console "$device" com.exact.artifactsheet || true
"#;

/// `KOTLIN` or `JAVA` makes `classes.dex`, `stubs.c` and `$activity` between these two parts.
const ANDROID_TOOLS: &str = r#"
newest() { printf '%s\n' "$@" | sort -V | tail -1; }
unavailable() { echo "The Android sheet cannot run here (exit 77): $1" >&2; exit 77; }
: "${ANDROID_HOME:=$HOME/Library/Android/sdk}"
: "${JAVA_HOME:=/Applications/Android Studio.app/Contents/jbr/Contents/Home}"
export PATH="$JAVA_HOME/bin:$(newest "$ANDROID_HOME"/build-tools/*):$ANDROID_HOME/platform-tools:$PATH"
platform=$(newest "$ANDROID_HOME"/platforms/*)/android.jar
[ -z "$device" ] || export ANDROID_SERIAL="$device"
adb get-state > /dev/null || unavailable "name one online device in EXACT_ANDROID_SERIAL"
clang=$(newest "$ANDROID_HOME"/ndk/*/toolchains/llvm/prebuilt/*/bin/aarch64-linux-android26-clang)
[ -f "$clang" ] || unavailable "it needs the Android NDK"
"#;

/// The bridge in the package that an app uses.
const KOTLIN: &str = r#"
cache=$HOME/.gradle/caches/modules-2/files-2.1
webkit=$(newest "$cache"/androidx.webkit/webkit/*/*/*.aar)
[ -f "$webkit" ] || unavailable "androidx.webkit is not in the Gradle cache"
# Its nullness annotations are in a library of their own.
nullness=$(newest "$cache"/org.jspecify/jspecify/*/*/jspecify-?.?.?.jar)
[ -f "$nullness" ] || unavailable "org.jspecify is not in the Gradle cache"
unzip -o -q "$webkit" classes.jar
. "$root/android/hybrid/kotlin.sh"
(require_kotlin) || unavailable "it needs a Kotlin compiler"
kotlin() {
  if [ -n "$kotlin_compiler_cp" ]; then
    java -cp "$kotlin_compiler_cp" org.jetbrains.kotlin.cli.jvm.K2JVMCompiler "$@"
  else
    bash "$kotlinc" "$@"
  fi
}
cat > dialog.kt <<'KOTLIN'
package com.google.android.material.bottomsheet
open class BottomSheetDialog(context: android.content.Context) : android.app.Dialog(context)
KOTLIN
kotlin -no-stdlib -no-reflect -jvm-target 11 -d sheet.jar \
  -cp "$platform:classes.jar:$kotlin_stdlib:$nullness" \
  bridge.kt dialog.kt "$root/sdui/android/ArtifactSheetTests.kt"
d8 --min-api 26 --lib "$platform" --output . sheet.jar classes.jar "$kotlin_stdlib"
activity=dev.exact.sdui.ArtifactSheetTests
sed -n 's/.*external fun \(native[A-Za-z0-9]*\)(.*/long Java_dev_exact_sdui_ExactSduiBridge_\1(void) { return 1; }/p' \
  bridge.kt > stubs.c
"#;

/// The bridge of the demo app, which that app compiles with `javac` alone.
const JAVA: &str = r#"
mkdir -p java
cp bridge.java java/ExactSduiBridge.java
javac --release 11 -cp "$platform" -d classes \
  java/ExactSduiBridge.java "$root/apps/sdui-demo/android/SheetTests.java"
jar cf sheet.jar -C classes .
d8 --min-api 26 --lib "$platform" --output . sheet.jar
activity=dev.exact.sdui.SheetTests
sed -n 's/.* static native .* \(native[A-Za-z0-9]*\)(.*/static long \1_calls; long Java_dev_exact_sdui_ExactSduiBridge_\1(void) { return ++\1_calls; }/p' \
  bridge.java > stubs.c
echo 'long Java_dev_exact_sdui_SheetTests_dismissals(void) { return nativeDismissArtifactSheet_calls; }' >> stubs.c
"#;

const ANDROID_RUN: &str = r#"
mkdir -p lib/arm64-v8a
"$clang" -shared -o lib/arm64-v8a/libsdui_android.so stubs.c
cat > AndroidManifest.xml <<XML
<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="dev.exact.artifactsheet">
  <uses-sdk android:minSdkVersion="26" android:targetSdkVersion="35"/>
  <uses-permission android:name="android.permission.INTERNET"/>
  <application android:usesCleartextTraffic="true" android:extractNativeLibs="true">
    <activity android:name="$activity" android:exported="true"/>
  </application>
</manifest>
XML
aapt2 link -I "$platform" --manifest AndroidManifest.xml -o raw.apk
zip -q -r raw.apk classes.dex lib
zipalign -f -p 4 raw.apk sheet.apk
[ -f key ] || keytool -genkeypair -keystore key -storepass android -alias debug -keyalg RSA \
  -validity 10000 -dname "CN=Artifact sheet" 2> /dev/null
apksigner sign --ks key --ks-pass pass:android sheet.apk
# A run that was stopped leaves its app, signed with another key.
adb uninstall dev.exact.artifactsheet || true
adb install sheet.apk
adb logcat -c
adb shell am start -W -n "dev.exact.artifactsheet/$activity"
for _ in $(seq 90); do
  log=$(adb logcat -d -s ExactArtifactSheet AndroidRuntime:E)
  case $log in *ARTIFACT_SHEET_*|*FATAL*) break ;; esac
  sleep 1
done
echo "$log"
adb uninstall dev.exact.artifactsheet
"#;

/// The two Android tests share a device, an app name and its log.
static ANDROID_DEVICE: Mutex<()> = Mutex::new(());

/// The sheet passes as it is. Without each part of the jail, the document gets what the row names.
fn check(script: &str, device: &str, bridge: &str, name: &str, faults: &[(&str, &str, &str)]) {
    let root = Path::new(env!("CARGO_MANIFEST_DIR")).join("../..");
    let source = fs::read_to_string(root.join(bridge)).unwrap();
    let work = tempfile::tempdir().unwrap();
    let demo = exact_sdui_server::demo::build_pendulum_artifact_html();
    fs::write(work.path().join("demo.html"), demo).unwrap();
    let run = |source: &str| {
        fs::write(work.path().join(name), source).unwrap();
        let output = Command::new("bash")
            .args(["-euc", script])
            .env("root", root.canonicalize().unwrap())
            .env("device", device)
            .current_dir(work.path())
            .output()
            .unwrap();
        let errors = String::from_utf8_lossy(&output.stderr);
        if output.status.code() == Some(77) {
            eprintln!("{errors}");
            std::process::exit(77);
        }
        assert!(output.status.success(), "{errors}");
        String::from_utf8(output.stdout).unwrap()
    };
    let said = run(&source);
    assert!(said.contains("ARTIFACT_SHEET_PASSED"), "{said}");
    for (part, other, gets) in faults {
        assert_eq!(source.matches(part).count(), 1, "{part}");
        let said = run(&source.replace(part, other));
        assert!(said.contains("ARTIFACT_SHEET_FAILED"), "{part}: {said}");
        assert!(said.contains(gets), "{part}: {said}");
    }
}

/// A simulator of the pinned kind, which goes away with the test.
struct Simulator(String);

impl Simulator {
    fn boot() -> Self {
        let pin = concat!(
            env!("CARGO_MANIFEST_DIR"),
            "/../../apple/tool/simulator-pin.json"
        );
        let pin: serde_json::Value = serde_json::from_slice(&fs::read(pin).unwrap()).unwrap();
        let [device, runtime] = ["device_type", "runtime"].map(|key| pin[key].as_str().unwrap());
        let simulator = Self(simctl(&["create", "Artifact sheet", device, runtime]));
        simctl(&["bootstatus", &simulator.0, "-b"]);
        simulator
    }
}

impl Drop for Simulator {
    fn drop(&mut self) {
        // A device that never booted cannot shut down.
        for step in ["shutdown", "delete"] {
            let _ = Command::new("xcrun")
                .args(["simctl", step, &self.0])
                .status();
        }
    }
}

fn simctl(args: &[&str]) -> String {
    let mut command = Command::new("xcrun");
    let output = command.arg("simctl").args(args).output().unwrap();
    assert!(output.status.success(), "simctl {args:?}: {output:?}");
    String::from_utf8(output.stdout).unwrap().trim().into()
}

#[test]
#[ignore = "builds an app and runs it on a simulator of its own"]
fn seeded_a_document_in_the_ios_sheet_reaches_no_network() {
    let sandbox = "; sandbox allow-scripts allow-forms";
    let policy = "\"Content-Security-Policy\": Self.artifactCsp,";
    let simulator = Simulator::boot();
    check(
        IOS,
        &simulator.0,
        "sdui/apple/SduiBridge.swift",
        "bridge.swift",
        &[
            ("delete window.RTCPeerConnection", "", "the document's call"),
            (sandbox, "", "a refused child's call"),
            (policy, "", "a call inside a child"),
            (
                "webView.configuration.userContentController.add(ruleList)",
                "",
                "preconnect",
            ),
            ("exact:document", "about:blank", "secure context: true"),
            (
                "body.utf8.count <= ExactSduiSessionBridge.maxArtifactEventBytes",
                "true",
                "é",
            ),
            ("if count <= 64 {", "do {", "heard 256 texts at once"),
            (
                "forName: Self.artifactBridgeName,",
                "forName: \"other\",",
                "a closed sheet still speaks",
            ),
            (
                "if closingSheet == nil { show() }",
                "if true { show() }",
                "a sheet over another closes",
            ),
            (
                "self.activeSheet === sheet",
                "true",
                "a sheet over another closes",
            ),
            (
                "if isBeingDismissed { onClosed?() }",
                "",
                "the host library keeps the sheet",
            ),
            (
                "presenter.dismiss(animated: true) {",
                "sheet.dismiss(animated: true) {",
                "an alert keeps the sheet open",
            ),
        ],
    );
}

#[test]
#[ignore = "builds an app and runs it on the device in EXACT_ANDROID_SERIAL"]
fn seeded_a_document_in_the_android_sheet_reaches_no_network() {
    let first = "delete window.RTCPeerConnection;";
    let older = "delete window.webkitRTCPeerConnection;";
    let sandbox = "; sandbox allow-scripts allow-forms";
    let trusted = "require-trusted-types-for 'script'";
    let _alone = ANDROID_DEVICE
        .lock()
        .unwrap_or_else(|failed| failed.into_inner());
    check(
        &[ANDROID_TOOLS, KOTLIN, ANDROID_RUN].concat(),
        &std::env::var("EXACT_ANDROID_SERIAL").unwrap_or_default(),
        "sdui/android/ExactSduiBridge.kt",
        "bridge.kt",
        &[
            (first, "", "the document's call"),
            (older, "", "a call by the older name"),
            (sandbox, "", "a child's call"),
            // `submit` does not fire in a sandbox without forms.
            (" allow-forms", "", "did not run"),
            (trusted, "", "a call inside a child"),
            ("isMainFrame && ", "", "heard by the app"),
            ("if (count <= 64)", "", "heard 202 texts"),
            (
                "if (activeSheet !== sheet) return",
                "",
                "a closed sheet still speaks",
            ),
            // Without the default policy, `innerHTML` throws.
            (
                "createPolicy(\"default\"",
                "createPolicy(\"other\"",
                "did not run",
            ),
        ],
    );
}

#[test]
#[ignore = "builds an app and runs it on the device in EXACT_ANDROID_SERIAL"]
fn seeded_the_android_java_bridge_closes_only_the_sheet_on_top() {
    let _alone = ANDROID_DEVICE
        .lock()
        .unwrap_or_else(|failed| failed.into_inner());
    check(
        &[ANDROID_TOOLS, JAVA, ANDROID_RUN].concat(),
        &std::env::var("EXACT_ANDROID_SERIAL").unwrap_or_default(),
        "apps/sdui-demo/android/ExactSduiBridge.java",
        "bridge.java",
        &[
            ("sheet.dismiss();", "", "opened: [lower, replaced, top]"),
            (
                "nativeDismissArtifactSheet(handle);",
                "",
                "opened: [lower, top], dismissals: 0",
            ),
            (
                "if (activeSheet == sheet)",
                "",
                "opened: [lower, top], dismissals: 2",
            ),
        ],
    );
}
