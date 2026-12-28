#![cfg(exact_native)]

use super::*;
use exact_scene::NativeEvent::{self, *};

const DUE: &str = r#"routes nav
  home "/"
    edit "/edit" modal detents="medium"
component App
  state trace = "!"
  state blocked = false
  state hidden = false
  action act
    trace = trace + "A"
  action typed(key: string)
    trace = trace + "K"
  action check(on: bool)
    trace = trace + "K"
  action left
    trace = trace + "B"
  action cancel
    trace = trace + "C"
  action over(inside: bool)
    trace = trace + "H"
  action disable
    trace = trace + "T"
    blocked = true
  action edit
    trace = trace + "T"
    nav = push(nav, "/edit")
  action fail
    nav = go(nav, "/edit?a=1&a=2")
  action veil
    trace = trace + "T"
    hidden = true
  task alarm mount
    after(5, DUE)
  view
    main navigationKey=`${top(nav).id}` width="100%" height="100%"
      for e in stack(nav) key=e.id
        column navigationKey=`${e.id}`
          if e.name == "home"
            button "Act" press=act hover=over testId="act"
            button "Due" press=DUE testId="due"
            button "Off" press=act disabled=true testId="off"
            column inert=hidden
              input type="search" aria-label="Field" blur=left focus=act keydown=typed cancel=cancel disabled=blocked testId="field"
              input type="checkbox" aria-label="Check" change=check testId="check"
              input submit=act aria-label="Name" testId="name"
              dialog id="ask" close=left testId="ask"
                text "Ask"
            text trace testId="trace"
"#;

fn host(work: &str) -> Host {
    let mut h = Host::new(&contract::compile(&DUE.replace("DUE", work)).unwrap());
    h.engine.install_field_submit();
    h.engine.install_key_receiver();
    h.engine.set_captured_mode(true, true);
    h.engine.open("/").unwrap();
    h.apply(&Op::Present);
    h
}

fn trace<const D: bool, const E: bool, const R: bool, const S: u32>(
    engine: &CoreEngine<D, E, R, S>,
) -> String {
    let trace = engine.session.as_ref().unwrap().slot_by_name("trace");
    trace.unwrap().as_str().unwrap().into()
}

/// Posts an input at `at`, with work due at 5 and the live clock at 10. `queued` posts the same
/// work as an earlier press instead. Returns the input's verdict and the trace of what ran.
fn deliver(
    work: &str,
    name: &str,
    input: impl FnOnce(Target) -> Event,
    at: f64,
    queued: bool,
) -> (Verdict, String) {
    let mut h = host(work);
    let (node, due) = (h.node(name), h.node("due"));
    let target = Target::new(
        h.scene.header.revision,
        node,
        h.scene.item(node).unwrap().node.generation,
    );
    let shown = h.engine.shown_identity();
    if queued {
        let press = Event::Press { node: due };
        assert_eq!(h.engine.post_at(press, 1.), Verdict::Queued);
    } else {
        h.engine.live_clock(Box::new(|| 10.));
        assert_eq!(h.engine.armed_deadline().unwrap().time.at_ms, 5.);
    }
    let input = input(target);
    let posted = h
        .engine
        .post_shown_at(shown, target.revision, target.generation, input, at);
    assert_eq!(posted, Verdict::Queued);
    if queued {
        h.engine.run();
    }
    let verdict = h.engine.run();
    (verdict, trace(&h.engine))
}

fn native(kind: NativeEvent) -> impl FnOnce(Target) -> Event {
    let value = match kind {
        Key => "a\na\nfalse\nfalse",
        ControlChange => "true",
        _ => "",
    };
    move |target| Event::Native {
        target,
        kind,
        request: 0,
        value: value.into(),
    }
}

#[test]
fn an_input_is_judged_after_the_work_due_before_it() {
    use Verdict::{Accepted, Dropped};
    for queued in [false, true] {
        for (work, name, kind, verdict, trace) in [
            // The page that the work opens covers the control.
            ("edit", "act", Activate, Dropped, "!T"),
            ("edit", "field", Key, Dropped, "!T"),
            ("edit", "check", ControlChange, Dropped, "!T"),
            ("disable", "field", Focus, Dropped, "!T"),
            // The control was live when the person left it, cancelled the search or closed it.
            ("disable", "field", Blur, Accepted, "!TB"),
            ("disable", "field", RequestClose, Accepted, "!TC"),
            ("edit", "field", Blur, Accepted, "!TB"),
            ("edit", "field", RequestClose, Accepted, "!TC"),
            ("edit", "ask", Close, Accepted, "!TB"),
            // An inert field reports nothing. A modal dialog leaves its inert region.
            ("veil", "field", Blur, Dropped, "!T"),
            ("veil", "field", RequestClose, Dropped, "!T"),
            ("veil", "ask", Close, Accepted, "!TB"),
        ] {
            let seen = deliver(work, name, native(kind), 6., queued);
            let case = format!("{work} {name} {kind:?} queued={queued}");
            assert_eq!(seen, (verdict, trace.into()), "{case}");
        }
        let submit = |target| Event::Submit { target };
        let seen = deliver("edit", "name", submit, 6., queued);
        assert_eq!(seen, (Dropped, "!T".into()), "submit queued={queued}");
    }
    // Work due after the input's arrival does not judge it.
    let before = deliver("edit", "act", native(Activate), 4., false);
    assert_eq!(before, (Accepted, "!A".into()));
}

#[test]
fn a_dropped_input_reports_the_failure_of_the_work_due_before_it() {
    let failed = (Verdict::CommitRefused, "!".to_string());
    let press = |target: Target| Event::Press { node: target.node };
    assert_eq!(deliver("fail", "off", native(Activate), 6., false), failed);
    assert_eq!(deliver("fail", "off", press, 6., false), failed);
}

#[test]
fn a_blur_posted_before_the_host_refuses_a_revision_is_dropped_during_recovery() {
    let mut h = host("act");
    let (node, act) = (h.node("field"), h.node("act"));
    let generation = h.scene.item(node).unwrap().node.generation;
    let target = Target::new(h.scene.header.revision, node, generation);
    h.engine.post(Event::Press { node: act });
    assert_eq!(h.engine.run(), Verdict::Accepted);
    let frame = h.engine.take_revision().unwrap().unwrap().header;
    let shown = h.engine.shown_identity();
    let blur = native(Blur)(target);
    let posted = h
        .engine
        .post_shown(shown, target.revision, generation, blur);
    assert_eq!(posted, Verdict::Queued);
    let refused = Acknowledgement::new(frame.session, frame.revision, frame.generation);
    assert_eq!(h.engine.refuse(refused), Verdict::Accepted);
    assert_eq!(h.engine.run(), Verdict::Dropped);
    assert_eq!(trace(&h.engine), "!A");
}

/// `DUE` beside two canvases whose first drawings have arrived one by one, which puts the canvas
/// revision, also returned, two ahead of the core revision.
#[cfg(all(exact_canvas_draw, feature = "canvas-draw"))]
fn drawing(work: &str) -> (CoreDrawing, u64) {
    use exact_engine_api::{DrawList, DrawSession, Draws, Reply};
    let source = DUE.replace("DUE", work).replace(
        "            text trace",
        "            canvas surface=chart(1) width=120 height=80
            canvas surface=chart(2) width=120 height=80
            text trace",
    );
    let mut core = Host::new(&contract::compile(&source).unwrap()).engine;
    core.install_field_submit();
    core.install_key_receiver();
    core.install_hover_receiver();
    let draws = DrawSession::new(7).advance();
    let mut e = CoreDrawing::new(core, draws, &["chart"], 1.).unwrap();
    e.set_captured_mode(true, true);
    e.open("/").unwrap();
    let mut outer = present(&mut e);
    for draw in e.take_draws().unwrap() {
        let reply = Reply::Drawn(Ok(DrawList {
            lists: vec![],
            wants_frame: false,
        }));
        assert_eq!(e.deliver(&draw.capability, reply), Verdict::Accepted);
        outer = present(&mut e);
    }
    (e, outer)
}

#[cfg(all(exact_canvas_draw, feature = "canvas-draw"))]
fn present(e: &mut CoreDrawing) -> u64 {
    let frame = e.take_canvas_revision().unwrap().unwrap();
    e.acknowledge_canvas(&frame.acknowledgement);
    frame.scene.header.revision
}

#[cfg(all(exact_canvas_draw, feature = "canvas-draw"))]
fn find(e: &mut CoreDrawing, id: &str) -> Node {
    match e.sync(Question::Find { test_id: id.into() }) {
        Ok(Answered::Node(Some(node))) => node,
        _ => panic!("missing {id}"),
    }
}

#[cfg(all(exact_canvas_draw, feature = "canvas-draw"))]
#[test]
fn a_blur_on_a_drawing_is_judged_at_its_translated_revision() {
    for (ahead, verdict, seen) in [(0, Verdict::Accepted, "!TB"), (1, Verdict::Dropped, "!T")] {
        let (mut e, outer) = drawing("disable");
        let (node, due) = (find(&mut e, "field"), find(&mut e, "due"));
        let scene = e.view.scene.snapshot();
        assert!(outer > scene.header.revision);
        let generation = scene.item(node).unwrap().node.generation;
        let shown = e.shown_identity();
        assert_eq!(e.post(Event::Press { node: due }), Verdict::Queued);
        let revision = outer + ahead;
        let blur = native(Blur)(Target::new(revision, node, generation));
        let posted = e.post_shown(shown, revision, generation, blur);
        assert_eq!(posted, Verdict::Queued);
        assert_eq!(e.run(), Verdict::Accepted);
        assert_eq!(e.run(), verdict, "ahead={ahead}");
        assert_eq!(trace(&e), seen, "ahead={ahead}");
    }
}

/// A canvas revision counts apart from the core revisions, so an old one can equal a core
/// revision that the controls have on screen.
#[cfg(all(exact_canvas_draw, feature = "canvas-draw"))]
#[test]
fn an_input_from_an_old_canvas_reaches_no_control_at_the_equal_core_revision() {
    type Input = fn(Target) -> Event;
    let cases: [(&str, Input, &str); 5] = [
        ("act", |t| Event::Press { node: t.node }, "A"),
        ("field", |t| native(Blur)(t), "B"),
        ("field", |t| native(Key)(t), "K"),
        ("check", |t| native(ControlChange)(t), "K"),
        ("name", |target| Event::Submit { target }, "A"),
    ];
    for (name, input, heard) in cases {
        let (mut e, mut outer) = drawing("act");
        let act = find(&mut e, "act");
        let mut seen = String::from("!");
        for _ in 0..3 {
            assert_eq!(e.post(Event::Press { node: act }), Verdict::Queued);
            assert_eq!(e.run(), Verdict::Accepted);
            outer = present(&mut e);
            seen.push('A');
        }
        let node = find(&mut e, name);
        let scene = e.view.scene.snapshot();
        let core = scene.header.revision;
        let generation = scene.item(node).unwrap().node.generation;
        assert!(
            core < outer - 1,
            "the canvas on screen and the one before it are later"
        );
        for (revision, verdict) in [
            (core, Verdict::Dropped),
            (outer - 1, Verdict::Accepted),
            (outer, Verdict::Accepted),
        ] {
            let shown = e.shown_identity();
            let event = input(Target::new(revision, node, generation));
            let posted = e.post_shown(shown, revision, generation, event);
            assert_eq!(posted, Verdict::Queued, "{name}");
            assert_eq!(e.run(), verdict, "{name} {revision}");
            if verdict == Verdict::Accepted {
                seen.push_str(heard);
            }
            assert_eq!(trace(&e), seen, "{name} {revision}");
        }
    }
}

/// The pointer can leave a control in a canvas that the host then refuses, or that is no longer on
/// screen. The leave still ends the hover, and nothing else from that canvas arrives.
#[cfg(all(exact_canvas_draw, feature = "canvas-draw"))]
#[test]
fn an_end_from_a_refused_or_an_old_canvas_arrives() {
    for refuses in [true, false] {
        let (mut e, first) = drawing("act");
        let act = find(&mut e, "act");
        let generation = e.node_generation(act).unwrap();
        let mut lost = first;
        for turn in 0..3 {
            assert_eq!(e.post(Event::Press { node: act }), Verdict::Queued);
            assert_eq!(e.run(), Verdict::Accepted);
            if refuses && turn == 2 {
                let frame = e.take_canvas_revision().unwrap().unwrap();
                lost = frame.scene.header.revision;
                assert_eq!(e.refuse_canvas(&frame.acknowledgement), Verdict::Accepted);
            } else {
                present(&mut e);
            }
        }
        for (kind, verdict, seen) in [
            (HoverEnter, Verdict::Dropped, "!AAA"),
            (HoverLeave, Verdict::Accepted, "!AAAH"),
        ] {
            let shown = e.shown_identity();
            let event = native(kind)(Target::new(lost, act, generation));
            let posted = e.post_shown(shown, lost, generation, event);
            assert_eq!(posted, Verdict::Queued);
            assert_eq!(e.run(), verdict, "{kind:?} refuses={refuses}");
            assert_eq!(trace(&e), seen, "{kind:?} refuses={refuses}");
        }
    }
}
