//! Gives each revision of the scene to the uniform renderer, whose library is beside this one
//! (LLP 1172.023.007).
use crate::core_engine::CoreEngine;
use crate::jni::{JClass, JLong, JNIEnv};
use crate::tier2_text::new_faces;
use crate::Session;
use exact_scene::{Array, Revision};
use std::ffi::c_void;

type Rows = unsafe extern "C" fn(*const c_void, u32, *mut usize) -> *const c_void;
type Apply =
    unsafe extern "C" fn(*const c_void, *const c_void, *const c_void, Rows, *const u8, usize);

/// A view of that library, and its function that takes a revision.
pub(crate) struct Uniform {
    view: *const c_void,
    apply: Apply,
    /// How many of the engine's faces the view has.
    faces: usize,
}

impl Uniform {
    pub(crate) fn apply(&mut self, revision: &Revision, engine: &CoreEngine) {
        let faces = new_faces(engine, self.faces).map(|names| {
            self.faces = names.len();
            let lines = names.iter().map(|(_, name)| format!("{name}\n"));
            lines.collect::<String>()
        });
        let (names, count) = faces
            .as_ref()
            .map_or((std::ptr::null(), 0), |f| (f.as_ptr(), f.len()));
        let header = (&raw const revision.header).cast();
        let revision = (&raw const *revision).cast();
        // SAFETY: The host closes the view after the session, and `rows` reads the revision.
        unsafe { (self.apply)(self.view, header, revision, rows, names, count) }
    }
}

unsafe extern "C" fn rows(revision: *const c_void, array: u32, count: *mut usize) -> *const c_void {
    // SAFETY: Only `apply` gives this function out, with a revision that lives as long as the call.
    let revision = unsafe { &*revision.cast::<Revision>() };
    let (rows, n) = Array::of(array).map_or((std::ptr::null(), 0), |a| revision.array(a));
    unsafe { *count = n };
    rows.cast()
}

#[no_mangle]
pub unsafe extern "C" fn Java_exact_android_UniformScenes_join(
    _: JNIEnv,
    _: JClass,
    session: JLong,
    view: JLong,
    apply: JLong,
) {
    let Some(session) = (session as *mut Session).as_mut() else {
        return;
    };
    session.tier2_delta.uniform = Some(Uniform {
        view: view as *const c_void,
        // SAFETY: `apply` is the address that the renderer's library gives of such a function.
        apply: unsafe { std::mem::transmute::<*const c_void, Apply>(apply as *const c_void) },
        faces: 0,
    });
}
