use super::*;
use std::os::unix::fs::{symlink, PermissionsExt};
use std::process::Command;

#[test]
fn seeded_unzip_restores_modes_links_and_names() {
    let dir = tempfile::tempdir().unwrap();
    let bundle = dir.path().join("Café.app");
    let framework = bundle.join("Frameworks/A.framework");
    fs::create_dir_all(framework.join("Versions/A")).unwrap();
    fs::create_dir(bundle.join("empty")).unwrap();
    symlink("A", framework.join("Versions/Current")).unwrap();
    let files = [
        ("Café", vec![7; 100_000], 0o700),
        ("Info.plist", b"plist".to_vec(), 0o600),
        ("Frameworks/A.framework/Versions/A/A", vec![0, 1, 2], 0o775),
        ("none", Vec::new(), 0o644),
    ];
    for (name, bytes, mode) in &files {
        let path = bundle.join(name);
        fs::write(&path, bytes).unwrap();
        fs::set_permissions(path, fs::Permissions::from_mode(*mode)).unwrap();
    }

    let ipa = dir.path().join("App.ipa");
    write(&bundle, &ipa).unwrap();
    assert!(ipa.metadata().unwrap().len() < 10_000);
    let unzip = Command::new("unzip")
        .arg("-q")
        .arg(&ipa)
        .arg("-d")
        .arg(dir.path().join("out"))
        .output()
        .unwrap();
    assert!(unzip.status.success(), "{unzip:?}");

    let app = dir.path().join("out/Payload/Café.app");
    for (name, bytes, mode) in &files {
        let path = app.join(name);
        assert_eq!(&fs::read(&path).unwrap(), bytes, "{name}");
        let executable = path.metadata().unwrap().permissions().mode() & 0o111 != 0;
        assert_eq!(executable, mode & 0o111 != 0, "{name}");
    }
    assert!(app.join("empty").is_dir());
    let link = app.join("Frameworks/A.framework/Versions/Current");
    assert_eq!(fs::read_link(link).unwrap(), Path::new("A"));

    // The unzipped copy has other times and modes, and the archive carries neither.
    let again = dir.path().join("Again.ipa");
    write(&app, &again).unwrap();
    assert_eq!(fs::read(again).unwrap(), fs::read(ipa).unwrap());
}
