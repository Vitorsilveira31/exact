use crate::{Board, squares};

const CORNERS: u64 = 1 | 1 << 7 | 1 << 56 | 1 << 63;
/// For each corner, the three squares that give the other player a way to it.
const BESIDE: [(u64, u64); 4] = [
    (1, 1 << 1 | 1 << 8 | 1 << 9),
    (1 << 7, 1 << 6 | 1 << 14 | 1 << 15),
    (1 << 56, 1 << 48 | 1 << 49 | 1 << 57),
    (1 << 63, 1 << 54 | 1 << 55 | 1 << 62),
];
/// One disc of difference at the end of a game is worth more than any estimate.
const DISC: i32 = 10_000;
const LIMIT: i32 = 100 * DISC;
const TABLE: usize = 1 << 18;

#[derive(Clone, Copy, PartialEq)]
enum Bound {
    Exact,
    AtLeast,
    AtMost,
}

#[derive(Clone, Copy)]
struct Entry {
    board: Board,
    score: i32,
    depth: u8,
    square: u8,
    bound: Bound,
}

/// The best move that a search found.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Found {
    pub square: u32,
    /// The moves that the search looked ahead.
    pub depth: u32,
    /// The positions that the search visited.
    pub positions: u64,
    /// The final difference in discs if both play best, once the search reaches the end.
    pub result: Option<i32>,
}

/// It remembers positions, so the search for one move helps the search for the next.
pub struct Engine {
    table: Vec<Option<Entry>>,
}

impl Default for Engine {
    fn default() -> Self {
        Engine {
            table: vec![None; TABLE],
        }
    }
}

struct Search<'a> {
    table: &'a mut [Option<Entry>],
    positions: u64,
    limit: u64,
    cancelled: &'a dyn Fn() -> bool,
}

/// The search ran out of positions, or was cancelled.
struct Stopped;

impl Engine {
    /// Looks up to `depth` moves ahead, and visits at most about `limit` positions. The answer
    /// depends on these numbers and not on the speed of the computer. `None` means that the
    /// player to move has no move, or that the search was cancelled.
    pub fn best(
        &mut self,
        board: Board,
        depth: u32,
        limit: u64,
        cancelled: &dyn Fn() -> bool,
    ) -> Option<Found> {
        let first = squares(board.moves()).next()?;
        let mut search = Search {
            table: &mut self.table,
            positions: 0,
            limit,
            cancelled,
        };
        let mut found = Found {
            square: first,
            depth: 0,
            positions: 0,
            result: None,
        };
        let last = board.empty().count_ones();
        for depth in 1..=depth.min(last) {
            let Ok((score, square)) = search.root(board, depth) else {
                break;
            };
            found.square = square;
            found.depth = depth;
            found.result = (depth == last).then_some(score / DISC);
        }
        found.positions = search.positions;
        (!cancelled()).then_some(found)
    }
}

impl Search<'_> {
    fn root(&mut self, board: Board, depth: u32) -> Result<(i32, u32), Stopped> {
        let (mut best, mut chosen) = (-LIMIT, 0);
        for square in self.ordered(board) {
            let score = -self.score(board.play(square), depth - 1, -LIMIT, -best)?;
            if score > best {
                (best, chosen) = (score, square);
            }
        }
        self.keep(board, depth, best, chosen, Bound::Exact);
        Ok((best, chosen))
    }

    /// The value for the player to move, exact between `low` and `high` and a bound outside.
    fn score(&mut self, board: Board, depth: u32, low: i32, high: i32) -> Result<i32, Stopped> {
        self.positions += 1;
        if self.positions >= self.limit || self.positions.is_multiple_of(4096) && (self.cancelled)()
        {
            return Err(Stopped);
        }
        if board.moves() == 0 {
            if board.pass().moves() == 0 {
                return Ok(DISC * (board.own.count_ones() as i32 - board.other.count_ones() as i32));
            }
            return Ok(-self.score(board.pass(), depth, -high, -low)?);
        }
        if depth == 0 {
            return Ok(estimate(board));
        }
        if let Some(entry) = self.known(board)
            && entry.depth as u32 >= depth
            && match entry.bound {
                Bound::Exact => true,
                Bound::AtLeast => entry.score >= high,
                Bound::AtMost => entry.score <= low,
            }
        {
            return Ok(entry.score);
        }
        let (mut best, mut chosen) = (-LIMIT, 0);
        for square in self.ordered(board) {
            let score = -self.score(board.play(square), depth - 1, -high, -low.max(best))?;
            if score > best {
                (best, chosen) = (score, square);
            }
            if best >= high {
                break;
            }
        }
        let bound = if best >= high {
            Bound::AtLeast
        } else if best <= low {
            Bound::AtMost
        } else {
            Bound::Exact
        };
        self.keep(board, depth, best, chosen, bound);
        Ok(best)
    }

    /// The moves with the most promising first: an early good one rules out most of the others.
    fn ordered(&self, board: Board) -> impl Iterator<Item = u32> + use<> {
        let known = self.known(board).map(|entry| entry.square as u32);
        let mut moves = [(0, 0); 64];
        let mut count = 0;
        for square in squares(board.moves()) {
            let next = board.play(square);
            let rank = match square {
                _ if known == Some(square) => -LIMIT,
                _ if CORNERS >> square & 1 != 0 => -DISC,
                _ => next.moves().count_ones() as i32,
            };
            moves[count] = (rank, square);
            count += 1;
        }
        moves[..count].sort_unstable();
        moves.into_iter().take(count).map(|(_, square)| square)
    }

    fn known(&self, board: Board) -> Option<Entry> {
        self.table[slot(board)].filter(|entry| entry.board == board)
    }

    fn keep(&mut self, board: Board, depth: u32, score: i32, square: u32, bound: Bound) {
        self.table[slot(board)] = Some(Entry {
            board,
            score,
            depth: depth as u8,
            square: square as u8,
            bound,
        });
    }
}

fn slot(board: Board) -> usize {
    let mixed = (board.own ^ board.other.rotate_left(32)).wrapping_mul(0x9E37_79B9_7F4A_7C15);
    (mixed ^ board.other.wrapping_mul(0xC2B2_AE3D_27D4_EB4F)) as usize >> 7 & (TABLE - 1)
}

/// Corners and a choice of moves decide a game. The number of discs says little before its end.
fn estimate(board: Board) -> i32 {
    let side = |own: u64, moves: u64| {
        let risks: u32 = BESIDE
            .iter()
            .filter(|(corner, _)| board.empty() & corner != 0)
            .map(|(_, beside)| (own & beside).count_ones())
            .sum();
        100 * (own & CORNERS).count_ones() as i32 - 25 * risks as i32
            + 8 * moves.count_ones() as i32
    };
    side(board.own, board.moves()) - side(board.other, board.pass().moves())
}
