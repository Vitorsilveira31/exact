//! Random edits of a table against an ordered map.
use super::*;
use crate::sides::diff_rows;
use crate::Text;
use alloc::collections::BTreeMap;

type Map = BTreeMap<u64, (Text, String)>;

struct Random(u64);

impl Random {
    fn below(&mut self, end: u64) -> u64 {
        self.0 = self.0.wrapping_mul(6_364_136_223_846_793_005).wrapping_add(1_442_695_040_888_963);
        (self.0 >> 33) % end
    }
}

const KEYS: u64 = 700;

/// Nodes that leave: one run, runs with holes, or scattered ones.
fn departures(random: &mut Random) -> GoneSet {
    let first = random.below(KEYS) as u32;
    let end = first + 1 + random.below(300) as u32;
    let every = 1 + random.below(3) as u32 * random.below(9) as u32;
    GoneSet::from_sorted((first..end).filter(|id| id % every == 0).collect())
}

/// Every block holds 1 to 64 ascending rows, and the directory agrees with them.
fn check(rows: &Rows<Text>, expected: &Map) {
    assert!(rows.iter().eq(expected.iter()));
    assert_eq!(rows.len(), expected.len());
    let mut before = None;
    for index in 0..rows.blocks() {
        let block = rows.block(index);
        assert!((1..=CHUNK_CAP).contains(&block.len()));
        assert!(block.windows(2).all(|pair| pair[0].0 < pair[1].0));
        assert!(before.replace(block[block.len() - 1].0).is_none_or(|last| last < block[0].0));
        assert_eq!(rows.seek(block[block.len() - 1].0), index);
    }
    assert_eq!(rows.seek(before.map_or(0, |last| last + 1)), rows.blocks());
}

/// A batch of rows with their strings in one arena, as a revision carries them.
fn batch(random: &mut Random, keys: impl Iterator<Item = u32>) -> (Vec<Text>, Vec<u8>) {
    let (mut rows, mut utf8) = (Vec::new(), Vec::new());
    for node in keys {
        let text = "text ".repeat(random.below(4) as usize);
        let mut row = Text { node, ..Text::default() };
        row.set_text((utf8.len() as u32, text.len() as u32));
        utf8.extend_from_slice(text.as_bytes());
        rows.push(row);
    }
    (rows, utf8)
}

#[test]
fn random_edits_match_an_ordered_map() {
    for seed in 0..60 {
        let mut random = Random(seed);
        let (mut rows, mut expected) = (Rows::<Text>::new(), Map::new());
        for _ in 0..40 {
            let (old, shared) = (rows.clone(), expected.clone());
            match random.below(5) {
                0 | 1 => {
                    let gone = departures(&mut random);
                    rows.remove_runs(&gone);
                    expected.retain(|key, _| !gone.contains(*key as u32));
                }
                // Rows arrive in ascending order, some of them in the place of held rows.
                2 | 3 => {
                    let first = random.below(KEYS) as u32;
                    let step = 1 + random.below(4) as u32;
                    let count = 1 + random.below(200) as u32;
                    let mut keys: Vec<u32> = (0..count).map(|at| first + at * step).collect();
                    if random.below(4) == 0 {
                        keys.reverse();
                    }
                    let (incoming, utf8) = batch(&mut random, keys.into_iter());
                    let texts = Texts { utf8: &utf8, validated: None };
                    texts.put(&mut rows, &incoming);
                    expected.extend(incoming.iter().map(|row| texts.pair(row)));
                }
                _ => {
                    for _ in 0..random.below(100) {
                        let key = random.below(KEYS);
                        if random.below(3) == 0 {
                            assert_eq!(rows.remove(&key), expected.remove(&key));
                        } else {
                            let value =
                                (Text { node: key as u32, ..Text::default() }, "one".into());
                            assert_eq!(
                                rows.insert(key, value.clone()),
                                expected.insert(key, value)
                            );
                        }
                    }
                }
            }
            check(&rows, &expected);
            assert!(old.iter().eq(shared.iter()), "an edit reached an earlier clone");
            // The rows of a node that left are sent again, and need no removal.
            let gone = departures(&mut random);
            let left = |key: &u64| gone.contains(*key as u32);
            let mut change = Revision::default();
            diff_rows(&mut change, &old, &rows, gone.runs()).unwrap();
            let texts = Texts { utf8: &change.utf8, validated: None };
            let sent = change.texts.iter().map(|row| texts.pair(row));
            assert!(sent.eq(expected
                .iter()
                .filter(|(key, row)| left(key) || shared.get(key) != Some(row))
                .map(|(key, row)| (*key, row.clone()))));
            let removed = change.removals.iter().map(|removal| removal.key);
            let missing = |key: &u64| !expected.contains_key(key) && !left(key);
            assert!(removed.eq(shared.keys().copied().filter(missing)));
        }
        rows.retain(|key, _| key % 3 == 0);
        expected.retain(|key, _| key % 3 == 0);
        check(&rows, &expected);
    }
}

/// Rows with ascending keys, which fill every block but the last.
fn numbered(count: u32) -> Rows<Text> {
    let mut rows = Rows::new();
    for node in 0..count {
        rows.insert(node.into(), (Text { node, ..Text::default() }, node.to_string()));
    }
    assert_eq!(rows.blocks(), (count as usize).div_ceil(CHUNK_CAP));
    rows
}

#[test]
fn a_joined_block_keeps_the_rows_of_an_earlier_clone() {
    let mut rows = numbered(200);
    let before = rows.clone();
    rows.remove_runs(&GoneSet::from_sorted((10..190).collect()));
    assert_eq!((rows.blocks(), rows.len(), before.len()), (1, 20, 200));
    assert!(before.iter().all(|(key, (_, text))| *text == key.to_string()));
}

#[test]
fn a_departure_leaves_the_other_blocks_shared() {
    const ROWS: u32 = 20 * CHUNK_CAP as u32;
    let mut rows = numbered(ROWS);
    // Any two neighbours would now fit into one block.
    for key in (1..ROWS).step_by(2) {
        rows.remove(&key.into());
    }
    let before = rows.clone();
    let mut shared_after = |gone: Vec<u32>| {
        rows.remove_runs(&GoneSet::from_sorted(gone));
        let held: Vec<_> = (0..rows.blocks()).map(|block| rows.span(block).address).collect();
        (0..20).filter(|&block| held.contains(&before.span(block).address)).count()
    };
    assert_eq!(shared_after(vec![301]), 20, "one node without a row");
    assert_eq!(shared_after(vec![301, 303, 1001]), 20, "nodes without rows");
    // The first and the last block change, and each joins its neighbour.
    assert_eq!(shared_after(vec![0, ROWS - 2]), 16);
}
