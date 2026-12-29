use super::api::{Context, Game, Level, Operations, PlaceArgs, ReplyArgs, Turn};
use reversi_engine::{Board, Engine};

/// The engine stays between calls, with the positions that it remembers.
#[derive(Default)]
pub struct Provider {
    engine: Engine,
}

impl Operations for Provider {
    fn place(&mut self, _: &Context, args: PlaceArgs) -> Result<Game, String> {
        let board = read(&args.board)?;
        let square = args.square as u32;
        if square > 63 || board.moves() >> square & 1 == 0 {
            return Err("this square is not open".into());
        }
        Ok(game(board.play(square).pass(), square, false))
    }

    fn reply(&mut self, context: &Context, args: ReplyArgs) -> Result<Game, String> {
        let board = read(&args.board)?;
        // A number of positions gives the same game on a slow device as on a fast one.
        let (depth, limit) = match args.level {
            Level::Easy => (1, 10_000),
            Level::Medium => (4, 100_000),
            Level::Hard => (60, 1_000_000),
        };
        let found = self
            .engine
            .best(board.pass(), depth, limit, &|| context.cancelled())
            .ok_or("the engine has no move")?;
        Ok(Game {
            depth: found.depth.into(),
            positions: found.positions as f64,
            ..game(board.pass().play(found.square), found.square, true)
        })
    }
}

/// `x` is a disc of the person and `o` one of the engine. The person is the player to move.
fn read(text: &str) -> Result<Board, String> {
    let set = |disc| {
        let bits = text.bytes().enumerate().filter(|(_, byte)| *byte == disc);
        bits.fold(0, |set, (square, _)| set | 1_u64 << square)
    };
    if text.len() != 64 {
        return Err("a board has 64 squares".into());
    }
    Ok(Board {
        own: set(b'x'),
        other: set(b'o'),
    })
}

/// The game after a move to `last`. A player without a move is passed over.
fn game(board: Board, last: u32, engine_moved: bool) -> Game {
    let (yours, engines) = (board.moves(), board.pass().moves());
    let turn = match (yours != 0, engines != 0) {
        (false, false) => Turn::Over,
        (true, false) => Turn::You,
        (false, true) => Turn::Engine,
        (true, true) if engine_moved => Turn::You,
        (true, true) => Turn::Engine,
    };
    let open = if matches!(turn, Turn::You) { yours } else { 0 };
    let square = |square: u32| match () {
        _ if board.own >> square & 1 != 0 => 'x',
        _ if board.other >> square & 1 != 0 => 'o',
        _ if open >> square & 1 != 0 => '+',
        _ => '.',
    };
    Game {
        board: (0..64).map(square).collect(),
        turn,
        last: last.into(),
        depth: 0.0,
        positions: 0.0,
    }
}
