use reversi_engine::{Board, Engine, Found, squares};

/// The number of games of `depth` moves, where a pass counts as a move.
fn games(board: Board, depth: u32) -> u64 {
    if depth == 0 {
        return 1;
    }
    if board.moves() == 0 {
        let pass = board.pass();
        return if pass.moves() == 0 {
            1
        } else {
            games(pass, depth - 1)
        };
    }
    squares(board.moves())
        .map(|square| games(board.play(square), depth - 1))
        .sum()
}

#[test]
fn the_rules_give_the_published_numbers_of_games() {
    let counts: Vec<_> = (1..=8).map(|depth| games(Board::START, depth)).collect();
    assert_eq!(counts, [4, 12, 56, 244, 1396, 8200, 55092, 390216]);
}

fn best(engine: &mut Engine, board: Board, depth: u32) -> Option<Found> {
    engine.best(board, depth, u64::MAX, &|| false)
}

/// A position with `empty` free squares, from a game whose moves only `seed` decides.
fn late(mut seed: u32, empty: u32) -> Option<Board> {
    let mut board = Board::START;
    while board.empty().count_ones() > empty {
        if board.moves() == 0 {
            board = board.pass();
        }
        let count = board.moves().count_ones();
        if count == 0 {
            return None;
        }
        seed = seed.wrapping_mul(1_103_515_245).wrapping_add(12_345);
        board = board.play(squares(board.moves()).nth((seed >> 16) as usize % count as usize)?);
    }
    (board.moves() != 0).then_some(board)
}

/// The final difference in discs, from every possible game.
fn solved(board: Board) -> i32 {
    if board.moves() == 0 {
        let pass = board.pass();
        return if pass.moves() == 0 {
            board.own.count_ones() as i32 - board.other.count_ones() as i32
        } else {
            -solved(pass)
        };
    }
    squares(board.moves())
        .map(|square| -solved(board.play(square)))
        .max()
        .unwrap()
}

#[test]
fn the_end_of_a_game_is_played_perfectly() {
    // One engine for all, because what it remembers of one position must not mislead another.
    let mut engine = Engine::default();
    let boards: Vec<_> = (0..60).filter_map(|seed| late(seed, 7)).collect();
    assert!(boards.len() > 30);
    for board in boards {
        let found = best(&mut engine, board, 64).unwrap();
        assert_eq!(found.result, Some(solved(board)), "{board:?}");
        assert_eq!(
            -solved(board.play(found.square)),
            solved(board),
            "{board:?}"
        );
    }
}

#[test]
fn a_deeper_search_wins() {
    // From each start, the two depths play both sides.
    let mut won = 0;
    let starts: Vec<_> = (0..6).filter_map(|seed| late(seed, 54)).collect();
    for &start in &starts {
        for deep_first in [true, false] {
            let mut engines = [Engine::default(), Engine::default()];
            let (mut board, mut deep) = (start, deep_first);
            while board.moves() | board.pass().moves() != 0 {
                board = match best(&mut engines[deep as usize], board, if deep { 5 } else { 1 }) {
                    Some(found) => board.play(found.square),
                    None => board.pass(),
                };
                deep = !deep;
            }
            let (own, other) = (board.own.count_ones(), board.other.count_ones());
            won += (if deep { own > other } else { other > own }) as usize;
        }
    }
    assert!(
        won * 4 > starts.len() * 2 * 3,
        "{won} of {}",
        starts.len() * 2
    );
}

#[test]
fn a_search_stops_at_its_limit_and_when_cancelled() {
    let found = Engine::default()
        .best(Board::START, 60, 50_000, &|| false)
        .unwrap();
    assert!(found.positions <= 50_000 && found.depth >= 4, "{found:?}");
    assert_eq!(
        Engine::default().best(Board::START, 60, u64::MAX, &|| true),
        None
    );
}

#[test]
fn what_the_engine_remembers_helps_its_next_move() {
    let (mut kept, mut board) = (Engine::default(), Board::START);
    let (mut with, mut without) = (0, 0);
    for _ in 0..10 {
        let found = best(&mut kept, board, 6).unwrap();
        with += found.positions;
        without += best(&mut Engine::default(), board, 6).unwrap().positions;
        board = board.play(found.square);
    }
    assert!(with * 4 < without * 3, "{with} of {without}");
}
