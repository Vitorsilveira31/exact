//! The byte arrays of a local call that cross beside its text (LLP 1172.008.003 D3).
//!
//! A plan value holds bytes as base64 text, which takes a script's memory several times. A
//! host that takes arrays gives the script a place instead: `@` and the array's index, which
//! is not base64. The arguments and the reply then cross as `0xfe`, the number of arrays, each
//! array after its length, and the plan value. Every number is a little-endian `u32`. No plan
//! value starts with `0xfe`.

const MARK: u8 = 0xfe;

#[derive(Default)]
pub struct Arrays {
    /// The arrays of the request that the script is making, from its `@open` to the request.
    given: Option<Vec<Vec<u8>>>,
    /// The arrays of the last reply that the script has not taken.
    received: Vec<Option<Vec<u8>>>,
}

impl Arrays {
    pub(crate) fn open(&mut self) {
        self.given = Some(Vec::new());
    }

    pub(crate) fn given_bytes(&self) -> usize {
        self.given.iter().flatten().map(Vec::len).sum()
    }

    /// Keeps `bytes` for the open request and returns their place.
    pub(crate) fn give(&mut self, bytes: &[u8]) -> Result<String, String> {
        let given = self.given.as_mut().ok_or("no request takes arrays")?;
        given.push(bytes.to_vec());
        Ok(format!("@{}", given.len() - 1))
    }

    pub(crate) fn take(&mut self, place: &str) -> Result<Vec<u8>, String> {
        let index = place.strip_prefix('@').and_then(|n| n.parse().ok());
        index
            .and_then(|index: usize| self.received.get_mut(index)?.take())
            .ok_or_else(|| format!("the reply has no array at {place}"))
    }

    pub(super) fn close(&mut self) -> Option<Vec<Vec<u8>>> {
        self.given.take()
    }

    pub(super) fn send(given: Option<Vec<Vec<u8>>>, value: Vec<u8>) -> Vec<u8> {
        let Some(given) = given else {
            return value;
        };
        let size = given.iter().map(|bytes| 4 + bytes.len()).sum::<usize>();
        let mut frame = Vec::with_capacity(5 + size + value.len());
        frame.push(MARK);
        frame.extend((given.len() as u32).to_le_bytes());
        for bytes in given {
            frame.extend((bytes.len() as u32).to_le_bytes());
            frame.extend(bytes);
        }
        frame.extend(value);
        frame
    }

    /// Keeps the arrays of a reply and returns its plan value.
    pub(super) fn receive<'a>(&mut self, reply: &'a [u8]) -> Result<&'a [u8], String> {
        self.received.clear();
        let Some(rest) = reply.strip_prefix(&[MARK]) else {
            return Ok(reply);
        };
        self.read(rest)
            .ok_or_else(|| "a reply ends inside an array".into())
    }

    fn read<'a>(&mut self, reply: &'a [u8]) -> Option<&'a [u8]> {
        let number = |bytes: &'a [u8]| {
            let (number, rest) = bytes.split_first_chunk()?;
            Some((u32::from_le_bytes(*number) as usize, rest))
        };
        let (count, mut rest) = number(reply)?;
        for _ in 0..count {
            let (length, after) = number(rest)?;
            let (bytes, after) = after.split_at_checked(length)?;
            self.received.push(Some(bytes.to_vec()));
            rest = after;
        }
        Some(rest)
    }
}
