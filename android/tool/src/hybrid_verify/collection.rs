//! What a collection adds to a hybrid APK, and that no other APK has any of it.

use super::{exports, parse_nm_symbol_line, HashSet, Result};
use exact_plan::collection::{Admission, CollectionPlan};

/// The declaration of the app's collection, around its plan.
pub(super) const ASSET: &str = "assets/app.collection";
const NATIVE: &str = "exact.android.CollectionNative";
const BIND: &str = "Java_exact_android_CollectionNative_bind";

pub(super) fn check(
    envelope: Option<&[u8]>,
    plan: &[u8],
    dex: &HashSet<String>,
    symbols: &str,
) -> Result<()> {
    let required = envelope.is_some();
    if let Some(envelope) = envelope {
        let kept = CollectionPlan::decode(envelope, Admission::Open)
            .map_err(|error| format!("{ASSET}: {error}. Rebuild the APK."))?;
        reject_if!(kept.plan().encode() != plan =>
            "{ASSET} is of another app.plan. Rebuild the APK.");
    }
    let fix = if required { "add" } else { "remove" };
    reject_if!(dex.contains(NATIVE) != required =>
        "{fix} DEX class {NATIVE} for the app's collection");
    let mut symbols = symbols.lines().filter_map(parse_nm_symbol_line);
    reject_if!(symbols.any(exports(BIND)) != required =>
        "{fix} JNI export {BIND} for the app's collection");
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    const APP: &str = include_str!("../../../../contract/corpus/origin-collection.contract");

    fn packed(envelope: Option<&[u8]>, plan: &[u8], class: bool, call: bool) -> Result<()> {
        let dex = class.then(|| NATIVE.to_owned()).into_iter().collect();
        let symbols = if call {
            format!("1000 T {BIND}\n")
        } else {
            String::new()
        };
        check(envelope, plan, &dex, &symbols)
    }

    #[test]
    fn a_package_holds_its_collection_and_the_store_or_neither() {
        let folder = tempfile::tempdir().unwrap();
        let path = folder.path().join("app.contract");
        std::fs::write(&path, APP).unwrap();
        let Ok(contract::PortCompiled::Collection(app)) = contract::compile_path_ported(&path)
        else {
            panic!("a collection");
        };
        let plan = app.plan.plan().encode();
        let kept = Some(&app.envelope[..]);
        packed(kept, &plan, true, true).unwrap();
        packed(None, &plan, false, false).unwrap();
        for (envelope, plan, class, call, why) in [
            (kept, &b"other"[..], true, true, "is of another app.plan"),
            (Some(&b"other"[..]), &plan, true, true, "Rebuild the APK"),
            (kept, &plan, false, true, "add DEX class"),
            (kept, &plan, true, false, "add JNI export"),
            (None, &plan, true, false, "remove DEX class"),
            (None, &plan, false, true, "remove JNI export"),
        ] {
            let error = packed(envelope, plan, class, call).unwrap_err();
            assert!(error.contains(why), "{error}");
        }
    }
}
