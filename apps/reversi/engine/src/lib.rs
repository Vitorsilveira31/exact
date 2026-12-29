//! The rules of Reversi, and a search for the best move.
//!
//! Square 0 is the top left corner, square 7 the top right and square 63 the bottom right. A
//! set of squares is a `u64` with one bit for each.

mod search;

pub use search::{Engine, Found};

const LEFT: u64 = 0x0101_0101_0101_0101;
const RIGHT: u64 = LEFT << 7;

/// The discs of the player to move, and those of the other player.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Board {
    pub own: u64,
    pub other: u64,
}

/// The next square of each member in one of the eight directions, without wrapping at an edge.
fn step(squares: u64, direction: usize) -> u64 {
    match direction {
        0 => squares >> 8,
        1 => squares << 8,
        2 => (squares & !LEFT) >> 1,
        3 => (squares & !RIGHT) << 1,
        4 => (squares & !LEFT) >> 9,
        5 => (squares & !RIGHT) >> 7,
        6 => (squares & !LEFT) << 7,
        _ => (squares & !RIGHT) << 9,
    }
}

impl Board {
    /// The position at the start, where dark moves first.
    pub const START: Board = Board {
        own: 1 << 28 | 1 << 35,
        other: 1 << 27 | 1 << 36,
    };

    pub fn empty(self) -> u64 {
        !(self.own | self.other)
    }

    /// The squares where the player to move can place a disc.
    pub fn moves(self) -> u64 {
        let mut moves = 0;
        for direction in 0..8 {
            let mut run = step(self.own, direction) & self.other;
            for _ in 0..5 {
                run |= step(run, direction) & self.other;
            }
            moves |= step(run, direction);
        }
        moves & self.empty()
    }

    /// The discs that a disc on `square` turns over.
    fn turned(self, square: u32) -> u64 {
        let mut turned = 0;
        for direction in 0..8 {
            let mut run = step(1 << square, direction) & self.other;
            for _ in 0..5 {
                run |= step(run, direction) & self.other;
            }
            if step(run, direction) & self.own != 0 {
                turned |= run;
            }
        }
        turned
    }

    /// The position for the other player after a move to `square`, one of `moves()`.
    pub fn play(self, square: u32) -> Board {
        let turned = self.turned(square);
        Board {
            own: self.other & !turned,
            other: self.own | turned | 1 << square,
        }
    }

    /// The same discs with the other player to move.
    pub fn pass(self) -> Board {
        Board {
            own: self.other,
            other: self.own,
        }
    }
}

/// The members of a set of squares, in ascending order.
pub fn squares(mut set: u64) -> impl Iterator<Item = u32> {
    std::iter::from_fn(move || {
        let square = set.trailing_zeros();
        set &= set.wrapping_sub(1);
        (square < 64).then_some(square)
    })
}
