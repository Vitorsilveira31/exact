use exact_core::{CoreFault, Turn};

/// Mount the one text the hostless fixtures start from.
pub fn greeting(turn: &mut Turn<'_>) -> Result<(), CoreFault> {
    turn.create_text(core::hint::black_box("Hello world"))
        .map(drop)
}
