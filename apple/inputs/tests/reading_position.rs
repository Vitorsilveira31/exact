use super::*;

#[test]
fn window_ownership_survives_acknowledgement() {
    let (mut session, _, target) = scroll_session(false, 12);
    let raw = std::ptr::from_mut(&mut session).cast();
    assert!(unsafe { captured::both::windowed_list(raw, target.node) });
}

#[test]
fn plain_list_correction_does_not_complete_a_gesture() {
    let plan = contract::compile(
        r#"component App:
  state ends = 0
  action finish:
    ends = ends + 1
  view:
    list virtualized=false testId="scroller" height=200 scrollend=finish:
      for i in range(15) key=i:
        text `Row ${i}` height=60
"#,
    )
    .unwrap()
    .encode();
    let engine =
        exact_apple_session::core_engine(&plan, 3, Box::new(Measured), DEFAULT_VIEWPORT).unwrap();
    let mut session = Session::prepared::<true>(engine).unwrap();
    let (ack, target) = present_scroller(&mut session);
    let raw = std::ptr::from_mut(&mut session).cast();
    assert!(!unsafe { captured::both::windowed_list(raw, target.node) });
    for offset in [310., 330.] {
        assert!(unsafe {
            captured::both::scrolled(
                raw,
                ack.session,
                ack.generation,
                &target,
                offset,
                700.,
                false,
            )
        });
    }
    assert_eq!(
        session
            .engine()
            .unwrap()
            .engine
            .state(&["ends".into()])
            .unwrap(),
        ["0"]
    );
}
