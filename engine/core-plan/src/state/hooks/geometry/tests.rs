use super::*;

#[test]
fn only_a_mounted_field_and_an_ordered_range_reach_the_host() {
    let mut geometry = Geometry::default();
    geometry.fields.insert("draft".into(), [7, 2]);
    let read = |geometry: &Geometry, id: &str, start, end| {
        let args = [Value::str(id), Value::Number(start), Value::Number(end)];
        geometry.read(Stdlib::RangeFrame, &args, 0).unwrap()
    };
    let empty = geometry_record(None);
    assert_eq!(read(&geometry, "draft", 1., 3.), empty);
    // The host answers with what it was asked for.
    geometry.ranges = Some(Rc::new(|[node, generation], [start, end]| {
        Some([node, generation, start, end].map(f64::from))
    }));
    let asked = |a, b| geometry_record(Some([7., 2., a, b]));
    assert_eq!(read(&geometry, "draft", 1., 3.), asked(1., 3.));
    assert_eq!(read(&geometry, "draft", 1.5, 3.9), asked(1., 3.));
    assert_eq!(read(&geometry, "draft", 2., 2.), asked(2., 2.));
    for (start, end) in [(-0.1, 3.), (3., 2.), (0., 5e9), (f64::NAN, 1.)] {
        assert_eq!(read(&geometry, "draft", start, end), empty, "{start} {end}");
    }
    assert_eq!(read(&geometry, "other", 1., 3.), empty);
}
