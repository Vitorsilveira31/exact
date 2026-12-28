//! The canvases `@exact/shader` draws (LLP 1181). Each is named by its `id`, so
//! `exactSurface("fog")` reads the canvas `id="fog"`, and `exactSurface("shader")` one
//! without an `id`. A build checks the WGSL and the uniforms it declares.

use crate::modules::error;
use crate::CompileError;
use contract_syntax::{Expr, File, Node, UnOp};
use exact_plan_analysis::surface_record::{shader_number, SHADER, SOURCE};
use std::collections::BTreeMap;

const ID: &str = "analyze-surface-shader";

/// Check each shader canvas's own arguments, and give it and its readers one surface name.
pub(crate) fn name_surfaces(file: &mut File, errors: &mut Vec<CompileError>) {
    let mut canvases = BTreeMap::<String, usize>::new();
    let own_color = file.fns.iter().any(|f| f.name == "color");
    for component in &mut file.components {
        canvas_attrs(&mut component.view, &mut |attrs| {
            let id = attrs.iter().find_map(|a| match &a.value {
                Expr::Str(id, _) if a.name == "id" => Some(id.clone()),
                _ => None,
            });
            for attr in attrs.iter_mut().filter(|a| a.name == "surface") {
                let Expr::Call(name, args, span) = &mut attr.value else {
                    continue;
                };
                if name != SHADER {
                    continue;
                }
                let id = id.as_deref().unwrap_or("shader");
                name.push_str(id);
                let count = canvases.entry(id.to_owned()).or_default();
                *count += 1;
                // A native library has one drawer for each name, and an `id` holds no space.
                if *count > 1 {
                    name.push_str(&format!(" {count}"));
                }
                errors.extend(args.iter().filter_map(|arg| {
                    let why = match arg {
                        Expr::NamedArg(_, value, _) if !own_color && is_color(value) => {
                            crate::surfaces::takes_no_colour(name)
                        }
                        _ => check(arg).err()?,
                    };
                    Some(error(ID, why, arg.span()))
                }));
                if !args
                    .iter()
                    .any(|a| matches!(a, Expr::NamedArg(name, ..) if name == "src"))
                {
                    let why = "`shader` needs `src`, a WGSL file under assets/: `shader(src=\"assets/fog.wgsl\")`";
                    errors.push(error(ID, why.into(), *span));
                }
            }
        });
    }
    let readers = file.components.iter_mut().flat_map(|c| &mut c.resources);
    for reader in readers.filter(|r| r.source == SOURCE) {
        let [Expr::Str(id, _)] = reader.args.as_mut_slice() else {
            continue;
        };
        match canvases.get(id.as_str()) {
            Some(1) => id.insert_str(0, SHADER),
            Some(_) => errors.push(error(
                ID,
                format!("`exactSurface(\"{id}\")` could read more than one shader canvas: give each canvas an `id` of its own"),
                reader.span,
            )),
            None => {}
        }
    }
}

fn canvas_attrs(nodes: &mut [Node], visit: &mut impl FnMut(&mut Vec<contract_syntax::Attr>)) {
    for node in nodes {
        if let Node::Element { tag, attrs, .. } = node {
            if tag == "canvas" {
                visit(attrs);
            }
        }
        for list in node.child_lists_mut() {
            canvas_attrs(list, visit);
        }
    }
}

fn is_color(value: &Expr) -> bool {
    matches!(value, Expr::Call(name, ..) if name == "color")
}

/// The rule for one of the surface's own arguments. A build holds a computed number to its
/// range when it knows the value, and the canvas when it is bound.
fn check(arg: &Expr) -> Result<(), String> {
    let Expr::NamedArg(name, value, _) = arg else {
        return Err("`shader` takes named arguments: write `src=\"assets/fog.wgsl\"`".into());
    };
    let number = match &**value {
        Expr::Number(n, _) => Some(*n),
        Expr::Unary(UnOp::Neg, n, _) => match &**n {
            Expr::Number(n, _) => Some(-n),
            _ => None,
        },
        _ => None,
    };
    let literal = number.is_some() || matches!(**value, Expr::Str(..) | Expr::Bool(..));
    let (holds, expected) = match name.as_str() {
        "src" => (
            matches!(&**value, Expr::Str(src, _) if src.starts_with("assets/")),
            "the literal path of a WGSL file under assets/",
        ),
        "alphaMode" => (
            matches!(&**value, Expr::Str(mode, _) if matches!(mode.as_str(), "opaque" | "premultiplied")),
            "\"opaque\" or \"premultiplied\", written as a literal",
        ),
        _ if literal => return shader_number(name, number),
        _ => return Ok(()),
    };
    holds
        .then_some(())
        .ok_or_else(|| format!("{name}: expected {expected}"))
}

/// A compiled plan reaches a host without its sources, whose `use` names the package.
pub(crate) fn target_refusal(plan: &exact_plan::Plan, target: &str) -> Option<CompileError> {
    let drawn = !matches!(target, "web" | "android")
        && (plan.surfaces.iter()).any(|surface| plan.str(surface.name).starts_with(SHADER));
    drawn.then(|| {
        error(
            "contract-module-target-unsupported",
            format!("`shader` of `@exact/shader` is not supported on `{target}`: a shader canvas draws on the web and Android only"),
            Default::default(),
        )
    })
}
