//! The widgets' JNI (LLP 1126.003 D9): `dev.exact.widgets.Native`'s methods
//! (the reader's `:widgets` module, `host/android/widgets`), which an app's
//! library defines with `exact_painted::widgets_jni!` only when its bake has
//! widget entries. Nothing else references [`super::render`] or
//! [`super::timeline`], so a library without widgets links neither.
//!
//! Every call is made on the `:widgets` process's one worker thread
//! (`host/android/widgets`'s `Worker`); each answers JSON, or `{"error"}`.

/// Define `dev.exact.widgets.Native` over the entry plans the build script
/// wrote to `OUT_DIR` (`entries = [(kind, "plans/<kind>.plan"), …]`), with
/// `data` the expression that makes the app's data source for a refresh and
/// `module` whether the bake paired a TypeScript module (`app.module.json`,
/// `app.hbc`) with them, and `separate` whether the APK maps these bytes from
/// its data image.
#[macro_export]
macro_rules! widgets_jni {
    (data = $data:expr, module = $module:tt, separate = $separate:tt, entries = [$(($kind:literal, $path:literal)),* $(,)?] $(,)?) => {
        mod exact_widgets_jni {
            #![allow(clippy::missing_safety_doc, unsafe_code)]
            use super::*;
            use $crate::canvas::jni_sys::{jbyteArray, jclass, jdouble, jfloat, jfloatArray, jlong, jobject, JNIEnv};

            /// Bind the APK's `AssetManager` so entry-zero widget fonts and
            /// assets read directly from the APK.
            #[no_mangle]
            pub unsafe extern "system" fn Java_dev_exact_widgets_Native_assets(
                env: *mut JNIEnv,
                _class: jclass,
                manager: jobject,
            ) {
                $crate::android::bind_assets(env, manager);
            }

            $crate::widgets_jni!(@module $module, $separate);

            fn plan(kind: &str) -> Option<&'static [u8]> {
                match kind {
                    $($kind => Some($crate::widgets_jni!(@plan $separate, $kind, $path)),)*
                    _ => None,
                }
            }

            /// The process's environment, as the reader's (`canvas_jni!`'s
            /// `environment`), from the app's files directory `dir`: once,
            /// before the first session reads it.
            fn environment(dir: &str) {
                static ONCE: std::sync::Once = std::sync::Once::new();
                ONCE.call_once(|| {
                    $crate::android::redirect_stdio();
                    std::env::set_var("HOME", dir);
                    std::env::set_var("XDG_DATA_HOME", format!("{dir}/data"));
                    std::env::set_var("EXACT_ASSETS", format!("{dir}/app"));
                    $crate::app::show_material_look();
                    std::env::set_var("EXACT_FONTS", "/system/fonts");
                    std::env::set_var("EXACT_FONT", "Roboto");
                });
            }

            unsafe fn optional(env: *mut JNIEnv, array: jbyteArray) -> Option<Vec<u8>> {
                (!array.is_null()).then(|| $crate::canvas::jni::utf8(env, array).into_bytes())
            }

            fn answer(env: *mut JNIEnv, result: Result<String, String>) -> jbyteArray {
                let text = result.unwrap_or_else(|e| {
                    $crate::android::log(&format!("exact: widget: {e}"));
                    $crate::snapshot::error_json(&e)
                });
                unsafe { $crate::canvas::jni::bytes(env, text.as_bytes()) }
            }

            /// Render `kind` at each (width, height) pair of `sizes` (dp),
            /// at `now` (ms since the epoch), with `fontScale` the root font
            /// size over 16 dp: `snapshot::render`'s JSON. When `generation_dir`
            /// names a complete delivered cohort, its plan and assets are used
            /// together; otherwise the embedded cohort is used.
            #[no_mangle]
            pub unsafe extern "system" fn Java_dev_exact_widgets_Native_render(
                env: *mut JNIEnv,
                _class: jclass,
                dir: jbyteArray,
                kind: jbyteArray,
                props: jbyteArray,
                configuration: jbyteArray,
                generation_dir: jbyteArray,
                sizes: jfloatArray,
                now: jdouble,
                font_scale: jfloat,
            ) -> jbyteArray {
                let dir = $crate::canvas::jni::utf8(env, dir);
                environment(&dir);
                $crate::canvas::secrets::attach(env);
                let kind = $crate::canvas::jni::utf8(env, kind);
                let props = optional(env, props);
                let configuration = optional(env, configuration);
                let gen_path = optional(env, generation_dir)
                    .and_then(|b| String::from_utf8(b).ok())
                    .filter(|s| !s.is_empty())
                    .map(std::path::PathBuf::from);
                let delivered_plan = match gen_path.as_deref() {
                    Some(g) => match $crate::snapshot::load_delivered_plan(g, &kind, $module) {
                        Some(p) => Some(p),
                        None => return answer(env, Err("delivered cohort unavailable".into())),
                    },
                    None => None,
                };
                let len = ((**env).GetArrayLength.expect("jni"))(env, sizes).max(0) as usize;
                let mut flat = vec![0f32; len];
                ((**env).GetFloatArrayRegion.expect("jni"))(env, sizes, 0, len as i32, flat.as_mut_ptr());
                let sizes: Vec<(f32, f32)> = flat.chunks_exact(2).map(|p| (p[0], p[1])).collect();
                let embedded_assets = std::path::PathBuf::from(format!("{dir}/app"));
                let (plan_bytes, assets_root) = match (&delivered_plan, &gen_path) {
                    (Some(p), Some(g)) => (Some(p.as_slice()), g.as_path()),
                    _ => (plan(&kind), embedded_assets.as_path()),
                };
                let result = match plan_bytes {
                    None => Err(format!("no widget `{kind}`")),
                    Some(plan) => $crate::snapshot::render(
                        $crate::snapshot::Entry {
                            plan,
                            kind: &kind,
                            props: props.as_deref(),
                            configuration: configuration.as_deref(),
                        },
                        || (),
                        assets_root,
                        &sizes,
                        now,
                        font_scale,
                    ),
                };
                answer(env, result)
            }

            /// Run `kind`'s refresh at `now` with `configuration` within
            /// `budget` ms: its timeline, JSON.
            #[no_mangle]
            pub unsafe extern "system" fn Java_dev_exact_widgets_Native_timeline(
                env: *mut JNIEnv,
                _class: jclass,
                dir: jbyteArray,
                kind: jbyteArray,
                configuration: jbyteArray,
                generation_dir: jbyteArray,
                now: jdouble,
                budget: jlong,
            ) -> jbyteArray {
                let dir = $crate::canvas::jni::utf8(env, dir);
                environment(&dir);
                $crate::canvas::secrets::attach(env);
                let kind = $crate::canvas::jni::utf8(env, kind);
                let configuration = optional(env, configuration);
                let gen_path = optional(env, generation_dir)
                    .and_then(|b| String::from_utf8(b).ok())
                    .filter(|s| !s.is_empty())
                    .map(std::path::PathBuf::from);
                let delivered = match gen_path.as_deref() {
                    Some(g) => match $crate::snapshot::load_delivered_cohort(g, &kind, $module) {
                        Some(cohort) => Some(cohort),
                        None => return answer(env, Err("delivered cohort unavailable".into())),
                    },
                    None => None,
                };
                let deadline = std::time::Instant::now()
                    + std::time::Duration::from_millis(budget.max(0) as u64);
                let (plan_bytes, mod_ref) = match &delivered {
                    Some(cohort) => (Some(cohort.plan.as_slice()), cohort.module()),
                    None => (plan(&kind), module()),
                };
                let result = match plan_bytes {
                    None => Err(format!("no widget `{kind}`")),
                    Some(plan) => $crate::snapshot::timeline(
                        $crate::snapshot::Entry {
                            plan,
                            kind: &kind,
                            props: None,
                            configuration: configuration.as_deref(),
                        },
                        $data,
                        mod_ref,
                        now,
                        deadline,
                    ),
                };
                answer(env, result)
            }
        }
    };
    (@plan true, $kind:literal, $path:literal) => {
        $crate::android_baked!(concat!("exact_widget_", $kind))
    };
    (@plan false, $kind:literal, $path:literal) => {
        include_bytes!(concat!(env!("OUT_DIR"), "/", $path))
    };
    (@module true, true) => {
        fn module() -> Option<$crate::snapshot::Module<'static>> {
            Some($crate::snapshot::Module {
                receipt: std::str::from_utf8($crate::android_baked!("exact_app_module_json")).expect("baked app.module.json is UTF-8"),
                bytecode: $crate::android_baked!("exact_app_hbc"),
            })
        }
    };
    (@module true, false) => {
        fn module() -> Option<$crate::snapshot::Module<'static>> {
            static BYTECODE: &$crate::snapshot::Aligned<[u8]> =
                &$crate::snapshot::Aligned(*include_bytes!(concat!(env!("OUT_DIR"), "/app.hbc")));
            Some($crate::snapshot::Module {
                receipt: include_str!(concat!(env!("OUT_DIR"), "/app.module.json")),
                bytecode: &BYTECODE.0,
            })
        }
    };
    (@module false, $separate:tt) => {
        fn module() -> Option<$crate::snapshot::Module<'static>> {
            None
        }
    };
}
