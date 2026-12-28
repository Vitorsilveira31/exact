//! An OpenGL ES 3.1 context with no window, on Mesa's surfaceless platform, and the calls a
//! test makes. The libraries come from the loader's path; `LIBGL_ALWAYS_SOFTWARE=1` selects
//! the software renderer.
use exact_gpu_manifest::gles::{GlesShader, STORAGE_ROW};
use std::ffi::{c_char, c_int, c_uint, c_void, CStr, CString};
use std::ptr::{null, null_mut};

type Ptr = *const c_void;

unsafe extern "C" {
    fn dlopen(name: *const c_char, flags: c_int) -> *mut c_void;
    fn dlsym(library: *mut c_void, name: *const c_char) -> *mut c_void;
    fn dlerror() -> *const c_char;
}

macro_rules! calls {
    ($($name:ident($($arg:ty),*) $(-> $ret:ty)?;)*) => {
        /// The context's calls. Each `Gl` makes its context current on its own thread.
        #[allow(non_snake_case)]
        pub struct Gl { $($name: unsafe extern "C" fn($($arg),*) $(-> $ret)?,)* }
        impl Gl {
            fn load(find: impl Fn(&CStr) -> Ptr) -> Self {
                Self { $($name: {
                    let name = CString::new(stringify!($name)).unwrap();
                    let found = find(&name);
                    assert!(!found.is_null(), "no {name:?}");
                    // SAFETY: the signature is the one that EGL 1.5 or ES 3.1 gives the name.
                    unsafe { std::mem::transmute::<Ptr, unsafe extern "C" fn($($arg),*) $(-> $ret)?>(found) }
                },)* }
            }
        }
    };
}

calls! {
    eglGetPlatformDisplayEXT(c_uint, Ptr, *const c_int) -> Ptr;
    eglInitialize(Ptr, *mut c_int, *mut c_int) -> c_uint;
    eglChooseConfig(Ptr, *const c_int, *mut Ptr, c_int, *mut c_int) -> c_uint;
    eglCreateContext(Ptr, Ptr, Ptr, *const c_int) -> Ptr;
    eglMakeCurrent(Ptr, Ptr, Ptr, Ptr) -> c_uint;
    glGetError() -> c_uint;
    glCreateShader(c_uint) -> c_uint;
    glShaderSource(c_uint, c_int, *const *const c_char, *const c_int);
    glCompileShader(c_uint);
    glGetShaderiv(c_uint, c_uint, *mut c_int);
    glGetShaderInfoLog(c_uint, c_int, *mut c_int, *mut c_char);
    glCreateProgram() -> c_uint;
    glAttachShader(c_uint, c_uint);
    glTransformFeedbackVaryings(c_uint, c_int, *const *const c_char, c_uint);
    glLinkProgram(c_uint);
    glGetProgramiv(c_uint, c_uint, *mut c_int);
    glGetProgramInfoLog(c_uint, c_int, *mut c_int, *mut c_char);
    glUseProgram(c_uint);
    glGetUniformLocation(c_uint, *const c_char) -> c_int;
    glUniform1ui(c_int, c_uint);
    glGenBuffers(c_int, *mut c_uint);
    glBindBuffer(c_uint, c_uint);
    glBindBufferBase(c_uint, c_uint, c_uint);
    glBufferData(c_uint, isize, Ptr, c_uint);
    glMapBufferRange(c_uint, isize, isize, c_uint) -> Ptr;
    glGenTextures(c_int, *mut c_uint);
    glActiveTexture(c_uint);
    glBindTexture(c_uint, c_uint);
    glTexStorage2D(c_uint, c_int, c_uint, c_int, c_int);
    glTexSubImage2D(c_uint, c_int, c_int, c_int, c_int, c_int, c_uint, c_uint, Ptr);
    glTexParameteri(c_uint, c_uint, c_int);
    glEnableVertexAttribArray(c_uint);
    glVertexAttribPointer(c_uint, c_int, c_uint, u8, c_int, Ptr);
    glVertexAttribIPointer(c_uint, c_int, c_uint, c_int, Ptr);
    glGenFramebuffers(c_int, *mut c_uint);
    glBindFramebuffer(c_uint, c_uint);
    glFramebufferParameteri(c_uint, c_uint, c_int);
    glEnable(c_uint);
    glBeginTransformFeedback(c_uint);
    glEndTransformFeedback();
    glDrawArrays(c_uint, c_int, c_int);
}

const ARRAY: c_uint = 0x8892;
const UNIFORM: c_uint = 0x8A11;
const FEEDBACK: c_uint = 0x8C8E;
const TEXTURE_2D: c_uint = 0x0DE1;
const FLOAT: c_uint = 0x1406;
const UNSIGNED_BYTE: c_uint = 0x1401;
const UNSIGNED_INT: c_uint = 0x1405;

impl Gl {
    pub fn open() -> Self {
        // SAFETY: each call takes live, terminated strings and attribute lists.
        unsafe {
            let egl = dlopen(c"libEGL.so.1".as_ptr(), 2);
            assert!(!egl.is_null(), "{:?}", CStr::from_ptr(dlerror()));
            let find = dlsym(egl, c"eglGetProcAddress".as_ptr());
            type Find = unsafe extern "C" fn(*const c_char) -> Ptr;
            let find = std::mem::transmute::<*mut c_void, Find>(find);
            let gl = Self::load(|name| find(name.as_ptr()));
            // EGL_PLATFORM_SURFACELESS_MESA
            let display = (gl.eglGetPlatformDisplayEXT)(0x31DD, null(), null());
            assert_eq!((gl.eglInitialize)(display, null_mut(), null_mut()), 1);
            let (mut config, mut found) = (null(), 0);
            let es3 = [0x3040, 0x40, 0x3033, 1, 0x3038];
            (gl.eglChooseConfig)(display, es3.as_ptr(), &mut config, 1, &mut found);
            assert_eq!(found, 1, "no ES 3 configuration");
            let version = [0x3098, 3, 0x30FB, 1, 0x3038];
            let context = (gl.eglCreateContext)(display, config, null(), version.as_ptr());
            let current = (gl.eglMakeCurrent)(display, null(), null(), context);
            assert_eq!(current, 1, "no OpenGL ES 3.1 context");
            gl
        }
    }

    fn check(&self) {
        // SAFETY: the context is current.
        assert_eq!(unsafe { (self.glGetError)() }, 0);
    }

    /// Links a program, which keeps the output `captured` of its vertex stage.
    pub fn link(
        &self,
        vertex: &GlesShader,
        fragment: Option<&GlesShader>,
        captured: Option<&str>,
    ) -> c_uint {
        let none = "#version 310 es\nprecision highp float;\nvoid main() {}\n";
        let fragment = fragment.map_or(none, |f| &f.glsl);
        // SAFETY: every string outlives the call that reads it.
        unsafe {
            let program = (self.glCreateProgram)();
            let mut log = [0; 1024];
            for (stage, text) in [(0x8B31, &*vertex.glsl), (0x8B30, fragment)] {
                let shader = (self.glCreateShader)(stage);
                let (text, length) = (text.as_ptr().cast(), text.len() as c_int);
                (self.glShaderSource)(shader, 1, &text, &length);
                (self.glCompileShader)(shader);
                let mut compiled = 0;
                (self.glGetShaderiv)(shader, 0x8B81, &mut compiled);
                (self.glGetShaderInfoLog)(shader, 1024, null_mut(), log.as_mut_ptr());
                assert_eq!(compiled, 1, "{:?}", CStr::from_ptr(log.as_ptr()));
                (self.glAttachShader)(program, shader);
            }
            if let Some(name) = captured {
                let name = CString::new(name).unwrap();
                (self.glTransformFeedbackVaryings)(program, 1, &name.as_ptr(), 0x8C8C);
            }
            (self.glLinkProgram)(program);
            let mut linked = 0;
            (self.glGetProgramiv)(program, 0x8B82, &mut linked);
            (self.glGetProgramInfoLog)(program, 1024, null_mut(), log.as_mut_ptr());
            assert_eq!(linked, 1, "{:?}", CStr::from_ptr(log.as_ptr()));
            self.check();
            program
        }
    }

    fn buffer(&self, target: c_uint, bytes: &[u8]) -> c_uint {
        let mut name = 0;
        // SAFETY: the driver copies `bytes` before the call returns.
        unsafe {
            (self.glGenBuffers)(1, &mut name);
            (self.glBindBuffer)(target, name);
            (self.glBufferData)(target, bytes.len() as isize, bytes.as_ptr().cast(), 0x88E4);
        }
        name
    }

    pub fn uniform_block(&self, unit: u32, bytes: &[u8]) {
        let name = self.buffer(UNIFORM, bytes);
        // SAFETY: the buffer is live.
        unsafe { (self.glBindBufferBase)(UNIFORM, unit, name) };
    }

    /// A storage buffer as the texture that the baked shaders read.
    pub fn storage(&self, unit: u32, bytes: &[u8]) {
        let rows = bytes.len().div_ceil(STORAGE_ROW as usize * 16);
        let mut texels = bytes.to_vec();
        texels.resize(rows * STORAGE_ROW as usize * 16, 0);
        let (width, rows) = (STORAGE_ROW as c_int, rows as c_int);
        let mut name = 0;
        // SAFETY: `texels` holds `rows` whole rows of `RGBA32UI`, which the driver copies.
        unsafe {
            (self.glGenTextures)(1, &mut name);
            (self.glActiveTexture)(0x84C0 + unit);
            (self.glBindTexture)(TEXTURE_2D, name);
            (self.glTexStorage2D)(TEXTURE_2D, 1, 0x8D70, width, rows);
            let texels = texels.as_ptr().cast();
            (self.glTexSubImage2D)(
                TEXTURE_2D,
                0,
                0,
                0,
                width,
                rows,
                0x8D99,
                UNSIGNED_INT,
                texels,
            );
            for filter in [0x2800, 0x2801] {
                (self.glTexParameteri)(TEXTURE_2D, filter, 0x2600);
            }
        }
        self.check();
    }

    /// The buffer that the attributes named after it read.
    pub fn vertices(&self, bytes: &[u8]) {
        self.buffer(ARRAY, bytes);
    }

    /// An attribute of `parts` floats, or of whole numbers, or of four normalized bytes.
    pub fn attribute(&self, at: u32, parts: i32, whole: bool, stride: u64, offset: u64) {
        let (stride, offset) = (stride as c_int, offset as usize as Ptr);
        // SAFETY: the bound buffer holds every vertex that `capture` draws.
        unsafe {
            (self.glEnableVertexAttribArray)(at);
            match (whole, parts) {
                (true, _) => (self.glVertexAttribIPointer)(at, parts, UNSIGNED_INT, stride, offset),
                (_, 0) => (self.glVertexAttribPointer)(at, 4, UNSIGNED_BYTE, 1, stride, offset),
                _ => (self.glVertexAttribPointer)(at, parts, FLOAT, 0, stride, offset),
            }
        }
    }

    /// Runs the vertex stage once for each vertex and gives the output that `link` kept.
    pub fn capture(&self, program: c_uint, instance: u32, first: u32, count: u32) -> Vec<[f32; 3]> {
        let bytes = count as usize * 12;
        // SAFETY: the feedback buffer has room for `count` outputs, and the map covers it.
        unsafe {
            (self.glUseProgram)(program);
            let at = (self.glGetUniformLocation)(program, c"naga_vs_first_instance".as_ptr());
            (self.glUniform1ui)(at, instance);
            let kept = self.buffer(FEEDBACK, &vec![0; bytes]);
            (self.glBindBufferBase)(FEEDBACK, 0, kept);
            // A draw needs a framebuffer even when the rasterizer is off. This one is empty.
            let mut target = 0;
            (self.glGenFramebuffers)(1, &mut target);
            (self.glBindFramebuffer)(0x8D40, target);
            for side in [0x9310, 0x9311] {
                (self.glFramebufferParameteri)(0x8D40, side, 1);
            }
            (self.glEnable)(0x8C89);
            (self.glBeginTransformFeedback)(0);
            (self.glDrawArrays)(0, first as c_int, count as c_int);
            (self.glEndTransformFeedback)();
            self.check();
            let mapped = (self.glMapBufferRange)(FEEDBACK, 0, bytes as isize, 1);
            assert!(!mapped.is_null(), "the captured vertices do not map");
            std::slice::from_raw_parts(mapped.cast::<[f32; 3]>(), count as usize).to_vec()
        }
    }
}
