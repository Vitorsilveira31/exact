use super::*;

#[test]
fn seeded_collection_calls_settle_once_even_if_the_worker_stops() {
    use exact_engine_api::{Call, Reply};
    let window = || {
        let (send, receive) = mpsc::sync_channel(1);
        let calls = CollectionCalls {
            worker: Destination::Script(Box::new(Worker::<false> {
                send: Some(send),
                thread: None,
                owner: Arc::default(),
                files: (),
            })),
            replies: Arc::default(),
            pending: HashMap::new(),
            next: 0,
        };
        (calls, receive)
    };
    let request = |capability| Call {
        capability,
        target: "summary".into(),
        source: "heading".into(),
        args: vec![],
    };
    let (mut previous, old) = window();
    previous.dispatch(vec![request(1)], false, |_| None);
    let late = old.try_recv().unwrap().answer;
    drop(previous);

    let (mut current, queue) = window();
    current.dispatch(vec![request(2), request(3)], false, |_| None);
    late.give(Ok(exact_plan::Value::Bool(true)));
    let mut failed = Vec::new();
    let mut drain = |calls: &mut CollectionCalls<_>| {
        calls.drain(|key, reply| {
            assert!(matches!(reply, Reply::Called(Err(_))));
            failed.push(key);
        });
    };
    drain(&mut current);
    assert_eq!(current.pending.len(), 1);
    drop(queue.try_recv().unwrap());
    drop(queue);
    current.dispatch(vec![request(4)], false, |_| None);
    drain(&mut current);
    drain(&mut current);
    assert_eq!(failed, [3, 2, 4]);
    assert!(current.pending.is_empty());
}
