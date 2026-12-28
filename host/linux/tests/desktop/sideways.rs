use super::*;

#[gtk4::test]
#[ignore = "requires a GTK display"]
fn a_right_to_left_rail_opens_and_stays_at_its_right_end() {
    let (tx, _) = mpsc::channel();
    let rail = scroll::Scroll::new(target(&note(), "title"), tx);
    rail.window.set_size_request(240, 40);
    let fixed = Fixed::new();
    fixed.put(&rail.window, 0., 0.);
    let window = Window::builder().child(&fixed).build();
    let x = rail.window.hadjustment();
    let show = |width, leftward| {
        rail.apply(&Port {
            extent: (width, 40),
            hide_bars: true,
            leftward,
            joins_press: false,
            across: false,
            quiet: None,
            program: None,
            rows: None,
            snap: Default::default(),
        });
        window.present();
        settle_composition();
        wait_for_editor_frame(&window);
        (x.value(), x.upper() - x.page_size())
    };
    assert_eq!(show(640, true), (400., 400.));
    // A new card leaves the reader 300 from the start. So does another reading direction.
    x.set_value(100.);
    assert_eq!(show(740, true), (200., 500.));
    assert_eq!(show(740, false), (300., 500.));
    assert_eq!(show(740, true), (200., 500.));
    // Content that fitted opens at its start again.
    assert_eq!(show(200, true), (0., 0.));
    assert_eq!(show(640, true), (400., 400.));
    window.close();
}
