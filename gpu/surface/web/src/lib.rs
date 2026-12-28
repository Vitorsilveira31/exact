//! Runs an app's `Surface` in a browser (LLP 1009 D17). `worker.mjs` makes every call, on the one
//! thread of its worker, and gives the frames to `gpu/ring`.
#![cfg(target_arch = "wasm32")]

mod exports;
mod glyphs;
mod session;

pub use session::{Row, Session, row};

/// Makes the module of an app's surfaces, in the order of their names.
#[macro_export]
macro_rules! surface_table {
    ($($name:literal => $surface:path,)+) => {
        /// Allocates the session of the surface at the place `row`. [`open`]($crate) starts it.
        #[unsafe(no_mangle)]
        pub extern "C" fn session_new(_generation: u32, row: u64) -> *mut $crate::Session {
            const ROWS: &[$crate::Row] = &[$($crate::row::<$surface>($name)),+];
            $crate::Session::new(ROWS[row as usize])
        }
    };
}

/// What `worker.mjs` supplies.
mod host {
    #[link(wasm_import_module = "exact_surface")]
    // SAFETY: `worker.mjs` defines each of these. It reads and writes only the ranges it is given,
    // before it returns.
    unsafe extern "C" {
        /// After the call that runs now, passes on what the surface told, and asks for a frame if one is
        /// due.
        pub safe fn wake();
        pub fn panicked(text: *const u8, length: usize);
        /// Writes the advance, the ascent and the descent to `out`.
        pub fn metrics(
            family: *const u8,
            length: usize,
            weight: u32,
            italic: u32,
            size: f32,
            out: *mut [f32; 3],
        );
        /// Draws a cluster and answers the length of its pixels, which [`pixels`] then copies.
        /// Writes the width, the height, the left, the top and whether it has colours to `out`.
        pub fn rasterize(
            cluster: *const u8,
            cluster_length: usize,
            family: *const u8,
            length: usize,
            weight: u32,
            italic: u32,
            size: f32,
            out: *mut [i32; 5],
        ) -> usize;
        pub fn pixels(out: *mut u8);
    }
}
