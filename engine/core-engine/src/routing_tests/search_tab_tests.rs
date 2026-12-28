use super::*;
use exact_scene::{NativeEvent, Observed, Phase, Target};

fn source() -> &'static str {
    let recipe = include_str!("../../../../contract/reference/docs/recipes/tabs.md");
    let (_, section) = recipe
        .split_once("\n## Return from a search tab\n")
        .unwrap();
    let (_, block) = section.split_once("```contract\n").unwrap();
    block.split_once("```").unwrap().0
}

fn opened(source: &str) -> Host {
    let mut h = Host::new(&contract::compile(source).unwrap());
    h.engine.open("/").unwrap();
    h.apply(&Op::Present);
    h
}

fn press(h: &mut Host, name: &'static str) {
    h.apply(&Op::Press(name));
    h.apply(&Op::Present);
}

fn router(h: &Host) -> exact_route::Router {
    let (routes, value) = h.engine.session.as_ref().unwrap().route().unwrap();
    routes.router(value).unwrap()
}

fn query(h: &Host) -> String {
    let texts = h.scene.all_reading_order().into_iter();
    texts
        .filter_map(|n| h.scene.row::<exact_scene::Text>(n))
        .find_map(|(_, text)| text.strip_prefix("Results for ").map(str::to_owned))
        .expect("the results")
}

/// Report the field's text, as UIKit does for typing and for its clear button.
fn edit(h: &mut Host, text: &str) {
    let id = h.node("search");
    let head = h.scene.header;
    let mut record = Observation::new(
        head.session,
        head.revision,
        head.generation,
        id,
        h.scene.item(id).unwrap().node.generation,
        1,
        Observed::Value as u32,
        Phase::Completed as u32,
    );
    record.value_count = text.len() as u32;
    let value = text.as_bytes().to_vec();
    assert_eq!(
        h.engine.post(Event::Observed { record, value }),
        Verdict::Queued
    );
    assert_eq!(h.engine.run(), Verdict::Accepted);
    h.apply(&Op::Present);
}

/// Report that UIKit's Cancel closed the search.
fn cancel(h: &mut Host) {
    let id = h.node("search");
    let revision = h.scene.header.revision;
    let generation = h.scene.item(id).unwrap().node.generation;
    let close = Event::Shown {
        revision,
        generation,
        input: Box::new(Event::Native {
            target: Target::new(revision, id, generation),
            kind: NativeEvent::RequestClose,
            request: 1,
            value: String::new(),
        }),
    };
    assert_eq!(h.engine.enqueue(close, false, true), Verdict::Queued);
    assert_eq!(h.engine.run(), Verdict::Accepted);
    h.apply(&Op::Present);
}

#[test]
fn cancel_in_a_search_tab_returns_to_the_stack_it_was_opened_from() {
    let mut h = opened(source());
    press(&mut h, "card-1");
    press(&mut h, "related-1");
    let library = router(&h);
    assert_eq!(library.tabs[0].stack.len(), 3);

    for _ in 0..2 {
        press(&mut h, "tab-find");
        assert_eq!(query(&h), "");
        edit(&mut h, "bird");
        assert_eq!(query(&h), "bird");
        // Reselecting Search must not make it the tab to return to.
        press(&mut h, "tab-find");
        edit(&mut h, "");
        assert_eq!(
            (router(&h).tab.as_str(), query(&h)),
            ("find", String::new())
        );
        edit(&mut h, "bird");
        cancel(&mut h);
        let back = router(&h);
        assert_eq!(back.tab, "library");
        assert_eq!(back.tabs[0], library.tabs[0]);
        // The next visit mounts a new field, which takes the focus again.
        let field = h.engine.sync(Question::Find {
            test_id: "search".into(),
        });
        assert!(matches!(field, Ok(Answered::Node(None))), "{field:?}");
    }

    press(&mut h, "tab-stats");
    press(&mut h, "tab-find");
    cancel(&mut h);
    assert_eq!(router(&h).tab, "stats");
    press(&mut h, "tab-library");
    assert_eq!(router(&h).tabs[0], library.tabs[0]);
}

#[test]
fn cancel_without_a_handler_stays_on_the_search_tab() {
    let landing = source().replace("cancel=leave\n", "\n");
    assert_ne!(landing, source());
    let mut h = opened(&landing);
    press(&mut h, "tab-find");
    edit(&mut h, "bird");
    cancel(&mut h);
    assert_eq!(router(&h).tab, "find");
    h.node("search");
}
