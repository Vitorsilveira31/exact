use super::*;

fn schedules() -> Vec<Vec<u64>> {
    let mut rng = 17u64;
    (0..1000)
        .map(|_| {
            (0..16)
                .map(|_| {
                    rng = rng.wrapping_mul(6364136223846793005).wrapping_add(1);
                    (rng >> 32) % 5
                })
                .collect()
        })
        .collect()
}
#[test]
fn generated_schedules_are_distinct_and_cover_all_adjacent_calls() {
    use std::collections::BTreeSet;
    let schedules = schedules();
    let distinct: BTreeSet<_> = schedules.iter().collect();
    println!("distinct schedules: {}", distinct.len());
    assert_eq!(distinct.len(), 1000);
    let pairs: BTreeSet<_> = schedules
        .iter()
        .flat_map(|s| s.windows(2).map(|p| (p[0], p[1])))
        .collect();
    assert!(
        pairs.contains(&(0, 2)),
        "a post immediately followed by acknowledgement"
    );
    assert_eq!(pairs.len(), 25);
}
fn ordered(seed: Seed) -> bool {
    let h = harness(128, true, seed);
    h.worker.post(Event::Back).unwrap();
    h.entered.recv_timeout(HANG).unwrap();
    for (round, schedule) in schedules().into_iter().enumerate() {
        let mut expected = if round == 0 {
            vec!["Back".into()]
        } else {
            vec![]
        };
        for (i, call) in schedule.into_iter().enumerate() {
            let i = i as u32;
            match call {
                0 => {
                    h.worker.post(Event::Press { node: i }).unwrap();
                    expected.push(format!("Press {{ node: {i} }}"));
                }
                1 => {
                    h.worker.deliver(i as u64, reply()).unwrap();
                    expected.push(format!("deliver {i}"));
                }
                2 => {
                    h.worker.acknowledge(ack(i as u64)).unwrap();
                    expected.push(format!("ack {i}"));
                }
                3 => {
                    let key = i % 2 == 0;
                    h.worker
                        .set_window_page(key, !key, false, i as u16)
                        .unwrap();
                    expected.push(format!("page {key} {} false {i}", !key));
                    h.worker.set_presented_dialogs(vec![i, i + 1]).unwrap();
                    expected.push(format!("dialogs [{i}, {}]", i + 1));
                }
                _ => {
                    h.worker.resize(viewport(i)).unwrap();
                    expected.push(format!("resize {i}"));
                    let top = i + 1;
                    h.worker
                        .resize_with_insets(
                            viewport(i),
                            SafeAreaInsets {
                                top: top as f32,
                                ..Default::default()
                            },
                        )
                        .unwrap();
                    expected.push(format!("insets {i} {top}"));
                }
            }
        }
        if round == 0 {
            h.release.send(()).unwrap();
        }
        barrier(&h.worker);
        let got: Vec<_> = h.log.try_iter().collect();
        h.worker.drain();
        if got != expected {
            return false;
        }
    }
    true
}
#[test]
fn a_thousand_seeded_interleavings_keep_posting_order() {
    assert!(ordered(Seed::None));
}
#[test]
fn seeded_an_acknowledgement_overtakes_input() {
    assert!(!ordered(Seed::Reorder));
}
#[test]
fn two_posting_threads_keep_each_threads_order() {
    let h = harness(4096, false, Seed::None);
    std::thread::scope(|scope| {
        for lane in 0..2 {
            let w = &h.worker;
            scope.spawn(move || {
                for i in 0..1000 {
                    w.post(Event::Press {
                        node: lane * 1000 + i,
                    })
                    .unwrap();
                }
            });
        }
    });
    barrier(&h.worker);
    let all: Vec<u32> = h
        .log
        .try_iter()
        .map(|s| s.split_whitespace().nth(3).unwrap().parse().unwrap())
        .collect();
    for lane in 0..2 {
        assert_eq!(
            all.iter()
                .copied()
                .filter(|i| i / 1000 == lane)
                .collect::<Vec<_>>(),
            (lane * 1000..lane * 1000 + 1000).collect::<Vec<_>>()
        );
    }
}
