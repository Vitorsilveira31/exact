pub fn emit_drag_files(out: &mut String, enabled: bool, mac: bool) {
    const SIGNATURE: &str = "func namedLinkFiles(_ paths: [String], _ names: [String], _ resources: URL?) -> [LinkPhoto]?";
    if !enabled {
        out.push_str(&format!("\n@inline(__always) {SIGNATURE} {{ nil }}\n"));
        return;
    }
    out.push_str(include_str!("../../../motion/SavedLinkFile.swift"));
    let mac = if mac {
        "(Bundle.main.bundleIdentifier ?? \"\", NSTemporaryDirectory())"
    } else {
        "nil"
    };
    out.push_str(&format!(
        "
{SIGNATURE} {{
  let storage = ExactAppFiles(home: NSHomeDirectory(), mac: {mac})
  return LinkPhoto.collection(paths, names, resources, storage)
}}
"
    ));
}
