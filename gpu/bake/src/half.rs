//! The portable game shader must keep its interface when shading runs at half precision.
use crate::reflect::Shader;
use naga::{
    Expression, Handle, Literal, Module, Scalar, Type, TypeInner,
    compact::{KeepUnused, compact},
    front::wgsl::parse_str,
};

fn half(module: &Module, ty: Handle<Type>) -> bool {
    match &module.types[ty].inner {
        TypeInner::Array { base, .. } | TypeInner::BindingArray { base, .. } => half(module, *base),
        TypeInner::Struct { members, .. } => members.iter().any(|m| half(module, m.ty)),
        inner => inner.scalar().is_some_and(|s| s == Scalar::F16),
    }
}

pub(crate) fn half_buffers(module: &Module) -> bool {
    module.global_variables.iter().any(|(_, v)| {
        (v.binding.is_some() || v.space == naga::AddressSpace::Immediate) && half(module, v.ty)
    })
}

/// Whether what the entry points reach has a value at half precision. Each such
/// value starts from a type, a literal or a conversion.
fn uses_half(module: &Module) -> bool {
    let starts = |(_, e): (Handle<Expression>, &Expression)| match e {
        Expression::Literal(Literal::F16(_)) => true,
        Expression::As { target, .. } => *target == Scalar::F16,
        _ => false,
    };
    let functions = module.functions.iter().map(|(_, f)| f);
    let mut bodies = functions.chain(module.entry_points.iter().map(|ep| &ep.function));
    module.types.iter().any(|(ty, _)| half(module, ty))
        || module.global_expressions.iter().any(starts)
        || bodies.any(|f| f.expressions.iter().any(starts))
}

/// Whether the promoted form computes anything at half precision. A shader that
/// declares the alias and never uses it needs only its portable form.
///
/// Check the authored source separately so even an unused `enable f16;`
/// cannot make the fallback depend on the optional feature.
pub fn check_shading(source: &str, promoted: Option<&str>) -> Result<bool, String> {
    // Ask Naga whether the authored directives admit a half literal, even
    // when the only other occurrence of "f16" is in a name or hex number.
    if source.contains("f16")
        && source.contains("enable")
        && parse_str(&format!("{source}\nconst_assert 1.0h == 1.0h;")).is_ok()
    {
        return Err("use alias shading = f32; instead of enabling f16".into());
    }
    let Some(text) = promoted else {
        return Ok(false);
    };
    // Inspect overrides before reflection resolves their default values.
    let module = &parse_str(text).map_err(|e| e.emit_to_string(text))?;
    if half_buffers(module)
        || module.overrides.iter().any(|(_, o)| half(module, o.ty))
        || module.entry_points.iter().any(|ep| {
            ep.function.arguments.iter().any(|a| half(module, a.ty))
                || ep
                    .function
                    .result
                    .as_ref()
                    .is_some_and(|r| half(module, r.ty))
        })
    {
        return Err("keep bindings, overrides and stage inputs and outputs at 32 bits".into());
    }
    let base = Shader::parse(source)?;
    let variant = Shader::parse(text)?;
    if base.reflection.entries != variant.reflection.entries {
        return Err("keep the same reflected interface at both precisions".into());
    }
    // The backends translate this module, whose overrides are resolved and folded.
    let mut module = variant.module;
    compact(&mut module, KeepUnused::No);
    Ok(uses_half(&module))
}
