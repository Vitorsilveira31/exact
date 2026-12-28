use super::*;

#[test]
fn order_file_refuses_invalid_inputs_fail_closed() {
    for (bytes, label) in [
        (vec![], "empty"),
        (b"# only comments\n\n".to_vec(), "comments"),
        (b"_main\0_foo\n".to_vec(), "nul"),
        (vec![0xff, 0xfe], "utf8"),
        (b"_bad symbol\n".to_vec(), "space"),
    ] {
        assert!(
            ValidatedOrderFile::parse_bytes(bytes, label).is_err(),
            "{label}"
        );
    }
}

#[test]
fn order_file_stages_privately_and_cleans_up_on_drop() {
    let dir = std::env::temp_dir().join(format!("exact-order-test-{}", std::process::id()));
    let parsed = ValidatedOrderFile::parse_bytes(
        b"# launch order\n_main\narm64:_exact_session_create\n".to_vec(),
        "launch.order",
    )
    .unwrap();
    assert_eq!(parsed.symbols(), &["_main", "_exact_session_create"]);

    let (path_a, path_b) = {
        let a = parsed.stage_private(&dir).unwrap();
        let b = parsed.stage_private(&dir).unwrap();
        assert_ne!(
            a.path(),
            b.path(),
            "concurrent invocations must get distinct private staging paths"
        );
        let (pa, pb) = (a.path().to_path_buf(), b.path().to_path_buf());
        assert!(pa.exists() && pb.exists());
        assert_eq!(
            a.linker_args(),
            [
                "-Xlinker",
                "-order_file",
                "-Xlinker",
                &pa.display().to_string()
            ]
        );
        (pa, pb)
    };
    assert!(
        !path_a.exists() && !path_b.exists(),
        "staged files must clean up on drop"
    );
    let _ = fs::remove_dir_all(&dir);
}

#[test]
fn link_map_verifier_enforces_resolution_and_order() {
    let map = b"# Object files:\n[  1] app.o\n# Symbols:\n0x1000\t0x10\t[  1] _main\n0x1010\t0x20\t[  1] _exact_session_create\n0x1030\t0x10\t[  1] _exact_session_open\n";
    let ordered = ["_main", "_exact_session_create", "_exact_session_open"].map(String::from);
    assert!(verify_link_map_order(map, &ordered).is_ok());

    // W1 seed: out-of-order symbols refused.
    assert!(verify_link_map_order(map, &["_exact_session_open".into(), "_main".into()]).is_err());

    // W1 seed: unresolved symbol refused.
    assert!(verify_link_map_order(map, &["_main".into(), "_nonexistent_symbol".into()]).is_err());
}

#[test]
fn link_map_keeps_the_first_live_address_and_ignores_stripped_symbols() {
    let map = b"# Symbols:\r\n# Address\tSize    \tFile  Name\r\n\
                    invalid\t0x10\t[  1] _first\r\n\
                    0x1010\t0x10\t[  1] _first\r\n\
                    0x1020\t0x10\t[  1] _second\r\n\
                    0x1030\t0x10\t[  2] _first\r\n\
                    # Dead Stripped Symbols:\r\n0x1040\t0x10\t[  2] _dead";
    let symbols = ["_first", "_first", "_second", "_dead"].map(String::from);
    verify_link_map_order(map, &symbols[..3]).unwrap();
    let err = verify_link_map_order(map, &symbols).unwrap_err();
    assert!(err.to_string().contains("`_dead` did not resolve"), "{err}");
}

#[test]
fn link_map_trims_whitespace_around_addresses_and_symbols() {
    let map = "# Symbols:\n\u{a0}0x1234\t0x10\t[  1] _main\u{a0}";
    verify_link_map_order(map.as_bytes(), &["_main".into()]).unwrap();
}

#[test]
fn optional_order_file_adds_zero_args_when_unset_and_fails_closed_when_invalid() {
    let (dir, mut args) = (
        std::env::temp_dir().join(format!("exact-order-opt-{}", std::process::id())),
        vec!["swiftc".to_owned()],
    );
    assert!(stage_optional(None, &dir, &mut args).unwrap().is_none());
    assert!(stage_optional(Some(Path::new("")), &dir, &mut args).is_err());
    assert!(stage_optional(Some(&dir.join("does-not-exist.order")), &dir, &mut args).is_err());
    assert_eq!(args, ["swiftc"]);

    // Valid file stages privately, appends 4 linker args, and verifies link.map.
    fs::create_dir_all(&dir).unwrap();
    let (src, map_path) = (dir.join("launch.order"), dir.join("link.map"));
    fs::write(&src, "_main\n_exact_session_create\n").unwrap();
    let map_body =
        "# Symbols:\n# Address\tSize    \tFile  Name\n0x1000\t0x10\t[  1] _main\n0x1010\t0x20\t[  1] _exact_session_create\n";
    fs::write(&map_path, map_body).unwrap();
    let staged = stage_optional(Some(&src), &dir, &mut args)
        .unwrap()
        .expect("valid order file should stage");
    assert_eq!(args.len(), 5);
    assert_eq!(&args[1..3], ["-Xlinker", "-order_file"]);
    assert!(staged.verify_link_map(&map_path).is_ok());
    drop(staged);
    let _ = fs::remove_dir_all(&dir);
}
