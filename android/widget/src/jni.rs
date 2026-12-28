//! The native method of `exact.android.WidgetNative`.
use super::{frame, Lines, Moment, Viewport};
use exact_engine_api::Metrics;
use exact_scene::text::ResolvedStyle;
use jni::errors::{Error, Result, ThrowRuntimeExAndDefault};
use jni::objects::{JByteArray, JClass, JFloatArray, JObject, JObjectArray, JString, JValue};
use jni::refs::Global;
use jni::sys::{jdouble, jfloat};
use jni::{jni_sig, jni_str, Env, EnvUnowned, JavaVM};

/// `exact.android.WidgetText`, which measures as a `TextView` of the launcher does.
struct Paper(Global<JObject<'static>>);

impl Paper {
    fn read(&self, text: &str, style: &ResolvedStyle, width: f32, lines: u32) -> Result<Metrics> {
        JavaVM::singleton()?.attach_current_thread(|env: &mut Env| {
            let text = env.new_string(text)?;
            let flags = i32::from(style.font_style as u8 != 0)
                | i32::from(style.font_variant_numeric & 1) << 1;
            let sizes = env
                .call_method(
                    &self.0,
                    jni_str!("measure"),
                    jni_sig!("(Ljava/lang/String;FIIIFFFI)[F"),
                    &[
                        JValue::Object(&text),
                        JValue::Float(style.font_size),
                        JValue::Int(style.font_weight.into()),
                        JValue::Int(style.font_family.into()),
                        JValue::Int(flags),
                        JValue::Float(style.line_height.unwrap_or(0.)),
                        JValue::Float(style.letter_spacing),
                        JValue::Float(width),
                        JValue::Int(lines.min(i32::MAX as u32) as i32),
                    ],
                )?
                .l()?;
            let sizes = env.cast_local::<JFloatArray>(sizes)?;
            let mut out = [0.; 3];
            sizes.get_region(env, 0, &mut out)?;
            Ok(Metrics::new(out[0], out[1], out[2]))
        })
    }
}

impl Lines for Paper {
    fn measure(&self, text: &str, style: &ResolvedStyle, width: f32, lines: u32) -> Metrics {
        let read = self.read(text, style, width, lines);
        read.unwrap_or_else(|_| Metrics::new(0., style.font_size * 1.25, style.font_size))
    }
}

#[no_mangle]
pub extern "system" fn Java_exact_android_WidgetNative_frame<'frame>(
    mut env: EnvUnowned<'frame>,
    _class: JClass<'frame>,
    plan: JByteArray<'frame>,
    props: JString<'frame>,
    choices: JString<'frame>,
    width: jfloat,
    height: jfloat,
    font: jfloat,
    unix_ms: jdouble,
    offset: jdouble,
    paper: JObject<'frame>,
) -> JObjectArray<'frame, JString<'frame>> {
    env.with_env(|env: &mut Env| -> Result<_> {
        let plan = env.convert_byte_array(&plan)?;
        let mut read = |text: JString| match text.is_null() {
            true => Ok(None),
            false => text.try_to_string(env).map(Some),
        };
        let (props, choices) = (read(props)?, read(choices)?);
        let size = Viewport {
            width,
            height,
            font,
        };
        let paper = Paper(env.new_global_ref(&paper)?);
        let moment = Moment { unix_ms, offset };
        let items = frame(
            &plan,
            props.as_deref(),
            choices.as_deref(),
            size,
            moment,
            paper,
        );
        let items = items.map_err(Error::ParseFailed)?;
        let out = JObjectArray::<JString>::new(env, items.len(), JString::null())?;
        for (index, item) in items.iter().enumerate() {
            let item = env.new_string(item)?;
            out.set_element(env, index, &item)?;
            env.delete_local_ref(item);
        }
        Ok(out)
    })
    .resolve::<ThrowRuntimeExAndDefault>()
}
