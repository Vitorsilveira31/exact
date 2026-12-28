//! Opens the artifact sheet of each mobile host on a simulator or an emulator. A document in it must
//! not reach a server on the same device (`LLP 1020` §2), and the app hears only the document's own
//! events that follow a tap, within their limits (`LLP 1020` §3).

use std::fs;
use std::path::Path;
use std::process::Command;
use std::sync::Mutex;

/// Builds the app in an empty folder with the bridge in it, and installs it.
const IOS_APP: &str = r#"
sdk=$(xcrun --sdk iphonesimulator --show-sdk-path)
target=arm64-apple-ios16.0-simulator
swift() { xcrun swiftc -sdk "$sdk" -target $target -parse-as-library -swift-version 5 "$@"; }
header=$root/sdui/include/exact_sdui.h
rust=$root/target/sdui-demo-ios/rust-target
(cd "$root" && cargo rustc --locked --release -p exact-sdui-host --lib --crate-type staticlib \
  --target aarch64-apple-ios-sim --target-dir "$rust")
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
swift -import-objc-header "$header" -I . libExactVectors.a \
  "$rust/aarch64-apple-ios-sim/release/libexact_sdui_host.a" \
  bridge.swift "$root/sdui/apple/ArtifactSheetTests.swift" \
  "$root/host/macos/tests/NetworkRoads.swift" -o Sheet.app/Sheet
cp demo.html Sheet.app
codesign --force --sign - Sheet.app
xcrun simctl install "$device" Sheet.app
"#;

const IOS_RUN: &str = r#"
xcrun simctl launch --console "$device" com.exact.artifactsheet || true
"#;

/// Runs the app from a UI test, which can tap it as a person does.
const IOS_TAPS: &str = r#"
cp -R "$root/apple/tool/tests/dialog_access/Observe.xcodeproj" .
cp "$root/sdui/apple/ArtifactSheetTaps.swift" Observe.swift
if xcodebuild -project Observe.xcodeproj -scheme Observe -derivedDataPath derived \
  -parallel-testing-enabled NO -destination "id=$device" ARCHS=arm64 CODE_SIGNING_ALLOWED=NO test
then echo ARTIFACT_SHEET_PASSED; else echo ARTIFACT_SHEET_FAILED; fi
"#;

/// `KOTLIN` or `JAVA` makes `classes.dex` and the host library between these two parts, and sets
/// `$activity` and the command that starts it.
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
library=lib/arm64-v8a/libsdui_android.so
mkdir -p lib/arm64-v8a
"#;

/// The bridge in the package that an app uses, with the host library that checks its events.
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
/** Fills the window, so that a tap finds the document, and lets the test find the sheet. */
open class BottomSheetDialog(context: android.content.Context) : android.app.Dialog(context) {
    lateinit var web: android.webkit.WebView
    override fun setContentView(view: android.view.View) {
        super.setContentView(view)
        window!!.setLayout(-1, -1)
        web = view as android.webkit.WebView
        opened += this
    }
    companion object {
        val opened = java.util.concurrent.CopyOnWriteArrayList<BottomSheetDialog>()
    }
}
KOTLIN
kotlin -no-stdlib -no-reflect -jvm-target 11 -d sheet.jar \
  -cp "$platform:classes.jar:$kotlin_stdlib:$nullness" \
  bridge.kt dialog.kt "$root/sdui/android/ArtifactSheetTests.kt"
d8 --min-api 26 --lib "$platform" --output . sheet.jar classes.jar "$kotlin_stdlib"
activity=dev.exact.sdui.ArtifactSheetTests
# Only with -w does the system give the test its UiAutomation. The test ends the command.
start="am instrument -w dev.exact.artifactsheet/dev.exact.sdui.SheetInstrumentation"
# The folder selects the toolchain.
android_rust() { (cd "$root" && "$@" --target aarch64-linux-android); }
[ -d "$(android_rust rustc --print target-libdir)" ] \
  || unavailable "it needs the Rust target aarch64-linux-android"
target=$root/target/sdui-demo-android/rust-target
export CARGO_TARGET_AARCH64_LINUX_ANDROID_LINKER=$clang
android_rust cargo build --locked --release -p exact-sdui-host --example sdui_android \
  --target-dir "$target"
cp "$target/aarch64-linux-android/release/examples/libsdui_android.so" "$library"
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
start="am start -W -n dev.exact.artifactsheet/$activity"
sed -n 's/.* static native .* \(native[A-Za-z0-9]*\)(.*/static long \1_calls; long Java_dev_exact_sdui_ExactSduiBridge_\1(void) { return ++\1_calls; }/p' \
  bridge.java > stubs.c
echo 'long Java_dev_exact_sdui_SheetTests_dismissals(void) { return nativeDismissArtifactSheet_calls; }' >> stubs.c
"$clang" -shared -o "$library" stubs.c
"#;

const ANDROID_RUN: &str = r#"
cat > AndroidManifest.xml <<XML
<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="dev.exact.artifactsheet">
  <uses-sdk android:minSdkVersion="26" android:targetSdkVersion="35"/>
  <uses-permission android:name="android.permission.INTERNET"/>
  <application android:usesCleartextTraffic="true" android:extractNativeLibs="true">
    <activity android:name="$activity" android:exported="true"/>
  </application>
  <instrumentation android:name="dev.exact.sdui.SheetInstrumentation"
    android:targetPackage="dev.exact.artifactsheet"/>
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
adb shell "$start"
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
        &[IOS_APP, IOS_RUN].concat(),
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
            // Without a tap, a document speaks when it opens.
            ("now - tappedAt < 5", "true", "\\\"early\\\""),
            ("tappedAt < 5", "tappedAt < 50", "\\\"old\\\""),
            (
                "tappedAt = -.infinity\n    onEvent",
                "onEvent",
                "\\\"early\\\"",
            ),
            ("if (isTrusted)", "", "the demo sent"),
            ("count <= 64,", "", "\\\"late\\\""),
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
#[ignore = "builds an app and a test that taps it on a simulator of its own"]
fn seeded_a_tap_in_the_ios_sheet_sends_one_event() {
    let simulator = Simulator::boot();
    check(
        &[IOS_APP, IOS_TAPS].concat(),
        &simulator.0,
        "sdui/apple/SduiBridge.swift",
        "bridge.swift",
        &[
            ("if (isTrusted)", "if (false)", "(\"heard 0\")"),
            ("click != lastClick", "true", "(\"heard 4\")"),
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
            (
                "&& webView.isAttachedToWindow",
                "",
                "a closed sheet still speaks",
            ),
            ("webView.destroy()", "", "a closed sheet keeps its document"),
            ("if (count <= 64)", "", "\"late\""),
            // Without a tap, the document speaks when it opens.
            ("text, webView.tapped)", "text, true)", "\"early\""),
            ("webView.tapped = false", "", "\"ran\",\"payload\":{}}, {"),
            (
                "SystemClock.uptimeMillis() - tappedAt < 5000",
                "true",
                "\"old\"",
            ),
            ("if (presses) tapped = true", "", "Enter does not count"),
            (
                "event.action == KeyEvent.ACTION_UP",
                "false",
                "Space does not count",
            ),
            (
                "tapped = true\n                return super.performEditorAction",
                "return super.performEditorAction",
                "The on-screen keyboard does not count",
            ),
            (
                "if (action == AccessibilityNodeInfo.ACTION_CLICK) tapped = true",
                "",
                "A screen reader does not count",
            ),
            (
                "if (activeSheet !== sheet) return",
                "",
                "a closed sheet stays open",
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
