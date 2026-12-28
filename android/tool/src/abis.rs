use super::*;

const CHOICES: &str = "List arm64-v8a or armeabi-v7a once each in host.android.abis or --abis.";

pub fn validate_abis(list: &str) -> Result<()> {
    reject_if!(!matches!(list, "arm64-v8a" | "armeabi-v7a" | "arm64-v8a,armeabi-v7a" | "armeabi-v7a,arm64-v8a") =>
        "Invalid Android ABIs '{list}'. {CHOICES}");
    Ok(())
}

pub fn android_abis(config: &serde_json::Value) -> Result<Option<String>> {
    for key in ["/host", "/host/android"] {
        reject_if!(config.pointer(key).is_some_and(|v| !v.is_object()) =>
            "Set {} in app.json to an object.", key[1..].replace('/', "."));
    }
    let Some(value) = config.pointer("/host/android/abis") else {
        return Ok(None);
    };
    let names = value
        .as_array()
        .ok_or(CHOICES)?
        .iter()
        .map(|v| v.as_str().filter(|s| !s.contains(',')).ok_or(CHOICES))
        .collect::<std::result::Result<Vec<_>, _>>()?
        .join(",");
    validate_abis(&names)?;
    Ok(Some(names))
}

pub(crate) fn for_folder(options: &HybridVerifyOptions, abi: &str) -> Result<HybridVerifyOptions> {
    let mut selected = options.clone();
    for path in [
        &mut selected.unstripped_android,
        &mut selected.unstripped_surface,
    ]
    .into_iter()
    .flatten()
    {
        let name = path
            .file_name()
            .ok_or("expected an unstripped library path")?;
        *path = path.with_file_name(abi).join(name);
    }
    Ok(selected)
}

/// Core Stage 1 + Stage 2 verifier decoupled from filesystem/SDK for hostless W1 tests.
pub(crate) fn verify_hybrid_with(
    bytes: &[u8],
    options: &HybridVerifyOptions,
    expected: &HybridExpectation,
    tools: &dyn HybridTools,
) -> Result<HybridSizes> {
    let dir = hybrid_directory(Cursor::new(bytes), 4)?;
    let block = dir
        .signature(bytes)
        .ok_or("hybrid APK signature block is missing or malformed; sign with apksigner")?;
    let mut folders = BTreeMap::<_, HashSet<_>>::new();
    let mut names = HashSet::new();
    // A folder's own check reports its entries in order, so an entry that ends this scan waits.
    let mut fault = None;
    for entry in dir.entries(bytes, Some((block, DESCRIPTOR)), INVALID_ZIP) {
        let entry = match entry {
            Ok(entry) if names.insert(entry.name) => entry,
            Ok(entry) => {
                fault = Some(format!("duplicate hybrid APK entry {}", entry.name));
                break;
            }
            Err(e) => {
                fault = Some(e);
                break;
            }
        };
        if let Some(path) = entry.name.strip_prefix("lib/") {
            let (abi, file) = path.split_once('/').ok_or(INVALID_ZIP)?;
            reject_if!(!matches!(abi,"arm64-v8a"|"armeabi-v7a") => "unknown Android ABI {abi}. Use arm64-v8a or armeabi-v7a.");
            folders.entry(abi).or_default().insert(file);
        }
    }
    let inspection = std::cell::OnceCell::new();
    if let Some(fault) = fault {
        let arm32 = !folders.contains_key("arm64-v8a") && folders.contains_key("armeabi-v7a");
        verify_folder(bytes, options, expected, tools, arm32, &inspection)?;
        return Err(fault);
    }
    let declared = expected
        .manifest
        .as_ref()
        .map(|m| android_abis(&m.json))
        .transpose()?
        .flatten();
    if let Some(list) = options.abis.as_deref().or(declared.as_deref()) {
        validate_abis(list)?;
        let names: Vec<_> = list.split(',').collect();
        reject_if!(names.len()!=folders.len() || folders.keys().any(|abi| !names.contains(abi)) => "expected Android ABIs {names:?}, found {:?}",folders.keys());
    }
    if folders.len() == 2 {
        reject_if!(folders["arm64-v8a"]!=folders["armeabi-v7a"] => "arm64-v8a and armeabi-v7a must contain the same libraries");
    }
    if folders.len() < 2 {
        return verify_folder(
            bytes,
            options,
            expected,
            tools,
            folders.contains_key("armeabi-v7a"),
            &inspection,
        );
    }
    // A multi-ABI build keeps each pre-strip copy beside its ABI peers.
    let verify = |abi: &str| {
        let selected = for_folder(options, abi)?;
        verify_folder(
            bytes,
            &selected,
            expected,
            tools,
            abi == "armeabi-v7a",
            &inspection,
        )
        .map_err(|e| format!("{abi}: {e}"))
    };
    let mut sizes = verify("arm64-v8a")?;
    let second = verify("armeabi-v7a")?;
    sizes.android_library += second.android_library;
    sizes.surface_library += second.surface_library;
    sizes.archive_libraries += second.archive_libraries;
    sizes.zip_overhead = sizes
        .zip_overhead
        .checked_sub(second.android_library + second.surface_library + second.archive_libraries)
        .ok_or(INVALID_ZIP)?;
    Ok(sizes)
}

pub(super) fn entry_name(name: &str, arm32: bool) -> Result<Option<&str>> {
    if let Some(file) = name.strip_prefix("lib/armeabi-v7a/") {
        if !arm32 {
            return Ok(None);
        }
        return Ok(Some(
            [
                HYBRID_LIB,
                SURFACE_LIB,
                uniform::LIB,
                delivery::LIB,
                sounds::LIB,
                widgets::LIB,
            ]
            .into_iter()
            .find(|path| path.strip_prefix(native::DIR) == Some(file))
            .ok_or_else(|| format!("unsupported armeabi-v7a library {file}"))?,
        ));
    } else if arm32 && name.starts_with(native::DIR) {
        return Ok(None);
    }
    Ok(Some(name))
}
