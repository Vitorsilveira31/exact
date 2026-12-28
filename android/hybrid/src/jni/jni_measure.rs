use super::*;

pub(super) struct JniMeasure {
    pub(super) vm: JavaVM,
    pub(super) measurer: JObject,
    method: JMethodId,
    out_arr: JFloatArray,
}

impl JniMeasure {
    /// Hold the measurer and a reused result array as global references.
    pub(super) unsafe fn new(env: JNIEnv, measurer: JObject) -> Option<Self> {
        let mut vm: JavaVM = ptr::null();
        let get_vm: extern "C" fn(JNIEnv, *mut JavaVM) -> JInt =
            std::mem::transmute(env_fn(env, FN_GET_JAVA_VM));
        if get_vm(env, &mut vm) != JNI_OK || vm.is_null() || measurer.is_null() {
            return None;
        }
        let cls = get_object_class(env, measurer);
        let (name, signature): (&[u8], &[u8]) = if cfg!(feature = "inline-text") {
            (b"measureRuns\0", b"(Ljava/lang/String;FIIZFFZFI[F[B)V\0")
        } else {
            (b"measure\0", b"(Ljava/lang/String;FIIZFFZFI[F)V\0")
        };
        let method = get_method_id(env, cls, name, signature);
        delete_local_ref(env, cls);
        if method.is_null() {
            return None;
        }
        let mk_float: extern "C" fn(JNIEnv, JSize) -> JFloatArray =
            std::mem::transmute(env_fn(env, FN_NEW_FLOAT_ARRAY));
        let local_arr = mk_float(env, 3);
        if local_arr.is_null() {
            return None;
        }
        let global_measurer = new_global_ref(env, measurer);
        let global_arr = new_global_ref(env, local_arr);
        delete_local_ref(env, local_arr);
        Some(Self {
            vm,
            measurer: global_measurer,
            method,
            out_arr: global_arr,
        })
    }
}

impl AndroidMeasure for JniMeasure {
    fn measure(
        &self,
        text: &str,
        font_size: f32,
        font_weight: u16,
        line_height: f32,
        tabular_nums: bool,
        max_width: f32,
    ) -> Metrics {
        self.measure_lines(
            text,
            ResolvedStyle {
                font_size,
                font_weight,
                line_height: Some(line_height),
                font_variant_numeric: u8::from(tabular_nums),
                ..ResolvedStyle::initial()
            },
            &[],
            max_width,
            0,
        )
    }

    fn measure_lines(
        &self,
        text: &str,
        style: ResolvedStyle,
        runs: &[u8],
        max_width: f32,
        max_lines: u32,
    ) -> Metrics {
        struct LiveJniMeasureOps<'a> {
            env: JNIEnv,
            owner: &'a JniMeasure,
            #[cfg(feature = "inline-text")]
            runs: JByteArray,
        }
        impl crate::jni_measure::MeasureOps for LiveJniMeasureOps<'_> {
            type JString = JString;
            fn new_string(&mut self, text: &str) -> Option<JString> {
                let s = unsafe { new_jstring(self.env, text) };
                (!s.is_null()).then_some(s)
            }
            fn invoke_measure(
                &mut self,
                jtext: &JString,
                style: ResolvedStyle,
                max_width: f32,
                max_lines: u32,
            ) {
                let args = [
                    JValue { l: *jtext },
                    JValue { f: style.font_size },
                    JValue {
                        i: i32::from(style.font_weight),
                    },
                    JValue {
                        i: i32::from(style.font_family),
                    },
                    JValue {
                        z: u8::from(style.font_style as u8 != 0),
                    },
                    JValue {
                        f: style.line_height.unwrap_or(0.0),
                    },
                    JValue {
                        f: style.letter_spacing,
                    },
                    JValue {
                        z: u8::from(style.font_variant_numeric & 1 != 0),
                    },
                    JValue { f: max_width },
                    JValue {
                        i: max_lines as i32,
                    },
                    JValue {
                        l: self.owner.out_arr,
                    },
                    #[cfg(feature = "inline-text")]
                    JValue { l: self.runs },
                ];
                unsafe {
                    call_void_method_a(
                        self.env,
                        self.owner.measurer,
                        self.owner.method,
                        args.as_ptr(),
                    );
                }
            }
            fn delete_local_ref(&mut self, jtext: JString) {
                unsafe { delete_local_ref(self.env, jtext) };
            }
            fn exception_pending(&mut self) -> bool {
                unsafe { raw::exception_pending(self.env) }
            }
            fn clear_exception(&mut self) {
                unsafe { clear_exception(self.env) };
            }
            fn read_out_array(&mut self, out: &mut [f32; 3]) {
                unsafe {
                    let read: extern "C" fn(JNIEnv, JFloatArray, JSize, JSize, *mut JFloat) =
                        std::mem::transmute(env_fn(self.env, FN_GET_FLOAT_ARRAY_REGION));
                    read(self.env, self.owner.out_arr, 0, 3, out.as_mut_ptr());
                }
            }
        }
        unsafe {
            let Some(guard) = ScopedEnv::attach(self.vm) else {
                return crate::jni_measure::fallback_metrics(style.font_size);
            };
            let env = guard.raw();
            let runs = if !cfg!(feature = "inline-text") || runs.is_empty() {
                ptr::null_mut()
            } else {
                let array = new_byte_array(env, runs);
                if raw::exception_pending(env) {
                    clear_exception(env);
                    delete_local_ref(env, array);
                    return crate::jni_measure::fallback_metrics(style.font_size);
                }
                array
            };
            let mut ops = LiveJniMeasureOps {
                env,
                owner: self,
                #[cfg(feature = "inline-text")]
                runs,
            };
            let metrics =
                crate::jni_measure::guarded_measure(&mut ops, text, style, max_width, max_lines);
            delete_local_ref(env, runs);
            metrics
        }
    }
}

impl Drop for JniMeasure {
    fn drop(&mut self) {
        unsafe {
            if let Some(guard) = ScopedEnv::attach(self.vm) {
                delete_global_ref(guard.raw(), self.measurer);
                delete_global_ref(guard.raw(), self.out_arr);
            }
        }
    }
}
