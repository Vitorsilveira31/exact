//! The cipher that seals kept secrets, compiled alone against a stand-in Keystore.
use super::*;

/// Each seeded copy needs its own package so the JVM can load it alongside the real cipher.
#[test]
#[ignore = "compiles the kept-secrets cipher with kotlinc and runs KeptSecretsTest on the JVM"]
fn kept_secrets_seal_with_a_device_key_and_refuse_each_seed() {
    let jdk = tools::Jdk::resolve(&["java"]);
    let (kotlinc, stdlib) = tools::kotlin(&jdk);
    // The stubs give the Keystore exception that the cipher catches. The stand-in gives the rest.
    let sdk = tools::android_jar(36, true);
    let root = repo_root().join("android/hybrid");
    let source_path = root.join("app/src/main/java/exact/android/ibex/KeptSecrets.kt");
    let source = fs::read_to_string(&source_path).unwrap();
    let nanos = std::time::UNIX_EPOCH.elapsed().unwrap().as_nanos();
    let stage = TempDir(
        std::env::temp_dir().join(format!("exact-kept-secrets-{}-{nanos}", std::process::id())),
    );
    fs::create_dir_all(&stage.0).unwrap();
    let mut compile = kotlinc();
    compile
        .args(["-jvm-target", "17", "-no-stdlib", "-no-reflect", "-cp"])
        .arg(std::env::join_paths([&sdk, &stdlib]).unwrap())
        .arg(&source_path)
        .arg(root.join("tests/jvm/supabase/Keystore.kt"));
    let retire = "if (file.name.startsWith(\"k-\")) check(file.delete())";
    let open = "return cipher.doFinal(data, IV_BYTES, data.size - IV_BYTES)";
    let swallow =
        "return runCatching { cipher.doFinal(data, IV_BYTES, data.size - IV_BYTES) }.getOrNull()";
    let fixed = "GCMParameterSpec(TAG_BITS, ByteArray(IV_BYTES))";
    let fixed_iv = format!("cipher.init(Cipher.ENCRYPT_MODE, key, {fixed})");
    let seeds = [
        ("utf16", "utf8-name", "Charsets.UTF_8", "Charsets.UTF_16"),
        (
            "unbound",
            "bound-name",
            "cipher.updateAAD(name.toByteArray(Charsets.UTF_8))",
            "Unit",
        ),
        (
            "fixediv",
            "fresh-iv",
            "cipher.init(Cipher.ENCRYPT_MODE, key)",
            fixed_iv.as_str(),
        ),
        ("keepnames", "lost-retires-names", retire, ""),
        (
            "everyfile",
            "lost-keeps-lease",
            retire,
            "check(file.delete())",
        ),
        (
            "lostthrows",
            "lost-reads-absent",
            "else return null",
            "else error(\"lost\")",
        ),
        ("refusednull", "bound-name", open, swallow),
    ];
    for (name, _, from, to) in seeds {
        assert_eq!(source.matches(from).count(), 1, "{name} seed");
        let seeded = source
            .replacen(
                "package exact.android\n",
                &format!("package exact.android.{name}\n"),
                1,
            )
            .replace(from, to);
        let staged = stage.0.join(format!("{name}.kt"));
        fs::write(&staged, seeded).unwrap();
        compile.arg(staged);
    }
    let jar = stage.0.join("kept-secrets.jar");
    run_checked(
        compile
            .arg(root.join("tests/jvm/KeptSecretsTest.kt"))
            .arg("-d")
            .arg(&jar),
        "kotlinc KeptSecrets",
    );
    let stdout = run_checked(
        jdk.command("java")
            .arg("-cp")
            .arg(std::env::join_paths([&jar, &stdlib, &sdk]).unwrap())
            .arg("exact.android.KeptSecretsTest")
            .args(seeds.into_iter().flat_map(|(name, case, ..)| [name, case])),
        "java KeptSecretsTest",
    );
    let receipt = format!("KeptSecretsTest passed; refused {} seeds", seeds.len());
    assert!(stdout.lines().any(|line| line == receipt), "{stdout}");
}
