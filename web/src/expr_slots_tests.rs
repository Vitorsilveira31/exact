use super::*;

fn js(slots: &[Entry]) -> Vec<String> {
    slots.iter().map(|e| e.js.clone()).collect()
}

/// Random nested branches, each compared with a copy of all its slots.
fn arm(slots: &mut Slots, copy: &mut Vec<String>, next: &mut dyn FnMut() -> usize, depth: usize) {
    for _ in 0..next() % 6 {
        let value = next().to_string();
        match next() % 9 {
            0..=2 => {
                slots.push(entry(value.clone(), true));
                copy.push(value);
            }
            3 => assert_eq!(slots.pop().map(|e| e.js), copy.pop()),
            4 => {
                if let Some(last) = slots.last_mut() {
                    last.js = value.clone();
                    *copy.last_mut().unwrap() = value;
                }
            }
            5 => {
                let at = next() % (copy.len() + 1);
                assert_eq!(js(&slots.split_off(at)), copy.split_off(at));
            }
            6 => {
                let at = next() % (copy.len() + 1);
                slots.truncate(at);
                copy.truncate(at);
            }
            _ if depth == 0 => (),
            _ => {
                let input = copy.clone();
                slots.branch();
                arm(slots, copy, next, depth - 1);
                slots.switch().unwrap();
                let yes = std::mem::replace(copy, input);
                assert_eq!(js(slots), *copy);
                arm(slots, copy, next, depth - 1);
                slots.truncate(yes.len());
                copy.truncate(yes.len());
                while copy.len() < yes.len() {
                    slots.push(entry("filled".into(), true));
                    copy.push("filled".into());
                }
                let (start, tail) = slots.join().unwrap();
                assert_eq!([js(&slots[..start]), js(&tail)].concat(), yes);
                for (at, yes) in yes.iter().enumerate().skip(start) {
                    if copy[at] != *yes {
                        copy[at] = format!("{yes}|{}", copy[at]);
                        slots.values[at].js = copy[at].clone();
                    }
                }
            }
        }
        assert_eq!(js(slots), *copy);
    }
}

#[test]
fn branches_that_share_slots_match_branches_that_copy_them() {
    let mut state = 13_u64;
    let mut next = || {
        state = state
            .wrapping_mul(6_364_136_223_846_793_005)
            .wrapping_add(1);
        (state >> 33) as usize
    };
    for _ in 0..4_000 {
        let (mut slots, mut copy) = (Slots::default(), vec![]);
        arm(&mut slots, &mut copy, &mut next, 4);
        assert!(slots.branches.is_empty());
    }
}
