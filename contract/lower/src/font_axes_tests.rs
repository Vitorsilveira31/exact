use super::*;

/// An sfnt holding one `fvar` with the given axes.
fn font(axes: &[(&[u8; 4], f32, f32, f32)]) -> Vec<u8> {
    let fixed = |v: f32| ((v * 65536.0) as i32).to_be_bytes();
    let mut fvar = Vec::new();
    fvar.extend([0, 1, 0, 0, 0, 16, 0, 2]);
    fvar.extend((axes.len() as u16).to_be_bytes());
    fvar.extend([0, 20, 0, 0, 0, 0]);
    for (tag, min, default, max) in axes {
        fvar.extend(*tag);
        fvar.extend(fixed(*min));
        fvar.extend(fixed(*default));
        fvar.extend(fixed(*max));
        fvar.extend([0, 0, 1, 0]);
    }
    let mut out = vec![0, 1, 0, 0, 0, 1, 0, 16, 0, 0, 0, 0];
    out.extend(b"fvar");
    out.extend([0; 4]);
    out.extend(28u32.to_be_bytes());
    out.extend((fvar.len() as u32).to_be_bytes());
    out.extend(fvar);
    out
}

#[test]
fn a_variable_face_reports_its_weight_width_and_size_ranges() {
    let bytes = font(&[
        (b"opsz", 8.0, 14.0, 144.0),
        (b"wght", 100.0, 400.0, 1000.0),
        (b"wdth", 25.0, 100.0, 151.0),
    ]);
    assert_eq!(
        read(&bytes),
        Axes {
            wght: Some([100.0, 1000.0]),
            wdth: Some([25.0, 151.0]),
            opsz: Some([8.0, 144.0]),
        }
    );
}

#[test]
fn a_static_or_unreadable_face_has_no_ranges() {
    assert_eq!(read(&[0, 1, 0, 0, 0, 0]), Axes::default());
    assert_eq!(read(b"not a font"), Axes::default());
    let mut truncated = font(&[(b"wght", 100.0, 400.0, 900.0)]);
    truncated.truncate(40);
    assert_eq!(read(&truncated), Axes::default());
}
