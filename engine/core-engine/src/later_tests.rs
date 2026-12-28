use super::*;
use crate::failure_tests::{Host, Op};

/// Row 48 is the first that starts one and a half windows below the top of its page.
fn opened(rows: &str, press: &'static str) -> Host {
    let source = format!(
        r#"routes nav:
  home "/":
    page "/page"

component App:
  state gap = 0
  action follow(url: string):
    nav = go(nav, url)
  action back:
    nav = back(nav)
  action open:
    nav = go(nav, "/page")
  action reach:
    nav = go(nav, "/page")
    focus("row-190")
  action last:
    focus("row-190")
  action spread:
    gap = gap + 4
  view:
    main navigationKey=`${{top(nav).id}}` navigationBack="back" navigate=follow width="100%" height="100%":
      for e in stack(nav) key=e.id:
        if e.name == "home":
          column navigationKey=`${{e.id}}`:
            button press=open testId="open":
              text "Open"
            button press=reach testId="reach":
              text "Reach"
        if e.name == "page":
          column navigationKey=`${{e.id}}` position="absolute" inset=0:
            button press=last testId="last":
              text "Last"
            button press=spread testId="spread":
              text "Spread"
            for i in range(3) key=i:
              box height=5 background-color="blue" translate=`${{gap}}px ${{i}}px`
            scroll flex=1 min-height=0:
              for n in range(200) key=n:
                row height=20 {rows} id=`row-${{n}}` testId=`row-${{n}}`:
                  text `Row ${{n}}`
"#
    );
    let mut host = Host::new(&contract::compile(&source).unwrap());
    host.apply(&Op::Open("/"));
    settle(&mut host);
    host.apply(&Op::Press(press));
    assert!(present(&mut host));
    host
}

fn present(host: &mut Host) -> bool {
    host.apply(&Op::Present).starts_with("taken")
}

/// Take as a host does until two takes in a row bring nothing. Returns the revisions.
fn settle(host: &mut Host) -> usize {
    let (mut taken, mut empty) = (0, 0);
    while empty < 2 {
        let presents = present(host);
        taken += usize::from(presents);
        empty = if presents { 0 } else { empty + 1 };
    }
    assert_eq!(
        host.scene.tables(),
        host.engine.view.scene.snapshot().tables()
    );
    taken
}

fn has(host: &mut Host, name: &str) -> bool {
    let node = host.node(name);
    host.scene.item(node).is_some()
}

fn commands(host: &mut Host) -> Vec<HostCommand> {
    let h = host.scene.header;
    let shown = Acknowledgement::new(h.session, h.revision, h.generation);
    let mut commands = host.engine.take_acknowledged_host_commands(shown);
    commands.extend(host.engine.take_host_commands());
    commands
}

#[test]
fn the_far_rows_of_a_page_follow_when_a_host_takes_again() {
    let mut host = opened("", "open");
    assert!(has(&mut host, "row-47") && !has(&mut host, "row-48"));
    assert!(
        !present(&mut host),
        "the first take after the page finds nothing"
    );
    assert!(present(&mut host));
    assert!(has(&mut host, "row-48") && !has(&mut host, "row-199"));
    assert_eq!(settle(&mut host), 1);
}

#[test]
fn a_command_finds_the_row_it_names() {
    let mut host = opened("", "open");
    host.apply(&Op::Press("last"));
    assert_eq!(commands(&mut host), []);
    assert_eq!((present(&mut host), present(&mut host)), (false, true));
    let row = host.node("row-190");
    assert!(host.scene.item(row).is_some());
    assert_eq!(commands(&mut host), [HostCommand::Focus(row)]);
    assert_eq!(settle(&mut host), 0, "a command brings every row");

    let mut host = opened("", "reach");
    let row = host.node("row-190");
    assert!(
        host.scene.item(row).is_some(),
        "the page came without the row to focus"
    );
    assert_eq!(commands(&mut host), [HostCommand::Focus(row)]);
    assert_eq!(settle(&mut host), 0);
}

#[test]
fn a_change_while_rows_wait_reaches_them() {
    // The press changes the waiting rows too, it moves them, or it only moves the boxes above.
    for rows in ["padding-left=gap", "translate=`0px ${gap}px`", ""] {
        let mut host = opened(rows, "open");
        assert!(!has(&mut host, "row-199"), "{rows}");
        for _ in 0..2 {
            host.apply(&Op::Press("spread"));
            assert!(present(&mut host), "{rows}");
        }
        settle(&mut host);
        assert!(has(&mut host, "row-199"), "{rows}");
    }
}
