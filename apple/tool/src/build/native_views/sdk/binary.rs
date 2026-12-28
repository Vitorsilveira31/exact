use super::*;

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub(super) struct Project {
    pub group_tree: Reference,
}

#[derive(Deserialize)]
pub(super) struct Reference {
    guid: String,
    path: PathBuf,
    #[serde(default)]
    children: Vec<Reference>,
}

impl Reference {
    pub fn index(self, paths: &mut BTreeMap<String, PathBuf>) {
        if self
            .path
            .extension()
            .is_some_and(|ext| ext == "xcframework")
        {
            paths.insert(self.guid, self.path);
        }
        for child in self.children {
            child.index(paths);
        }
    }
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
pub(super) struct Phase {
    #[serde(rename = "type")]
    kind: String,
    #[serde(default)]
    build_files: Vec<File>,
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase")]
struct File {
    file_reference: Option<String>,
    #[serde(default)]
    platform_filters: Vec<Filter>,
}

#[derive(Deserialize)]
#[serde(rename_all = "PascalCase")]
struct Library {
    library_identifier: String,
    library_path: String,
    supported_platform: String,
    supported_platform_variant: Option<String>,
    supported_architectures: Vec<String>,
}

fn member(root: &Path, name: &str) -> Result<PathBuf, String> {
    let path = root.join(name);
    reject_if!(path.file_name()!=Some(OsStr::new(name)) || path.is_symlink() || !path.is_dir() =>
        "expected a directory inside {} for {name:?}",root.display());
    Ok(path)
}

impl Graph {
    pub(super) fn binary(
        &mut self,
        path: &Path,
        build: &Path,
        arch: &str,
        platform: &str,
        variant: Option<&str>,
    ) -> Result<(), String> {
        let canonical = |p: &Path| {
            p.canonicalize()
                .map_err(|e| format!("{}: {e}", p.display()))
        };
        let path = canonical(path)?;
        let build = canonical(build)?;
        let mut allowed =
            path.starts_with(build.join("artifacts")) || path.starts_with(build.join("checkouts"));
        for package in self.packages.values() {
            allowed |= path.starts_with(canonical(package)?);
        }
        reject_if!(!allowed => "{} lies outside SDK/ and SwiftPM dependencies. Move the local binary target into its SDK package.",path.display());
        let plist = path.join("Info.plist");
        reject_if!(plist.is_symlink() => "{} may not be a symlink",plist.display());
        let json = run(
            "/usr/bin/plutil",
            &strings(&[
                "-extract",
                "AvailableLibraries",
                "json",
                "-o",
                "-",
                plist.to_str().ok_or("non-UTF-8 xcframework path")?,
            ]),
        )
        .map_err(String::from)?;
        let libraries: Vec<Library> =
            serde_json::from_str(&json).map_err(|e| format!("{}: {e}", plist.display()))?;
        let mut matches = libraries.iter().filter(|l| {
            l.supported_platform == platform
                && l.supported_platform_variant.as_deref() == variant
                && l.supported_architectures.iter().any(|a| a == arch)
        });
        let destination = format!("{arch} {platform} {}", variant.unwrap_or("device"));
        let library = matches
            .next()
            .ok_or_else(|| format!("{} needs a slice for {destination}", path.display()))?;
        reject_if!(matches.next().is_some() => "{} has multiple slices for {destination}",path.display());
        reject_if!(!library.library_path.ends_with(".framework") => "{} needs a .framework for {destination}",path.display());
        let slice = member(&path, &library.library_identifier)?;
        let framework = member(&slice, &library.library_path)?;
        if !self.frameworks.values().any(|other| other == &framework) {
            unique(&mut self.frameworks, &framework, "framework")?;
        }
        Ok(())
    }
}

impl Target {
    pub(super) fn binaries<'a>(
        &'a self,
        paths: &'a BTreeMap<String, PathBuf>,
        selected: impl Fn(&[Filter]) -> bool + 'a,
    ) -> impl Iterator<Item = &'a PathBuf> {
        self.frameworks_build_phase
            .iter()
            .chain(&self.build_phases)
            .filter(|phase| phase.kind == "com.apple.buildphase.frameworks")
            .flat_map(|phase| &phase.build_files)
            .filter(move |file| selected(&file.platform_filters))
            .filter_map(|file| paths.get(file.file_reference.as_ref()?))
    }
}

#[cfg(all(test, target_os = "macos"))]
#[test]
fn selected_package_binary_and_bundle_obey_destination_and_widget_rules() {
    use serde_json::json;
    let temp = tempfile::tempdir().unwrap();
    let build = temp.path().canonicalize().unwrap();
    let bin = build.join("Products/Release-iphoneos");
    let bundle = bin.join("Maps.bundle");
    let target = build.join("artifacts/Tiles.xcframework");
    let framework = target.join("device/Tiles.framework");
    fs::create_dir_all(&framework).unwrap();
    fs::create_dir_all(&bundle).unwrap();
    let plist = target.join("Info.plist");
    let device = json!({"LibraryIdentifier":"device","LibraryPath":"Tiles.framework",
        "SupportedPlatform":"ios","SupportedArchitectures":["arm64"]});
    let write = |libraries| {
        fs::write(&plist, json!({"AvailableLibraries":libraries}).to_string()).unwrap();
    };
    let release = json!([{"name":"Release","buildSettings":{"TARGET_NAME":"Maps"},
        "impartedBuildProperties":{"buildSettings":{}}}]);
    let pif = json!([
        {"type":"project","contents":{"groupTree":{"guid":"root","path":"","children":[
            {"guid":"tiles","path":target},{"guid":"other","path":"Missing.xcframework"}]}}},
        {"type":"target","contents":{"guid":"PACKAGE-TARGET:ExactAppSDK",
            "buildConfigurations":release,"dependencies":[{"guid":"resources","platformFilters":[]}],
            "frameworksBuildPhase":{"type":"com.apple.buildphase.frameworks","buildFiles":[
                {"fileReference":"tiles"},
                {"fileReference":"other","platformFilters":[{"platform":"macos"}]}]}}},
        {"type":"target","contents":{"guid":"resources","dependencies":[],
            "productTypeIdentifier":"com.apple.product-type.bundle","buildConfigurations":release}},
        {"type":"target","contents":{"guid":"unused","dependencies":[],
            "productTypeIdentifier":"com.apple.product-type.bundle","buildConfigurations":release}}
    ]).to_string();
    let select = |extension| {
        let mut graph = Graph {
            extension,
            ..Graph::default()
        };
        imports(
            &mut graph,
            &build,
            "arm64",
            pif.as_bytes(),
            "iphoneos",
            &bin,
            &mut vec![],
            &mut vec![],
        )?;
        Ok::<_, String>(graph)
    };
    let mut simulator = device.clone();
    simulator["SupportedPlatformVariant"] = json!("simulator");
    write(json!([device, simulator]));
    let selected = select(false).unwrap();
    assert_eq!(selected.frameworks["tiles"], framework);
    assert_eq!(selected.bundles["maps"], bundle);
    assert!(select(true)
        .unwrap_err()
        .contains("Widget products cannot embed"));
    let refuse = |why: &str| {
        let error = select(false).unwrap_err();
        assert!(error.contains(why), "{error}");
    };
    write(json!([simulator]));
    refuse("needs a slice");
    write(json!([device, device]));
    refuse("multiple slices");
    for (key, value, why) in [
        ("LibraryPath", "Tiles.a", "needs a .framework"),
        (
            "LibraryIdentifier",
            "device/../device",
            "expected a directory",
        ),
        (
            "LibraryPath",
            "../device/Tiles.framework",
            "expected a directory",
        ),
    ] {
        let mut invalid = device.clone();
        invalid[key] = json!(value);
        write(json!([invalid]));
        refuse(why);
    }
    let outside = build.join("outside");
    fs::rename(&plist, &outside).unwrap();
    std::os::unix::fs::symlink(outside, plist).unwrap();
    refuse("may not be a symlink");
    let error = Graph::default()
        .binary(&build, &build, "arm64", "ios", None)
        .unwrap_err();
    assert!(error.contains("lies outside SDK/"));
}
