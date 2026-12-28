use std::{fs, path::Path};

/// Gives the app a module for `platform` that reads the first pasted file in the handler.
pub fn read_first_file(app: &Path, platform: &str, contract: &str) -> String {
    let module = app.join("modules/reader");
    fs::create_dir_all(module.join(platform)).unwrap();
    fs::write(
        module.join("module.contract"),
        "module:\n  requires fs.read\n  async measure(path: string) -> string\n",
    )
    .unwrap();
    fs::write(
        module.join(platform).join("Reader.swift"),
        include_str!("Reader.swift"),
    )
    .unwrap();
    contract
        .replace(
            "component App:\n",
            "use measure from \"local/reader\"\n\ncomponent App:\n  mutation first as shape string\n",
        )
        .replace(
            "    paths = e.files.map(f => f.path)\n",
            "    paths = e.files.map(f => f.path)\n    let path = match e.files.at(0) { case some(p) => p.path, case none => \"\" }\n    if path != \"\":\n      send first = measure(path=path)\n",
        )
        .replace(
            "      text log testId=\"log\"\n",
            "      text log testId=\"log\"\n      text (match first { case some(size) => size, case none => \"\" }) testId=\"first\"\n",
        )
}

/// The grant and the package of that module.
pub fn admit(manifest: &mut serde_json::Value) {
    manifest["packages"] = serde_json::json!(["local/reader"]);
    manifest["grants"] = serde_json::json!(["fs.read app:/tmp"]);
}
