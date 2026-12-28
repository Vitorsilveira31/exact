//! Proofs over validated WGSL IR. Writer switches cover a whole translation,
//! so an unproved helper keeps the corresponding guard.
use naga::{
    AddressSpace, ArraySize, BinaryOperator as Op, Binding, Block, BuiltIn, Expression as E,
    Function, Handle, Literal, Module, Statement as S, TypeInner,
    valid::{Capabilities, ModuleInfo, ValidationFlags, Validator},
};

use crate::reflect::Shader;

// WGSL lets can stop the front end folding literal chains. Runtime u32
// arithmetic wraps. Leave division, shifts and floating point to the writer.
fn folded(f: &Function, e: &E) -> Option<Literal> {
    let u32_value = |h: Handle<E>| match f.expressions[h] {
        E::Literal(Literal::U32(v)) => Some(v),
        _ => None,
    };
    match *e {
        E::Binary { op, left, right } => {
            let (a, b) = (u32_value(left)?, u32_value(right)?);
            Some(Literal::U32(match op {
                Op::Add => a.wrapping_add(b),
                Op::Subtract => a.wrapping_sub(b),
                Op::Multiply => a.wrapping_mul(b),
                Op::And => a & b,
                Op::InclusiveOr => a | b,
                Op::ExclusiveOr => a ^ b,
                _ => return None,
            }))
        }
        E::Math {
            fun,
            arg,
            arg1: Some(rhs),
            ..
        } => {
            let a = u32_value(arg)?.to_le_bytes();
            let b = u32_value(rhs)?.to_le_bytes();
            let pairs = a.into_iter().zip(b);
            match fun {
                naga::MathFunction::Dot4U8Packed => Some(Literal::U32(
                    pairs.map(|(x, y)| u32::from(x) * u32::from(y)).sum(),
                )),
                naga::MathFunction::Dot4I8Packed => Some(Literal::I32(
                    pairs
                        .map(|(x, y)| i32::from(x as i8) * i32::from(y as i8))
                        .sum(),
                )),
                _ => None,
            }
        }
        _ => None,
    }
}

pub fn fold(module: &mut Module, info: &mut ModuleInfo) {
    let candidate = |f: &Function| f.expressions.iter().any(|(_, e)| folded(f, e).is_some());
    if !module.functions.iter().any(|(_, f)| candidate(f))
        && !module.entry_points.iter().any(|ep| candidate(&ep.function))
    {
        return;
    }
    let mut next = module.clone();
    for f in next
        .functions
        .iter_mut()
        .map(|(_, f)| f)
        .chain(next.entry_points.iter_mut().map(|ep| &mut ep.function))
    {
        let mut changed = false;
        for h in f.expressions.range_from(0) {
            if let Some(value) = folded(f, &f.expressions[h]) {
                f.expressions[h] = E::Literal(value);
                changed = true;
            }
        }
        if changed {
            repair_emits(&mut f.body, &f.expressions);
        }
    }
    // A runtime index may have folded to an out-of-range constant. Keep
    // the original, validated module and its runtime checks in that case.
    if let Ok(validated) =
        Validator::new(ValidationFlags::all(), Capabilities::all()).validate(&next)
    {
        *module = next;
        *info = validated;
    }
}

fn repair_emits(block: &mut Block, expressions: &naga::Arena<E>) {
    for (mut s, span) in std::mem::take(block).span_into_iter() {
        match &mut s {
            S::Emit(range) => {
                let mut run = None;
                for h in range.clone() {
                    if matches!(expressions[h], E::Literal(_)) {
                        if let Some(r) = run.take() {
                            block.push(S::Emit(r), span);
                        }
                    } else {
                        let first = run
                            .as_ref()
                            .and_then(|r: &naga::Range<E>| r.clone().next())
                            .unwrap_or(h);
                        run = Some(naga::Range::new_from_bounds(first, h));
                    }
                }
                if let Some(r) = run {
                    block.push(S::Emit(r), span);
                }
                continue;
            }
            S::Block(b) => repair_emits(b, expressions),
            S::If { accept, reject, .. } => {
                repair_emits(accept, expressions);
                repair_emits(reject, expressions);
            }
            S::Switch { cases, .. } => {
                for c in cases {
                    repair_emits(&mut c.body, expressions);
                }
            }
            S::Loop {
                body, continuing, ..
            } => {
                repair_emits(body, expressions);
                repair_emits(continuing, expressions);
            }
            _ => {}
        }
        block.push(s, span);
    }
}

pub fn bounded(module: &Module) -> bool {
    module
        .functions
        .iter()
        .map(|(_, f)| f)
        .chain(module.entry_points.iter().map(|ep| &ep.function))
        .all(|f| loops(f, &f.body))
}

fn loops(f: &Function, b: &Block) -> bool {
    b.iter().all(|s| match s {
        S::Block(b) => loops(f, b),
        S::If { accept, reject, .. } => loops(f, accept) && loops(f, reject),
        S::Switch { cases, .. } => cases.iter().all(|c| loops(f, &c.body)),
        S::Loop {
            body, continuing, ..
        } => counted(f, body, continuing),
        _ => true,
    })
}

// An unsigned counter below a u32 limit can always advance by one
// without wrapping. Both loads must be fresh on every iteration.
fn counted(f: &Function, body: &Block, continuing: &Block) -> bool {
    let x = &f.expressions;
    let mut statements = body.iter().skip_while(|s| matches!(s, S::Emit(_)));
    let Some(S::If {
        condition,
        accept,
        reject,
    }) = statements.next()
    else {
        return false;
    };
    let E::Binary {
        op: Op::Less, left, ..
    } = x[*condition]
    else {
        return false;
    };
    let E::Load { pointer } = x[left] else {
        return false;
    };
    let E::LocalVariable(counter) = x[pointer] else {
        return false;
    };
    let [
        S::Emit(range),
        S::Store {
            pointer: dst,
            value,
        },
    ] = &continuing[..]
    else {
        return false;
    };
    let E::Binary {
        op: Op::Add,
        left: load,
        right: step,
    } = x[*value]
    else {
        return false;
    };
    fn unchanged(f: &Function, b: &Block, counter: Handle<naga::LocalVariable>) -> bool {
        b.iter().all(|s| match s {
            S::Block(b) => unchanged(f, b, counter),
            S::Switch { cases, .. } => cases.iter().all(|case| unchanged(f, &case.body, counter)),
            S::If { accept, reject, .. } => {
                unchanged(f, accept, counter) && unchanged(f, reject, counter)
            }
            S::Store { pointer, .. } => {
                !matches!(f.expressions[*pointer],E::LocalVariable(v) if v==counter)
            }
            S::Emit(_) | S::Break | S::Continue | S::Return { .. } | S::ControlBarrier(_) => true,
            _ => false,
        })
    }
    accept.is_empty()
        && matches!(&reject[..], [S::Break])
        && body
            .iter()
            .take_while(|s| matches!(s, S::Emit(_)))
            .any(|s| matches!(s,S::Emit(r) if r.clone().any(|h|h==left)))
        && *dst == pointer
        && matches!(x[load],E::Load{pointer:p} if p==pointer)
        && range.clone().any(|h| h == load)
        && matches!(x[step], E::Literal(Literal::U32(1)))
        && unchanged(f, body, counter)
}

pub struct Scratch {
    pub indices_safe: bool,
    pub initialized: bool,
}

pub fn scratch(shader: &Shader, index: usize) -> Scratch {
    let m = &shader.module;
    let ep = &m.entry_points[index];
    let f = &ep.function;
    let x = &f.expressions;
    let lanes = ep
        .workgroup_size
        .into_iter()
        .try_fold(1u32, u32::checked_mul);
    let array = |base: Handle<E>, idx: Handle<E>| {
        let E::FunctionArgument(i) = x[idx] else {
            return None;
        };
        if !matches!(
            f.arguments[i as usize].binding,
            Some(Binding::BuiltIn(BuiltIn::LocalInvocationIndex))
        ) {
            return None;
        }
        let E::GlobalVariable(g) = x[base] else {
            return None;
        };
        let var = &m.global_variables[g];
        let TypeInner::Array {
            size: ArraySize::Constant(n),
            ..
        } = m.types[var.ty].inner
        else {
            return None;
        };
        (var.space == AddressSpace::WorkGroup && n.get() >= lanes?).then_some((g, n.get()))
    };
    let indices_safe = x.iter().any(|(_, e)| matches!(e, E::Access { .. }))
        && m.functions.iter().all(|(_, helper)| {
            helper
                .expressions
                .iter()
                .all(|(_, e)| !matches!(e, E::Access { .. }))
        })
        && x.iter().all(|(_, e)| match *e {
            E::Access { base, index } => array(base, index).is_some(),
            _ => true,
        });
    // Each invocation writes one whole element before the first barrier.
    // No earlier loads, calls, control flow or other live scratch variables.
    let full_store = || {
        let mut ops = f.body.iter().filter(|s| !matches!(s, S::Emit(_)));
        let S::Store { pointer, .. } = ops.next()? else {
            return None;
        };
        let E::Access { base, index: idx } = x[*pointer] else {
            return None;
        };
        let (g, n) = array(base, idx)?;
        let S::ControlBarrier(flags) = ops.next()? else {
            return None;
        };
        if n != lanes? || !flags.contains(naga::Barrier::WORK_GROUP) {
            return None;
        }
        for s in f
            .body
            .iter()
            .take_while(|s| !matches!(s, S::ControlBarrier(_)))
        {
            if let S::Emit(r) = s
                && r.clone().any(|h| matches!(x[h], E::Load { .. }))
            {
                return None;
            }
        }
        let usage = shader.info.get_entry_point(index);
        m.global_variables
            .iter()
            .all(|(h, v)| h == g || v.space != AddressSpace::WorkGroup || usage[h].is_empty())
            .then_some(())
    };
    Scratch {
        indices_safe,
        initialized: full_store().is_some(),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    const KERNEL: &str = "var<workgroup> a:array<u32,8>;
    @compute @workgroup_size(8) fn k(@builtin(local_invocation_index) i:u32){
        let n=2u; a[i]=n*3u+1u;workgroupBarrier();
        for(var j=0u;j<8u;j++){a[i]+=j;}
    }";

    #[test]
    fn packed_products_sign_extend_each_byte() {
        let s = Shader::parse(
            "@group(0) @binding(0) var<storage,read_write> dst:vec2i;
        @compute @workgroup_size(1) fn k(){
            let a=0xff008001u; let b=0x01010101u;
            dst=vec2i(dot4I8Packed(a,b),i32(dot4U8Packed(a,b)));
        }",
        )
        .unwrap();
        let x = &s.module.entry_points[0].function.expressions;
        assert!(
            x.iter()
                .any(|(_, e)| matches!(e, E::Literal(Literal::I32(-128))))
        );
        assert!(
            x.iter()
                .any(|(_, e)| matches!(e, E::Literal(Literal::U32(384))))
        );
    }
    #[test]
    fn guards_require_independent_proofs() {
        let shader = Shader::parse(KERNEL).unwrap();
        assert!(bounded(&shader.module));
        let dynamic = KERNEL
            .replace("j<8u", "j<i")
            .replace("a[i]+=j", "switch i { default: { a[i]+=j; } }");
        assert!(bounded(&Shader::parse(&dynamic).unwrap().module));
        assert!(!bounded(
            &Shader::parse(&dynamic.replace("a[i]+=j", "j=0u"))
                .unwrap()
                .module
        ));
        let proof = scratch(&shader, 0);
        assert!(proof.initialized && proof.indices_safe);
        assert!(
            shader.module.entry_points[0]
                .function
                .expressions
                .iter()
                .any(|(_, e)| matches!(e, E::Literal(Literal::U32(7))))
        );
        for src in [
            KERNEL.replace("j++", "j+=2u"),
            KERNEL.replace("a[i]+=j", "j=0u"),
            KERNEL.replace("j<8u", "j<=8u"),
            format!("fn spin(){{loop{{}}}} {KERNEL}"),
        ] {
            assert!(!bounded(&Shader::parse(&src).unwrap().module));
        }
        for src in [
            KERNEL.replace("workgroupBarrier();", ""),
            KERNEL.replace("n*3u", "a[i]"),
            KERNEL.replace("u32,8", "u32,9"),
        ] {
            assert!(!scratch(&Shader::parse(&src).unwrap(), 0).initialized);
        }
        let short = Shader::parse(&KERNEL.replace("u32,8", "u32,7")).unwrap();
        let proof = scratch(&short, 0);
        assert!(!proof.initialized && !proof.indices_safe);
    }
    #[cfg(feature = "vulkan")]
    #[test]
    #[ignore = "requires pinned SPIR-V validator"]
    fn optimized_specialization_passes_validation() {
        use crate::{Specialization, SpecializedShader, SpirvValidator};
        let validator = SpirvValidator::open(std::env::var_os("EXACT_SPIRV_VAL").unwrap()).unwrap();
        let source = format!(
            "enable f16; @id(7) override gain:f16=0.5h; {}",
            KERNEL.replace("n*3u+1u", "n*3u+u32(gain)")
        );
        let shader = SpecializedShader::new(&source, &[], Specialization::Native).unwrap();
        shader.bake_vulkan(&[], &validator).unwrap();
    }

    #[cfg(feature = "vulkan")]
    #[test]
    fn spirv_keeps_the_authored_barrier() {
        let barriers = |source: &str| {
            let words = crate::vulkan::translate_modules(&Shader::parse(source).unwrap())
                .unwrap()
                .remove(0);
            let mut at = 5;
            let mut count = 0;
            while at < words.len() {
                count += usize::from(words[at] & 0xffff == spirv::Op::ControlBarrier as u32);
                at += (words[at] >> 16) as usize;
            }
            count
        };
        assert_eq!(barriers(KERNEL), 1);
        assert_eq!(barriers(&KERNEL.replace("u32,8", "u32,9")), 2);
    }
    #[test]
    fn metal_keeps_unproved_checks() {
        let msl = |src: &str| crate::translate_metal(src, &[]).unwrap().sources.remove(0);
        let fast = msl(KERNEL);
        let slow = msl(&KERNEL.replace("u32,8", "u32,7").replace("j++", "j+=2u"));
        assert_eq!(fast.matches("threadgroup_barrier").count(), 1, "{fast}");
        assert_eq!(slow.matches("threadgroup_barrier").count(), 2, "{slow}");
        for guard in ["metal::min(", "loop_bound"] {
            assert!(
                !fast.contains(guard) && slow.contains(guard),
                "{fast}\n{slow}"
            );
        }
    }
}
