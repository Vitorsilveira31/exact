use crate::build::io;
use crate::sdk::{run, Sdk};
use crate::{Product, Result, MIN_SDK, TARGET_SDK};
use exact_module_schema::{android::assemble_android_manifest, BundleContribution};
use std::{
    fs,
    path::{Path, PathBuf},
};

/// The manifest `product` is linked with: its Activity, plus the permissions and
/// `<application>` components that `modules`, the contributions of the app's resolved module
/// slices, declare (LLP 1172.008 E10). With no contributions it is the Activity's alone.
pub(crate) fn manifest(product: Product, modules: &[BundleContribution]) -> Result<String> {
    let package = product.package();
    let base = format!(
        r#"<manifest xmlns:android="http://schemas.android.com/apk/res/android" package="{package}" android:versionCode="1" android:versionName="1">
    <uses-sdk android:minSdkVersion="{MIN_SDK}" android:targetSdkVersion="{TARGET_SDK}" />
    <application android:label="@string/app_name" android:extractNativeLibs="false">
        <activity android:name=".MainActivity" android:exported="true">
            <intent-filter>
                <action android:name="android.intent.action.MAIN" />
                <category android:name="android.intent.category.LAUNCHER" />
            </intent-filter>
        </activity>
    </application>
</manifest>
"#
    );
    assemble_android_manifest(&base, modules)
}

/// Compiles the Activity and `java`, copied beside it, into `classes.dex`, and links its
/// resources with the manifest `modules` contribute to.
pub(crate) fn compile_activity(
    sdk: &Sdk,
    stage: &Path,
    product: Product,
    java: &[PathBuf],
    modules: &[BundleContribution],
) -> Result<()> {
    let package = product.package();
    let manifest = manifest(product, modules)?;
    let (label, body) = match product {
        Product::Hello => ("Hello", r#"System.loadLibrary("hello_android");"#),
        Product::Reference => (
            "Reference",
            r#"android.widget.TextView text = new android.widget.TextView(this);
        text.setText("Hello world");
        setContentView(text);"#,
        ),
    };
    let activity = format!(
        "package {package};
public final class MainActivity extends android.app.Activity {{
    @Override public void onCreate(android.os.Bundle state) {{
        super.onCreate(state);
        {body}
    }}
}}
"
    );
    io(
        fs::write(stage.join("MainActivity.java"), activity),
        "write Android Activity",
    )?;
    compile_classes(
        sdk,
        stage,
        label,
        &manifest,
        &["MainActivity.java"],
        java,
        MIN_SDK,
    )
}

/// Links `manifest`, with `label` as the app's name, into `unsigned.apk`, and compiles the
/// Java sources (`staged`, already in the stage, then `java`, copied beside them) into
/// `classes.dex` for `min_api`.
pub(crate) fn compile_classes(
    sdk: &Sdk,
    stage: &Path,
    label: &str,
    manifest: &str,
    staged: &[&str],
    java: &[PathBuf],
    min_api: u32,
) -> Result<()> {
    io(
        fs::create_dir_all(stage.join("res/values")),
        "create Android resources directory",
    )?;
    io(
        fs::write(
            stage.join("res/values/strings.xml"),
            format!(
                r#"<resources><string name="app_name">{label}</string></resources>
"#
            ),
        ),
        "write Android string resources",
    )?;
    write_manifest(stage, manifest)?;
    run(
        sdk.command(&sdk.aapt2).current_dir(stage).args([
            "compile",
            "--dir",
            "res",
            "-o",
            "resources.zip",
        ]),
        "compile Android resources",
    )?;
    run(
        manifest_link(sdk, stage).arg("resources.zip"),
        "link Android resources and manifest",
    )?;
    let mut sources: Vec<String> = staged.iter().map(|source| source.to_string()).collect();
    for source in java {
        let name = source
            .file_name()
            .and_then(|name| name.to_str())
            .ok_or_else(|| format!("name the Java source {}", source.display()))?;
        io(fs::copy(source, stage.join(name)), "copy a Java source")?;
        sources.push(name.into());
    }
    // Without -d each class lands beside its source in the stage.
    let classes: Vec<_> = sources
        .iter()
        .map(|source| source.replace(".java", ".class"))
        .collect();
    run(
        sdk.command(&sdk.javac)
            .current_dir(stage)
            .args(["--release", "8", "-classpath"])
            .arg(&sdk.jar)
            .args(&sources),
        "compile the Java Activity",
    )?;
    run(
        sdk.dex(stage, min_api, ".").args(classes),
        "compile classes.dex",
    )
    .map(drop)
}

pub(crate) fn write_manifest(stage: &Path, manifest: &str) -> Result<()> {
    io(
        fs::write(stage.join("AndroidManifest.xml"), manifest),
        "write Android manifest",
    )
}

pub(crate) fn manifest_link(sdk: &Sdk, stage: &Path) -> std::process::Command {
    let mut link = sdk.command(&sdk.aapt2);
    link.current_dir(stage)
        .args(["link", "-I"])
        .arg(&sdk.jar)
        .args(["--manifest", "AndroidManifest.xml", "-o", "unsigned.apk"]);
    link
}

/// Lets the launch activity become the small window of a video.
pub(crate) const PICTURE: &str = r#"android:supportsPictureInPicture="true""#;

/// The launch activity's Android orientation name and its compiled manifest value.
pub(crate) fn orientation(app: &Path) -> Result<Option<(&'static str, u32)>> {
    let path = app.join("app.json");
    let data = match fs::read(&path) {
        Ok(data) => data,
        Err(e) if e.kind() == std::io::ErrorKind::NotFound => return Ok(None),
        Err(e) => bail!("{}: {e}", path.display()),
    };
    let manifest: serde_json::Value = serde_json::from_slice(&data).map_err(|e| e.to_string())?;
    let Some(word) = manifest.get("orientation") else {
        return Ok(None);
    };
    Ok(Some(match word.as_str() {
        Some("portrait-primary") => ("portrait", 1),
        Some("landscape-primary") => ("landscape", 0),
        Some("portrait-secondary") => ("reversePortrait", 9),
        Some("landscape-secondary") => ("reverseLandscape", 8),
        Some("portrait") => ("sensorPortrait", 7),
        Some("landscape") => ("sensorLandscape", 6),
        Some("any") => ("fullUser", 13),
        Some("natural") => ("nosensor", 5),
        _ => bail!("unsupported app.json orientation {word}"),
    }))
}

/// Compare the launch activity’s orientation in the aapt2 XML tree with the source manifest.
pub(crate) fn verify_orientation(tree: &str, launcher: &str, app: Option<&Path>) -> Result<()> {
    let Some(app) = app else { return Ok(()) };
    let expected = orientation(app)?.map(|(_, id)| id);
    const VALUE: &str = "http://schemas.android.com/apk/res/android:screenOrientation(0x0101001e)=";
    if expected.is_none() && !tree.contains(VALUE) {
        return Ok(());
    }
    let mut lines = tree.lines().peekable();
    let mut found = false;
    while let Some(line) = lines.next() {
        if !line.starts_with("          E: activity ") {
            continue;
        }
        let mut name = None;
        let mut values = Vec::new();
        while let Some(attr) = lines.next_if(|line| line.starts_with("            A: ")) {
            let attr = attr.trim_start_matches("            A: ");
            if let Some(quoted) =
                attr.strip_prefix("http://schemas.android.com/apk/res/android:name(0x01010003)=")
            {
                name = crate::verify::quoted(quoted);
            } else if let Some(value) = attr.strip_prefix(VALUE) {
                values.push(value);
            }
        }
        if name == Some(launcher) {
            let wanted = expected.map(|v| v.to_string());
            if found || !values.iter().copied().eq(wanted.iter().map(String::as_str)) {
                bail!("packaged {launcher} screenOrientation {values:?} differs from app.json ({expected:?})");
            }
            found = true;
        }
    }
    if !found {
        bail!("missing launch activity {launcher} for app.json orientation");
    }
    Ok(())
}

pub(crate) const LOCALES: &str = "res/xml/exact_locales.xml";

/// Android 13 and later offer these catalogs in Settings. The same resource goes into
/// a source build, a Play module and a relinked host.
pub(crate) fn stage_languages(
    plan: &exact_plan::Plan,
    res: &Path,
    manifest: &mut String,
) -> Result<()> {
    if plan.locales.len() < 2 {
        return Ok(());
    }
    let mut xml = String::from(
        r#"<locale-config xmlns:android="http://schemas.android.com/apk/res/android">"#,
    );
    for table in &plan.locales {
        let tag = plan.str(table.name);
        if !exact_plan::strings::is_language_tag(tag) {
            return Err(format!("Invalid Android language {tag:?}. Name each strings file with a BCP 47 language tag."));
        }
        xml.push_str(&format!(r#"<locale android:name="{tag}"/>"#));
    }
    xml.push_str("</locale-config>");
    let folder = res.join("xml");
    io(fs::create_dir_all(&folder), "create Android XML resources")?;
    io(
        fs::write(folder.join("exact_locales.xml"), xml),
        "write Android languages",
    )?;
    *manifest = manifest.replacen(
        "<application",
        r#"<application android:localeConfig="@xml/exact_locales""#,
        1,
    );
    Ok(())
}
