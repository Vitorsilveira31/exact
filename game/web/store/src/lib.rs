//! Store pages export the session's live resume entry beside their game.
#![forbid(unsafe_code)]

#[doc(hidden)]
pub use exact_game_web as web;
pub use exact_game_web::{export_resume as export, resume_live};
