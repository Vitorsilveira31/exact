use super::{admit, plan, refused, App, Runner};

const RUNNERS: [(&str, Runner); 2] = [
    ("", Runner::Plain),
    ("input aria-label=\"Name\"", Runner::Standard),
];

#[test]
fn windows_admits_stopping_presses_and_keys_but_not_pointer_events() {
    for (extra, runner) in RUNNERS {
        for (binding, parameter) in [
            ("press", ""),
            ("keydown", "(key: string)"),
            ("pointerdown", "(e: PointerEvent)"),
        ] {
            let p = plan(&format!(
                r#"component App:
  action stop{parameter}:
    stopPropagation()
  view:
    column:
      button "Stop" {binding}=stop
      {extra}
"#
            ));
            if binding == "pointerdown" {
                let why = refused(&p);
                assert!(why.contains("stopPropagation"), "{runner:?}: {why}");
            } else {
                let expected = if binding == "keydown" {
                    Runner::Standard
                } else {
                    runner
                };
                assert_eq!(admit(&p, &App::default()).unwrap(), expected, "{binding}");
            }
        }
    }
}

#[test]
fn windows_admits_reachstart_on_a_virtualized_list() {
    for (extra, runner) in RUNNERS {
        let p = plan(&format!(
            r#"component App:
  state visits = 0
  action reach:
    visits = visits + 1
  view:
    column:
      list virtualized=true reachstart=reach estimated-item-height=40 height=80:
        for n in [1,2,3,4] key=n:
          text `${{n}}` height=40
      {extra}
"#
        ));
        assert_eq!(admit(&p, &App::default()).unwrap(), runner);
    }
}
