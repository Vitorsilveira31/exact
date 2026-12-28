//! What the engine reads after a scroll that needs no other rows.
use super::*;

#[test]
fn seeded_one_pixel_steps_reach_the_engine_and_keep_the_rows() {
    let plan = contract::compile(
        r#"component App:
  view:
    list listStyle="none" virtualized=true estimated-item-height=20 width=200 height=60 testId="list":
      for i in range(200) key=i:
        view height=20
"#,
    )
    .unwrap();
    let mut host = Host::boot(plan, "/", (), (), (200, 60)).unwrap();
    host.frame().unwrap();
    let list = host.find("list").unwrap();
    let rows = |host: &Host| host.snapshot().item(list).unwrap().children.clone();
    let scroll = |host: &mut Host, offset| {
        let maximum = 3940.;
        host.report_scroll(list, exact_engine_api::ScrollPosition { offset, maximum })
            .unwrap();
        host.frame().unwrap();
    };
    // The opening frame mounts few rows, and this step fills the buffer.
    scroll(&mut host, 30.);
    let mounted = rows(&host);
    for offset in [19., 20., 21., 20.] {
        scroll(&mut host, offset);
        let position = host.engine().probe_window_position(list).unwrap();
        assert_eq!(position.offset, offset);
        assert_eq!(rows(&host), mounted);
    }
}
