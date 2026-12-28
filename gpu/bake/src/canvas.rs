//! What a canvas needs to know of an app's WGSL fragment shader (LLP 1181).
use naga::{
    AddressSpace, Binding, Module, Scalar, ShaderStage, Span, TypeInner, VectorSize,
    valid::{Capabilities, ValidationFlags, Validator},
};
use std::error::Error;

/// Names the canvas gives a meaning of its own, which no uniform member can have.
pub const ARGUMENTS: [&str; 5] = ["src", "renderScale", "maxFps", "playbackRate", "alphaMode"];
/// The members the canvas fills in, each with its type.
pub const BUILT_INS: [(&str, &str); 3] = [
    ("time", "f32"),
    ("resolution", "vec2f"),
    ("devicePixelRatio", "f32"),
];

pub struct Fragment {
    pub entry: String,
    /// The uniform struct's bytes; 0 when the shader has none.
    pub size: u32,
    pub members: Vec<Member>,
}

pub struct Member {
    pub name: String,
    /// `f32`, `i32`, `u32`, or `vec2f` to `vec4f`.
    pub kind: &'static str,
    pub offset: u32,
}

/// Why a canvas cannot draw the shader, at a one-based line and column of the WGSL.
#[derive(Debug, PartialEq)]
pub struct Refusal {
    pub line: u32,
    pub column: u32,
    pub message: String,
}

/// Read a shader with one `@fragment` entry and at most one resource, its uniform struct.
pub fn fragment(wgsl: &str) -> Result<Fragment, Refusal> {
    let refuse = |span: Span, message: String| {
        let at = span.location(wgsl);
        Refusal {
            line: at.line_number,
            column: at.line_position,
            message,
        }
    };
    let module = naga::front::wgsl::parse_str(wgsl).map_err(|e| {
        let at = e.location(wgsl);
        Refusal {
            line: at.map_or(1, |at| at.line_number),
            column: at.map_or(1, |at| at.line_position),
            message: e.message().to_owned(),
        }
    })?;
    // A browser grants no optional feature here.
    Validator::new(ValidationFlags::all(), Capabilities::default())
        .validate(&module)
        .map_err(|e| {
            let mut message = e.as_inner().to_string();
            let mut cause = e.as_inner().source();
            while let Some(why) = cause {
                message.push_str(&format!(": {why}"));
                cause = why.source();
            }
            refuse(
                e.spans().next().map_or(Span::UNDEFINED, |(span, _)| *span),
                message,
            )
        })?;
    let entry_at = |name: &str| {
        let at = wgsl.match_indices(name).map(|(at, _)| at).find(|&at| {
            wgsl[..at].trim_end().ends_with("fn")
                && wgsl[at + name.len()..].trim_start().starts_with('(')
        });
        at.map_or(Span::UNDEFINED, |at| {
            Span::new(at as u32, (at + name.len()) as u32)
        })
    };
    let entry = match module.entry_points.as_slice() {
        [entry] if entry.stage == ShaderStage::Fragment => entry,
        entries => {
            let extra = entries.iter().find(|e| e.stage != ShaderStage::Fragment);
            let extra = extra.or(entries.get(1)).map_or("", |e| e.name.as_str());
            let names: Vec<_> = entries.iter().map(|e| format!("`{}`", e.name)).collect();
            let found = if names.is_empty() {
                "none".into()
            } else {
                names.join(", ")
            };
            return Err(refuse(
                entry_at(extra),
                format!("expected one @fragment entry and no other; found {found}"),
            ));
        }
    };
    for argument in &entry.function.arguments {
        let located = |binding: &Option<Binding>| matches!(binding, Some(Binding::Location { .. }));
        let fields = match &module.types[argument.ty].inner {
            TypeInner::Struct { members, .. } => members.iter().any(|m| located(&m.binding)),
            _ => false,
        };
        if fields || located(&argument.binding) {
            return Err(refuse(
                entry_at(&entry.name),
                format!(
                    "`{}` can take built-in values only, not an @location",
                    entry.name
                ),
            ));
        }
    }
    if !returns_color(&module, entry) {
        return Err(refuse(
            entry_at(&entry.name),
            format!("`{}` must return one @location(0) vec4f", entry.name),
        ));
    }
    if let Some((constant, row)) = module.overrides.iter().find(|(_, o)| o.init.is_none()) {
        return Err(refuse(
            module.overrides.get_span(constant),
            format!(
                "the override `{}` needs a default value",
                row.name.as_deref().unwrap_or("_")
            ),
        ));
    }
    let mut uniforms = None;
    for (handle, global) in module
        .global_variables
        .iter()
        .filter(|(_, g)| g.binding.is_some())
    {
        let first = global
            .binding
            .is_some_and(|b| b.group == 0 && b.binding == 0);
        match &module.types[global.ty].inner {
            TypeInner::Struct { members, span }
                if first && global.space == AddressSpace::Uniform =>
            {
                uniforms = Some((global.ty, members, *span));
            }
            _ => {
                return Err(refuse(
                    module.global_variables.get_span(handle),
                    format!(
                        "`{}` must be a uniform struct at @group(0) @binding(0), the one resource a shader canvas has",
                        global.name.as_deref().unwrap_or("_")
                    ),
                ));
            }
        }
    }
    let mut out = Fragment {
        entry: entry.name.clone(),
        size: 0,
        members: Vec::new(),
    };
    let Some((ty, members, size)) = uniforms else {
        return Ok(out);
    };
    out.size = size;
    for member in members {
        let name = member.name.clone().unwrap_or_default();
        let refuse = |why: String| {
            Err(refuse(
                module.types.get_span(ty),
                format!("uniform `{name}` {why}"),
            ))
        };
        let Some(kind) = kind(&module.types[member.ty].inner) else {
            return refuse("must be f32, i32, u32, vec2f, vec3f or vec4f".into());
        };
        if ARGUMENTS.contains(&name.as_str()) {
            return refuse("has the name of an argument of the canvas: rename it".into());
        }
        if let Some((_, needs)) = BUILT_INS
            .iter()
            .find(|(n, needs)| *n == name && *needs != kind)
        {
            return refuse(format!("is filled in by the canvas and must be {needs}"));
        }
        out.members.push(Member {
            name,
            kind,
            offset: member.offset,
        });
    }
    Ok(out)
}

fn returns_color(module: &Module, entry: &naga::EntryPoint) -> bool {
    let Some(result) = &entry.function.result else {
        return false;
    };
    let (ty, binding) = match &module.types[result.ty].inner {
        TypeInner::Struct { members, .. } => match members.as_slice() {
            [one] => (one.ty, &one.binding),
            _ => return false,
        },
        _ => (result.ty, &result.binding),
    };
    matches!(binding, Some(Binding::Location { location: 0, .. }))
        && kind(&module.types[ty].inner) == Some("vec4f")
}

fn kind(ty: &TypeInner) -> Option<&'static str> {
    Some(match *ty {
        TypeInner::Scalar(Scalar::F32) => "f32",
        TypeInner::Scalar(Scalar::I32) => "i32",
        TypeInner::Scalar(Scalar::U32) => "u32",
        TypeInner::Vector {
            size: VectorSize::Bi,
            scalar: Scalar::F32,
        } => "vec2f",
        TypeInner::Vector {
            size: VectorSize::Tri,
            scalar: Scalar::F32,
        } => "vec3f",
        TypeInner::Vector {
            size: VectorSize::Quad,
            scalar: Scalar::F32,
        } => "vec4f",
        _ => return None,
    })
}

#[cfg(test)]
#[path = "canvas_tests.rs"]
mod tests;
