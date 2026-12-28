//! Stateless native grants travel with the bytecode covered by the app digest (LLP 1209.001 D2).
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct StatelessGrants {
    pub clock: bool,
    pub crypto_random: bool,
}

impl StatelessGrants {
    pub const CLOCK: Self = Self {
        clock: true,
        crypto_random: false,
    };
    pub const CRYPTO_RANDOM: Self = Self {
        clock: false,
        crypto_random: true,
    };
    pub const BOTH: Self = Self {
        clock: true,
        crypto_random: true,
    };

    // Only granted apps carry the versioned section. A reader expecting plain
    // IBC rejects it at the end of the last Ibex section.
    const TAG: &[u8] = b"XG01";

    pub fn append_to(self, bytes: &mut Vec<u8>) {
        let flags = u8::from(self.clock) | (u8::from(self.crypto_random) << 1);
        if flags != 0 {
            bytes.extend_from_slice(Self::TAG);
            bytes.push(flags);
        }
    }

    /// The flags and the grant lines of a trailer: an optional `XG01` flag byte, then an
    /// optional `XF01` section with the `net.fetch` lines, then an optional `XS01` section with
    /// the `secret.keep` lines. Each section holds a little-endian length and the lines. A
    /// carrier refuses a section it does not know instead of dropping it, including a later
    /// `XF` or `XS` version.
    pub fn decode(section: &[u8]) -> Option<Trailer> {
        let (grants, rest) = match section.strip_prefix(Self::TAG) {
            Some([flags, rest @ ..]) => (
                match flags {
                    1 => Self::CLOCK,
                    2 => Self::CRYPTO_RANDOM,
                    3 => Self::BOTH,
                    _ => return None,
                },
                rest,
            ),
            Some([]) => return None,
            None => (Self::default(), section),
        };
        let (fetch, rest) = lines(FETCH_TAG, rest)?;
        let (secrets, rest) = lines(SECRET_TAG, rest)?;
        rest.is_empty().then_some(Trailer {
            grants,
            fetch,
            secrets,
        })
    }
}

/// What a module's trailer grants it.
#[derive(Clone, Debug, Default, PartialEq, Eq)]
pub struct Trailer {
    pub grants: StatelessGrants,
    /// The `net.fetch` lines for `exact:http`.
    pub fetch: Vec<String>,
    /// The `secret.keep` lines for `exact:secrets`.
    pub secrets: Vec<String>,
}

/// The lines of the section `tag` at the start of `bytes` and the bytes after it. A missing
/// section has no lines; an empty or truncated one is refused.
fn lines<'a>(tag: &[u8], bytes: &'a [u8]) -> Option<(Vec<String>, &'a [u8])> {
    let Some(rest) = bytes.strip_prefix(tag) else {
        return Some((Vec::new(), bytes));
    };
    let (len, rest) = rest.split_first_chunk::<4>()?;
    let len = u32::from_le_bytes(*len) as usize;
    if len == 0 || len > rest.len() {
        return None;
    }
    let (text, rest) = rest.split_at(len);
    let text = core::str::from_utf8(text).ok()?;
    Some((text.split('\n').map(String::from).collect(), rest))
}

const FETCH_TAG: &[u8] = b"XF01";

pub(super) const SECRET_TAG: &[u8] = b"XS01";

/// Append the app's `net.fetch` grant lines after any flag section.
pub fn append_fetch_grants(lines: &[String], bytes: &mut Vec<u8>) {
    append_lines(FETCH_TAG, lines, bytes);
}

pub(super) fn append_lines(tag: &[u8], lines: &[String], bytes: &mut Vec<u8>) {
    if lines.is_empty() {
        return;
    }
    let text = lines.join("\n");
    bytes.extend_from_slice(tag);
    bytes.extend_from_slice(&(text.len() as u32).to_le_bytes());
    bytes.extend_from_slice(text.as_bytes());
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn secret_lines_follow_the_fetch_lines() {
        let mut bytes = Vec::new();
        StatelessGrants::CLOCK.append_to(&mut bytes);
        append_fetch_grants(&["net.fetch https://a.test".into()], &mut bytes);
        let start = bytes.len();
        append_lines(SECRET_TAG, &["secret.keep totp.entries".into()], &mut bytes);
        assert_eq!(&bytes[start..], b"XS01\x18\0\0\0secret.keep totp.entries");
        let trailer = StatelessGrants::decode(&bytes).unwrap();
        assert_eq!(trailer.grants, StatelessGrants::CLOCK);
        assert_eq!(trailer.fetch, ["net.fetch https://a.test"]);
        assert_eq!(trailer.secrets, ["secret.keep totp.entries"]);
        let alone = StatelessGrants::decode(&bytes[start..]).unwrap();
        assert!(alone.fetch.is_empty());
        assert_eq!(alone.secrets, trailer.secrets);
        let mut later = bytes[start..].to_vec();
        later[3] = b'2';
        assert_eq!(StatelessGrants::decode(&later), None);
        let mut swapped = bytes[start..].to_vec();
        append_fetch_grants(&["net.fetch https://a.test".into()], &mut swapped);
        assert_eq!(StatelessGrants::decode(&swapped), None);
    }

    /// Lines round-trip after the flags; a carrier must refuse what it cannot read.
    #[test]
    fn fetch_grants_follow_the_flags_and_unknown_versions_are_refused() {
        let lines = vec![
            "net.fetch https://a.test".to_owned(),
            "net.fetch https://b.test".to_owned(),
        ];
        let mut bytes = Vec::new();
        StatelessGrants::CLOCK.append_to(&mut bytes);
        append_fetch_grants(&lines, &mut bytes);
        let trailer = StatelessGrants::decode(&bytes).unwrap();
        assert_eq!(trailer.grants, StatelessGrants::CLOCK);
        assert_eq!(trailer.fetch, lines);
        let mut alone = Vec::new();
        append_fetch_grants(&lines, &mut alone);
        let trailer = StatelessGrants::decode(&alone).unwrap();
        assert_eq!(trailer.grants, StatelessGrants::default());
        assert_eq!(trailer.fetch, lines);
        let mut later = alone.clone();
        later[3] = b'2';
        assert_eq!(StatelessGrants::decode(&later), None);
        assert_eq!(StatelessGrants::decode(&alone[..alone.len() - 1]), None);
    }
}
