//! The hashes of many short messages of one length, side by side in vector registers.
//! Each lane does the rounds of [`Hasher`] on a message of its own, so the sum is the
//! one the hasher gives. Compilers do not make this of the scalar rounds.
//!
//! Only AVX2 has it. Its registers hold four lanes; NEON's hold two, and on Apple's
//! processors the scalar rounds take less time than two, three, four or six of
//! those together.

use exact_game_data::Hasher;

/// The wrapping sum of the hashes of `words.len()` messages, as [`Hasher::sum`].
#[inline]
pub(crate) fn sum(words: &[u64], bytes: &[u8]) -> u64 {
    #[cfg(target_arch = "x86_64")]
    if std::arch::is_x86_feature_detected!("avx2") {
        // SAFETY: this processor has AVX2.
        return unsafe { avx2::sum(words, bytes) };
    }
    Hasher::sum(words, bytes)
}

#[cfg(target_arch = "x86_64")]
mod avx2 {
    use super::Hasher;
    use std::arch::x86_64::*;

    /// The lanes of a register.
    const LANES: usize = 4;
    /// Registers hashed together, so that one's instructions fill another's latency.
    const TOGETHER: usize = 2;
    type State = [[Four; 4]; TOGETHER];

    #[target_feature(enable = "avx2")]
    pub fn sum(words: &[u64], bytes: &[u8]) -> u64 {
        // SAFETY: this function has AVX2.
        unsafe { groups(words, bytes) }
    }

    /// SipHash-1-3 of `LANES * TOGETHER` messages at a time, and of the last few alone.
    ///
    /// # Safety
    /// The processor has AVX2.
    #[inline(always)]
    unsafe fn groups(words: &[u64], bytes: &[u8]) -> u64 {
        #[inline(always)]
        unsafe fn round(state: &mut State) {
            for v in state {
                let [mut a, mut b, mut c, mut d] = *v;
                a = a.add(b);
                b = b.turn::<13, 51>().xor(a);
                a = a.swap();
                c = c.add(d);
                d = d.turn::<16, 48>().xor(c);
                a = a.add(d);
                d = d.turn::<21, 43>().xor(a);
                c = c.add(b);
                b = b.turn::<17, 47>().xor(c);
                c = c.swap();
                *v = [a, b, c, d];
            }
        }
        #[inline(always)]
        unsafe fn take(state: &mut State, word: impl Fn(usize) -> u64) {
            let mut words = [Four::load(|_| 0); TOGETHER];
            for (g, (v, w)) in state.iter_mut().zip(&mut words).enumerate() {
                *w = Four::load(|i| word(g * LANES + i));
                v[3] = v[3].xor(*w);
            }
            round(state);
            for (v, w) in state.iter_mut().zip(words) {
                v[0] = v[0].xor(w);
            }
        }
        let size = bytes.len() / words.len().max(1);
        debug_assert_eq!(size * words.len(), bytes.len(), "the parts are equal");
        let (lanes, whole) = (LANES * TOGETHER, size / 8 * 8);
        let groups = words.len() / lanes;
        let start = Hasher::new().state().map(|word| Four::load(|_| word));
        let mut sum = 0u64;
        for group in 0..groups {
            let words = &words[group * lanes..][..lanes];
            let bytes = &bytes[group * lanes * size..][..lanes * size];
            let mut state = [start; TOGETHER];
            take(&mut state, |i| words[i]);
            for at in (0..whole).step_by(8) {
                let word = |i: usize| bytes[i * size + at..].first_chunk().expect("a word");
                take(&mut state, |i| u64::from_le_bytes(*word(i)));
            }
            let len = (8 + size as u64) << 56;
            take(&mut state, |i| {
                let tail = &bytes[i * size + whole..][..size - whole];
                let part = match tail.as_array::<4>() {
                    Some(four) => u64::from(u32::from_le_bytes(*four)),
                    None => tail
                        .iter()
                        .rev()
                        .fold(0, |word, b| word << 8 | u64::from(*b)),
                };
                len | part
            });
            let end = Four::load(|_| 0xff);
            for v in &mut state {
                v[2] = v[2].xor(end);
            }
            for _ in 0..3 {
                round(&mut state);
            }
            for [a, b, c, d] in state {
                sum = sum.wrapping_add(a.xor(b).xor(c).xor(d).sum());
            }
        }
        let done = groups * lanes;
        sum.wrapping_add(Hasher::sum(&words[done..], &bytes[done * size..]))
    }

    /// A register of 64-bit lanes.
    #[derive(Clone, Copy)]
    struct Four(__m256i);

    // SAFETY (each): the caller has AVX2.
    impl Four {
        #[inline(always)]
        unsafe fn load(word: impl Fn(usize) -> u64) -> Self {
            let [a, b, c, d] = std::array::from_fn(|i| word(i) as i64);
            Four(_mm256_set_epi64x(d, c, b, a))
        }
        #[inline(always)]
        unsafe fn add(self, o: Self) -> Self {
            Four(_mm256_add_epi64(self.0, o.0))
        }
        #[inline(always)]
        unsafe fn xor(self, o: Self) -> Self {
            Four(_mm256_xor_si256(self.0, o.0))
        }
        /// Rotates left by `L`, where `R` is 64 less it.
        #[inline(always)]
        unsafe fn turn<const L: i32, const R: i32>(self) -> Self {
            let (left, right) = (
                _mm256_slli_epi64::<L>(self.0),
                _mm256_srli_epi64::<R>(self.0),
            );
            Four(_mm256_or_si256(left, right))
        }
        #[inline(always)]
        unsafe fn swap(self) -> Self {
            Four(_mm256_shuffle_epi32::<0b10_11_00_01>(self.0))
        }
        #[inline(always)]
        unsafe fn sum(self) -> u64 {
            let high = _mm256_extracti128_si256::<1>(self.0);
            let two = _mm_add_epi64(_mm256_castsi256_si128(self.0), high);
            let one = _mm_add_epi64(two, _mm_unpackhi_epi64(two, two));
            _mm_cvtsi128_si64(one) as u64
        }
    }
}

#[cfg(test)]
mod tests;
