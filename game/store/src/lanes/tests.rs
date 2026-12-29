use super::*;

/// Checks `sum` against a hasher for each message, at every size of a part past two
/// words and every count of messages past two groups of lanes. Under Miri, a size on
/// each side of a word's end, and counts that leave a group short, fill it and pass it.
fn sums_agree(sum: impl Fn(&[u64], &[u8]) -> u64) -> Result<(), String> {
    let mut state = 0x9e37_79b9_7f4a_7c15u64;
    let mut next = || {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        state
    };
    let few = |all: &[usize], n: &usize| !cfg!(miri) || all.contains(n);
    for size in (0..=24).filter(|n| few(&[0, 1, 7, 8, 12, 16, 23], n)) {
        for count in (0..=20).filter(|n| few(&[0, 1, 5, 8, 9], n)) {
            let words: Vec<u64> = (0..count).map(|_| next()).collect();
            let bytes: Vec<u8> = (0..count * size).map(|_| next() as u8).collect();
            let each = words.iter().enumerate().map(|(i, word)| {
                let mut hash = Hasher::new();
                hash.u64(*word);
                hash.raw(&bytes[i * size..][..size]);
                hash.finish()
            });
            let want = each.fold(0u64, u64::wrapping_add);
            let got = sum(&words, &bytes);
            if got != want {
                return Err(format!(
                    "{count} messages of {size} bytes: {got:#x}, want {want:#x}"
                ));
            }
        }
    }
    Ok(())
}

#[test]
fn messages_hashed_side_by_side_sum_to_their_own_hashes() {
    sums_agree(sum).unwrap();
}

#[test]
fn seeded_a_dropped_part_of_a_word_is_refused() {
    let whole_words = |words: &[u64], bytes: &[u8]| {
        let size = bytes.len() / words.len().max(1);
        let mut kept = bytes.to_vec();
        for part in kept.chunks_mut(size.max(1)) {
            part[size / 8 * 8..].fill(0);
        }
        sum(words, &kept)
    };
    let why = sums_agree(whole_words).unwrap_err();
    assert!(why.contains("messages of 1 bytes"), "{why}");
}
