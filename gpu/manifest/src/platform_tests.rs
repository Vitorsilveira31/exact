use super::*;

const ABI: &str = "test/1";

fn layout(format: VertexFormat) -> Vec<VertexLayout> {
    vec![VertexLayout {
        stride: 16,
        step: VertexStep::Vertex,
        attributes: vec![VertexAttribute {
            format,
            offset: 0,
            location: 0,
        }],
    }]
}

fn shader(key: u8) -> BakedPlatformShader {
    let entry = |name: &str, stage, vertex_inputs| ShaderEntryReflection {
        name: name.into(),
        stage,
        bindings: vec![],
        vertex_inputs,
    };
    BakedPlatformShader::new(
        ABI,
        ShaderReflection {
            key: ShaderKey([key; 32]),
            entries: vec![
                entry(
                    "v",
                    Stages::Vertex,
                    vec![VertexInput::new(0, ScalarKind::Float)],
                ),
                entry("f", Stages::Fragment, vec![]),
            ],
        },
        &[
            &layout(VertexFormat::Float32x4),
            &layout(VertexFormat::Uint32),
        ],
        vec![b"vertex".to_vec(), b"fragment".to_vec()],
    )
    .unwrap()
}

#[test]
fn seeded_changed_cut_or_extended_platform_files_are_refused() {
    let entries = [shader(1), shader(2)];
    let bytes = encode_platform_manifest(ABI, &entries).unwrap();
    assert_eq!(decode_platform_manifest(&bytes, ABI).unwrap(), entries);
    for at in 0..bytes.len() {
        let mut flipped = bytes.clone();
        flipped[at] ^= 1;
        assert!(decode_platform_manifest(&flipped, ABI).is_err(), "{at}");
        assert!(decode_platform_manifest(&bytes[..at], ABI).is_err(), "{at}");
    }
    let extended = [&bytes[..], &[0]].concat();
    assert!(decode_platform_manifest(&extended, ABI).is_err());
}

#[test]
fn seeded_a_record_moved_to_another_target_breaks_its_seal() {
    let error = decode_platform_manifest(&encode_platform_manifest(ABI, &[]).unwrap(), "test/2");
    assert!(error.unwrap_err().contains("baked for `test/1`"));
    let error = encode_platform_manifest("test/2", &[shader(1)]).unwrap_err();
    assert!(error.contains("SHA-256 mismatch"), "{error}");
    assert!(encode_platform_manifest("", &[]).is_err());
}

#[test]
fn seeded_malformed_platform_records_are_refused() {
    for entries in [[shader(2), shader(1)], [shader(1), shader(1)]] {
        let error = encode_platform_manifest(ABI, &entries).unwrap_err();
        assert!(error.contains("reordered"), "{error}");
    }
    let refused = |change: fn(&mut BakedPlatformShader), reason: &str| {
        let mut shader = shader(1);
        change(&mut shader);
        shader.manifest_sha256 = shader.digest(ABI);
        let error = encode_platform_manifest(ABI, &[shader]).unwrap_err();
        assert!(error.contains(reason), "{error}");
    };
    refused(|s| drop(s.artifacts.pop()), "one artifact");
    refused(|s| s.artifacts[1].clear(), "one artifact");
    refused(|s| s.vertex_layouts.reverse(), "vertex layouts");
    refused(|s| s.vertex_layouts.clear(), "vertex layouts");
    refused(
        |s| s.reflection.entries[1] = s.reflection.entries[0].clone(),
        "entry identity",
    );
}

#[test]
fn an_artifact_is_found_by_its_stage_name_and_vertex_layout() {
    let shader = shader(1);
    let float = layout(VertexFormat::Float32x4);
    let found = shader.artifact(Stages::Vertex, b"v", &float).unwrap();
    assert_eq!((found.0.name.as_str(), found.1), ("v", &b"vertex"[..]));
    let found = shader.artifact(Stages::Fragment, b"f", &[]).unwrap();
    assert_eq!(found.1, b"fragment");
    for (stage, name, layouts, reason) in [
        (
            Stages::Vertex,
            "v",
            vec![],
            "missing platform vertex layout",
        ),
        (Stages::Vertex, "f", float, "entry mismatch"),
        (Stages::Fragment, "v", vec![], "entry mismatch"),
        // The layout is in the record, and supplies the wrong kind to this entry.
        (
            Stages::Vertex,
            "v",
            layout(VertexFormat::Uint32),
            "incompatible attributes",
        ),
    ] {
        let error = shader
            .artifact(stage, name.as_bytes(), &layouts)
            .unwrap_err();
        assert!(error.contains(reason), "{error}");
    }
}
