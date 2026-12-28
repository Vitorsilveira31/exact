//! Rewrites one entry point so that GLSL ES 3.10 can say it.
//!
//! Each function is copied once for each set of resources that a call passes it, so every use
//! of a resource names a global. Then:
//! - a load from a read-only storage buffer becomes `textureLoad` from an integer texture;
//! - a texture read through two samplers becomes two textures;
//! - a depth texture read without comparison becomes a float texture;
//! - a mip level count and the length of a runtime array come from a uniform block.
use exact_gpu_device::Stages;
use exact_gpu_manifest::gles::{Fact, Place, STORAGE_ROW, Slot, first_units};
use naga::{valid::*, *};
use std::collections::HashMap;

type Expr = Handle<Expression>;
type Global = Handle<GlobalVariable>;
type Ty = Handle<Type>;
/// A source function and the resource that each argument passes, if it passes one.
type Copied = (Handle<Function>, Vec<Option<Global>>);

pub(super) struct Lowered {
    pub module: Module,
    /// What each binding of `module` holds. The units are zero until `units` gives them out.
    slots: Vec<(ResourceBinding, Slot)>,
    facts: Vec<Fact>,
}

impl Lowered {
    /// Gives a unit of `stage` to each resource that the compacted module still names.
    pub fn units(&self, stage: Stages) -> (back::glsl::BindingMap, Vec<Slot>, Vec<Fact>) {
        let named = self.module.global_variables.iter();
        let named: Vec<_> = named.filter_map(|(_, var)| var.binding).collect();
        let (mut texture, mut block) = first_units(stage);
        let (mut units, mut slots, mut facts) = (back::glsl::BindingMap::new(), vec![], vec![]);
        for &(binding, mut slot) in &self.slots {
            if !named.contains(&binding) {
                continue;
            }
            let (unit, next) = match &mut slot {
                Slot::Uniform(unit, _) | Slot::Facts(unit) => (unit, &mut block),
                Slot::Storage(unit, _) | Slot::Texture(unit, ..) => (unit, &mut texture),
            };
            *unit = *next;
            *next += 1;
            // `GlesShader::check` refuses a unit that ES 3.1 does not promise, so none wraps.
            units.insert(binding, *unit as u8);
            if let Slot::Facts(_) = slot {
                facts.clone_from(&self.facts);
            }
            slots.push(slot);
        }
        (units, slots, facts)
    }
}

/// Lowers the module's entry point `index`.
pub(super) fn lower(module: &Module, info: &ModuleInfo, index: usize) -> Result<Lowered, String> {
    let entry = &module.entry_points[index];
    let mut out = module.clone();
    out.functions = Arena::new();
    out.global_variables = Arena::new();
    out.entry_points = vec![entry.clone()];
    let mut all = Lowering {
        module,
        info,
        entry: info.get_entry_point(index),
        out: Lowered {
            module: out,
            slots: vec![],
            facts: vec![],
        },
        globals: HashMap::new(),
        copies: HashMap::new(),
        block: None,
    };
    let function = all.function(&entry.function, all.entry, &[])?;
    all.out.module.entry_points[0].function = function;
    all.finish_facts();
    Ok(all.out)
}

/// How a use reads a global, which decides the variable that it reads.
#[derive(Clone, Copy, PartialEq, Eq, Hash)]
enum Use {
    Plain,
    /// An image through a sampler, or with none. `float` reads a depth image's values.
    Image {
        sampler: Option<Global>,
        float: bool,
    },
}

struct Lowering<'a> {
    module: &'a Module,
    info: &'a ModuleInfo,
    entry: &'a FunctionInfo,
    out: Lowered,
    globals: HashMap<(Global, Use), Global>,
    copies: HashMap<Copied, Handle<Function>>,
    /// The uniform block of facts.
    block: Option<Global>,
}

/// A place in a storage buffer, in words of four bytes.
#[derive(Clone, Copy)]
struct Words {
    buffer: Global,
    /// The part known only when the shader runs, and whether it is a multiple of a texel.
    index: Option<Expr>,
    whole: bool,
    fixed: u32,
}

/// What an expression of the source became.
#[derive(Clone, Copy)]
enum Value {
    Is(Expr),
    /// A texture or a sampler, which only the expression that reads it names.
    Resource(Global),
    Storage(Words, Ty),
}

const U32: Scalar = Scalar::U32;
const PAIR: TypeInner = TypeInner::Vector {
    size: VectorSize::Bi,
    scalar: U32,
};

impl Lowering<'_> {
    fn ty(&mut self, inner: TypeInner) -> Ty {
        self.out
            .module
            .types
            .insert(Type { name: None, inner }, Span::UNDEFINED)
    }

    fn at(&self, global: Global) -> Place {
        let binding = self.module.global_variables[global].binding;
        binding.map_or((0, 0), |b| (b.group, b.binding))
    }

    fn type_of(&self, global: Global) -> &TypeInner {
        &self.module.types[self.module.global_variables[global].ty].inner
    }

    fn is_depth(&self, image: Global) -> bool {
        matches!(
            self.type_of(image),
            TypeInner::Image {
                class: ImageClass::Depth { .. },
                ..
            }
        )
    }

    /// The variable that `usage` of `global` reads, made on first use.
    fn global(&mut self, global: Global, usage: Use) -> Global {
        if let Some(made) = self.globals.get(&(global, usage)) {
            return *made;
        }
        let mut var = self.module.global_variables[global].clone();
        let at = self.at(global);
        let slot = match (usage, var.space) {
            (Use::Image { sampler, float }, _) => {
                if let (
                    true,
                    &TypeInner::Image {
                        dim,
                        arrayed,
                        class: ImageClass::Depth { multi },
                    },
                ) = (float, self.type_of(global))
                {
                    let class = ImageClass::Sampled {
                        kind: ScalarKind::Float,
                        multi,
                    };
                    var.ty = self.ty(TypeInner::Image {
                        dim,
                        arrayed,
                        class,
                    });
                }
                Some(Slot::Texture(0, at, sampler.map(|s| self.at(s))))
            }
            (_, AddressSpace::Storage { .. }) => {
                let class = ImageClass::Sampled {
                    kind: ScalarKind::Uint,
                    multi: false,
                };
                let dim = ImageDimension::D2;
                var.space = AddressSpace::Handle;
                var.ty = self.ty(TypeInner::Image {
                    dim,
                    arrayed: false,
                    class,
                });
                Some(Slot::Storage(0, at))
            }
            (_, AddressSpace::Uniform) => Some(Slot::Uniform(0, at)),
            // GLSL has no samplers of their own, so a sampler here is never written.
            _ => None,
        };
        let made = self.declare(var, slot);
        self.globals.insert((global, usage), made);
        made
    }

    /// Adds a variable. A bound one gets a binding of its own, because GLSL names it by that.
    fn declare(&mut self, mut var: GlobalVariable, slot: Option<Slot>) -> Global {
        let binding = self.out.module.global_variables.len() as u32;
        let binding = ResourceBinding { group: 0, binding };
        var.binding = var.binding.map(|_| binding);
        if let Some(slot) = slot {
            self.out.slots.push((binding, slot));
        }
        self.out
            .module
            .global_variables
            .append(var, Span::UNDEFINED)
    }

    /// The image that a use through `sampler` reads. A size query or a load shares the unit of
    /// a sampler that the entry point already reads the image through.
    fn image(
        &mut self,
        image: Global,
        sampler: Option<Global>,
        load: bool,
    ) -> Result<Global, String> {
        if let TypeInner::Image {
            class: ImageClass::Storage { .. } | ImageClass::External,
            ..
        } = self.type_of(image)
        {
            return Err(refused(self.at(image), "storage or external texture"));
        }
        let compares = |s| matches!(self.type_of(s), TypeInner::Sampler { comparison: true });
        let depth = self.is_depth(image);
        let sampler = sampler.or_else(|| {
            let keys = self
                .entry
                .sampling_set
                .iter()
                .filter(|key| key.image == image);
            keys.map(|key| key.sampler)
                .filter(|s| !(depth && load && compares(*s)))
                .min()
        });
        let float = depth && !sampler.is_some_and(compares);
        Ok(self.global(image, Use::Image { sampler, float }))
    }

    /// The block of facts and a fact's place in it. Its length is known at the end.
    fn fact(&mut self, fact: Fact) -> (Global, u32) {
        let block = self.block.unwrap_or_else(|| {
            let var = GlobalVariable {
                name: None,
                space: AddressSpace::Uniform,
                binding: Some(ResourceBinding {
                    group: 0,
                    binding: 0,
                }),
                ty: self.ty(TypeInner::Scalar(U32)),
                init: None,
                memory_decorations: MemoryDecorations::empty(),
            };
            self.declare(var, Some(Slot::Facts(0)))
        });
        self.block = Some(block);
        let facts = &mut self.out.facts;
        let index = facts.iter().position(|f| *f == fact).unwrap_or(facts.len());
        if index == facts.len() {
            facts.push(fact);
        }
        (block, index as u32)
    }

    fn finish_facts(&mut self) {
        let Some(block) = self.block else { return };
        let base = self.ty(TypeInner::Vector {
            size: VectorSize::Quad,
            scalar: U32,
        });
        let rows = self.out.facts.len().div_ceil(4) as u32;
        let size = ArraySize::Constant(rows.try_into().expect("a block holds a fact"));
        let ty = self.ty(TypeInner::Array {
            base,
            size,
            stride: 16,
        });
        self.out.module.global_variables.get_mut(block).ty = ty;
    }

    fn function(
        &mut self,
        source: &Function,
        info: &FunctionInfo,
        passed: &[Option<Global>],
    ) -> Result<Function, String> {
        let mut out = source.clone();
        out.arguments.clear();
        out.expressions.clear();
        out.named_expressions.clear();
        let mut body = Body {
            all: self,
            out,
            arguments: vec![],
            values: vec![],
            made: vec![],
            info,
        };
        for (i, argument) in source.arguments.iter().enumerate() {
            let passed = passed.get(i).copied().flatten();
            body.arguments
                .push(passed.ok_or(body.out.arguments.len() as u32));
            if passed.is_none() {
                body.out.arguments.push(argument.clone());
            }
        }
        for (_, expression) in source.expressions.iter() {
            let first = body.out.expressions.len();
            let value = body.expression(expression)?;
            body.values.push(value);
            body.made.push(first..body.out.expressions.len());
        }
        for (handle, var) in source.local_variables.iter() {
            body.out.local_variables.get_mut(handle).init =
                var.init.map(|init| body.is(init)).transpose()?;
        }
        for (handle, name) in &source.named_expressions {
            if let Value::Is(value) = body.values[handle.index()] {
                body.out.named_expressions.insert(value, name.clone());
            }
        }
        body.out.body = body.block(&source.body)?;
        Ok(body.out)
    }
}

fn refused((group, binding): Place, what: &str) -> String {
    format!(
        "group {group} binding {binding} is a {what}, which the GLES target does not have; fix: bake this game for Vulkan only"
    )
}

/// The values that an expression reads, other than its texture and its sampler.
fn operands(expression: &mut Expression) -> Result<Vec<&mut Expr>, String> {
    use Expression as E;
    Ok(match expression {
        E::Literal(_)
        | E::Constant(_)
        | E::ZeroValue(_)
        | E::LocalVariable(_)
        | E::CallResult(_) => vec![],
        E::Compose { components, .. } => components.iter_mut().collect(),
        E::Access { base, index } => vec![base, index],
        E::AccessIndex { base: one, .. }
        | E::Splat { value: one, .. }
        | E::Swizzle { vector: one, .. }
        | E::Load { pointer: one }
        | E::Unary { expr: one, .. }
        | E::Derivative { expr: one, .. }
        | E::Relational { argument: one, .. }
        | E::As { expr: one, .. }
        | E::Bitcast { expr: one, .. } => vec![one],
        E::Binary { left, right, .. } => vec![left, right],
        E::Select {
            condition,
            accept,
            reject,
        } => vec![condition, accept, reject],
        E::Math {
            arg,
            arg1,
            arg2,
            arg3,
            ..
        } => [Some(arg), arg1.as_mut(), arg2.as_mut(), arg3.as_mut()]
            .into_iter()
            .flatten()
            .collect(),
        E::ImageSample {
            coordinate,
            array_index,
            offset,
            level,
            depth_ref,
            ..
        } => {
            let mut all = vec![coordinate];
            all.extend([array_index, offset, depth_ref].into_iter().flatten());
            match level {
                SampleLevel::Exact(one) | SampleLevel::Bias(one) => all.push(one),
                SampleLevel::Gradient { x, y } => all.extend([x, y]),
                SampleLevel::Auto | SampleLevel::Zero => (),
            }
            all
        }
        E::ImageLoad {
            coordinate,
            array_index,
            sample,
            level,
            ..
        } => {
            let mut all = vec![coordinate];
            all.extend([array_index, sample, level].into_iter().flatten());
            all
        }
        E::ImageQuery {
            query: ImageQuery::Size { level },
            ..
        } => level.iter_mut().collect(),
        E::ImageQuery { .. } => vec![],
        other => return Err(format!("the GLES target has no {other:?}")),
    })
}

/// One function being copied.
struct Body<'b, 'a> {
    all: &'b mut Lowering<'a>,
    out: Function,
    /// The resource that this copy was made for, or the argument's new index.
    arguments: Vec<Result<Global, u32>>,
    values: Vec<Value>,
    /// The new expressions that each source expression became.
    made: Vec<std::ops::Range<usize>>,
    info: &'b FunctionInfo,
}

impl Body<'_, '_> {
    fn push(&mut self, expression: Expression) -> Expr {
        self.out.expressions.append(expression, Span::UNDEFINED)
    }

    fn binary(&mut self, op: BinaryOperator, left: Expr, right: u32) -> Expr {
        let right = self.push(Expression::Literal(Literal::U32(right)));
        self.push(Expression::Binary { op, left, right })
    }

    fn is(&self, source: Expr) -> Result<Expr, String> {
        match self.values[source.index()] {
            Value::Is(value) => Ok(value),
            _ => Err(
                "a storage buffer or a texture is used as a value; fix: load what it holds".into(),
            ),
        }
    }

    fn resource(&self, source: Expr) -> Result<Global, String> {
        match self.values[source.index()] {
            Value::Resource(global) => Ok(global),
            _ => Err("a texture or a sampler is chosen when the shader runs; fix: name one".into()),
        }
    }

    fn root(&mut self, buffer: Global) -> Result<Value, String> {
        let var = &self.all.module.global_variables[buffer];
        Ok(match (self.all.type_of(buffer), var.space) {
            (TypeInner::Image { .. } | TypeInner::Sampler { .. }, _) => Value::Resource(buffer),
            (_, AddressSpace::Storage { access }) if access == StorageAccess::LOAD => {
                Value::Storage(
                    Words {
                        buffer,
                        index: None,
                        whole: true,
                        fixed: 0,
                    },
                    var.ty,
                )
            }
            (_, AddressSpace::Storage { .. }) => {
                return Err(refused(self.all.at(buffer), "writable storage buffer"));
            }
            _ => {
                let made = self.all.global(buffer, Use::Plain);
                Value::Is(self.push(Expression::GlobalVariable(made)))
            }
        })
    }

    fn expression(&mut self, source: &Expression) -> Result<Value, String> {
        use Expression as E;
        let storage = |body: &Self, at: Expr| match body.values[at.index()] {
            Value::Storage(words, ty) => Some((words, ty)),
            _ => None,
        };
        match *source {
            E::GlobalVariable(global) => return self.root(global),
            E::FunctionArgument(i) => {
                return match self.arguments[i as usize] {
                    Ok(global) => self.root(global),
                    Err(i) => Ok(Value::Is(self.push(E::FunctionArgument(i)))),
                };
            }
            E::Access { base, index } if let Some((words, ty)) = storage(self, base) => {
                return self.element_at(words, ty, index);
            }
            E::AccessIndex { base, index } if let Some((mut words, ty)) = storage(self, base) => {
                let (offset, ty) = match &self.all.out.module.types[ty].inner {
                    TypeInner::Struct { members, .. } => {
                        let member = &members[index as usize];
                        (member.offset / 4, member.ty)
                    }
                    _ => {
                        let (stride, ty) = self.element(ty)?;
                        (stride * index, ty)
                    }
                };
                words.fixed += offset;
                return Ok(Value::Storage(words, ty));
            }
            E::Load { pointer } if let Some((words, ty)) = storage(self, pointer) => {
                return self.load(words, ty).map(Value::Is);
            }
            E::ArrayLength(array) => {
                let (words, ty) =
                    storage(self, array).ok_or("an array's length outside a storage buffer")?;
                let (stride, _) = self.element(ty)?;
                let bytes = self.fact(Fact::Bytes(self.all.at(words.buffer)));
                let rest = self.binary(BinaryOperator::Subtract, bytes, words.fixed * 4);
                return Ok(Value::Is(self.binary(
                    BinaryOperator::Divide,
                    rest,
                    stride * 4,
                )));
            }
            E::ImageQuery {
                image,
                query: ImageQuery::NumLevels,
            } => {
                let image = self.all.at(self.resource(image)?);
                return Ok(Value::Is(self.fact(Fact::Levels(image))));
            }
            _ => (),
        }
        let mut made = source.clone();
        for operand in operands(&mut made)? {
            *operand = self.is(*operand)?;
        }
        // WGSL reads one number from a depth texture; the float texture gives four.
        let mut depth = false;
        match &mut made {
            E::ImageSample {
                image,
                sampler,
                gather,
                level,
                depth_ref,
                ..
            } => {
                let (from, through) = (self.resource(*image)?, self.resource(*sampler)?);
                let plain = self.all.is_depth(from) && depth_ref.is_none();
                depth = plain && gather.is_none();
                if let (true, SampleLevel::Exact(level)) = (plain, level) {
                    // WGSL counts a depth texture's levels in integers.
                    *level = self.push(E::As {
                        expr: *level,
                        target: Scalar::F32,
                    });
                }
                let from = self.all.image(from, Some(through), false)?;
                *image = self.push(E::GlobalVariable(from));
                let through = self.all.global(through, Use::Plain);
                *sampler = self.push(E::GlobalVariable(through));
            }
            E::ImageLoad { image, .. } => {
                let from = self.resource(*image)?;
                depth = self.all.is_depth(from);
                let from = self.all.image(from, None, true)?;
                *image = self.push(E::GlobalVariable(from));
            }
            E::ImageQuery { image, .. } => {
                let from = self.all.image(self.resource(*image)?, None, false)?;
                *image = self.push(E::GlobalVariable(from));
            }
            _ => (),
        }
        let base = self.push(made);
        Ok(Value::Is(match depth {
            true => self.push(E::AccessIndex { base, index: 0 }),
            false => base,
        }))
    }

    fn element_at(&mut self, mut words: Words, ty: Ty, index: Expr) -> Result<Value, String> {
        let kind = self.info[index]
            .ty
            .inner_with(&self.all.module.types)
            .scalar_kind();
        let (stride, ty) = self.element(ty)?;
        let mut index = self.is(index)?;
        if kind != Some(ScalarKind::Uint) {
            index = self.push(Expression::As {
                expr: index,
                target: U32,
            });
        }
        let right = self.binary(BinaryOperator::Multiply, index, stride);
        words.whole &= stride.is_multiple_of(4);
        words.index = Some(match words.index {
            None => right,
            Some(left) => self.push(Expression::Binary {
                op: BinaryOperator::Add,
                left,
                right,
            }),
        });
        Ok(Value::Storage(words, ty))
    }

    /// The words from one element to the next, and an element's type.
    fn element(&mut self, ty: Ty) -> Result<(u32, Ty), String> {
        Ok(match self.all.out.module.types[ty].inner {
            TypeInner::Array { stride, .. } if !stride.is_multiple_of(4) => {
                return Err(format!(
                    "a storage buffer holds {stride}-byte elements; fix: use f32, u32 or i32"
                ));
            }
            TypeInner::Array { base, stride, .. } => (stride / 4, base),
            TypeInner::Matrix { rows, scalar, .. } => {
                let stride = if rows == VectorSize::Bi { 2 } else { 4 };
                (
                    stride,
                    self.all.ty(TypeInner::Vector { size: rows, scalar }),
                )
            }
            TypeInner::Vector { scalar, .. } => (1, self.all.ty(TypeInner::Scalar(scalar))),
            ref other => return Err(format!("an element of {other:?} in a storage buffer")),
        })
    }

    /// Reads a value of a storage buffer, one texel for each scalar or vector.
    fn load(&mut self, at: Words, ty: Ty) -> Result<Expr, String> {
        let count = match &self.all.out.module.types[ty].inner {
            TypeInner::Scalar(scalar) | TypeInner::Vector { scalar, .. } if scalar.width != 4 => {
                return Err(format!(
                    "a storage buffer holds {}-byte numbers; fix: use f32, u32 or i32",
                    scalar.width
                ));
            }
            &TypeInner::Scalar(scalar) => return self.number(at, 1, scalar, ty),
            &TypeInner::Vector { size, scalar } => return self.number(at, size as u32, scalar, ty),
            TypeInner::Struct { members, .. } => {
                let members: Vec<_> = members.iter().map(|m| (m.offset / 4, m.ty)).collect();
                return self.compose(at, ty, members);
            }
            TypeInner::Matrix { columns, .. } => *columns as u32,
            TypeInner::Array {
                size: ArraySize::Constant(count),
                ..
            } => count.get(),
            other => return Err(format!("a load of {other:?} from a storage buffer")),
        };
        let (stride, part) = self.element(ty)?;
        self.compose(at, ty, (0..count).map(|i| (i * stride, part)).collect())
    }

    fn compose(&mut self, at: Words, ty: Ty, parts: Vec<(u32, Ty)>) -> Result<Expr, String> {
        let load = |(offset, part)| {
            self.load(
                Words {
                    fixed: at.fixed + offset,
                    ..at
                },
                part,
            )
        };
        let components = parts.into_iter().map(load).collect::<Result<_, _>>()?;
        Ok(self.push(Expression::Compose { ty, components }))
    }

    fn number(&mut self, at: Words, count: u32, scalar: Scalar, ty: Ty) -> Result<Expr, String> {
        use BinaryOperator as Op;
        let word = match at.index {
            None => self.push(Expression::Literal(Literal::U32(at.fixed))),
            Some(index) if at.fixed == 0 => index,
            Some(index) => self.binary(Op::Add, index, at.fixed),
        };
        let texel = self.binary(Op::ShiftRight, word, 2);
        let x = self.binary(Op::And, texel, STORAGE_ROW - 1);
        let y = self.binary(Op::ShiftRight, texel, STORAGE_ROW.ilog2());
        let pair = self.all.ty(PAIR);
        let coordinate = self.push(Expression::Compose {
            ty: pair,
            components: vec![x, y],
        });
        let buffer = self.all.global(at.buffer, Use::Plain);
        let image = self.push(Expression::GlobalVariable(buffer));
        let level = Some(self.push(Expression::Literal(Literal::I32(0))));
        let base = self.push(Expression::ImageLoad {
            image,
            coordinate,
            array_index: None,
            sample: None,
            level,
        });
        let first = at.fixed % 4;
        let part = |i| SwizzleComponent::XYZW[((first + i) % 4) as usize];
        let expr = match (count, at.whole) {
            (4, _) => base,
            (1, true) => self.push(Expression::AccessIndex { base, index: first }),
            (3, _) | (_, true) => {
                let size = if count == 2 {
                    VectorSize::Bi
                } else {
                    VectorSize::Tri
                };
                let pattern = [part(0), part(1), part(2), part(3)];
                self.push(Expression::Swizzle {
                    size,
                    vector: base,
                    pattern,
                })
            }
            // Only a scalar or a pair can start inside a texel at a place known when it runs.
            _ => {
                let index = self.binary(Op::And, word, 3);
                let x = self.push(Expression::Access { base, index });
                if count == 1 {
                    x
                } else {
                    let index = self.binary(Op::Add, index, 1);
                    let y = self.push(Expression::Access { base, index });
                    self.push(Expression::Compose {
                        ty: pair,
                        components: vec![x, y],
                    })
                }
            }
        };
        Ok(match scalar == U32 {
            true => expr,
            false => self.push(Expression::Bitcast { expr, ty }),
        })
    }

    fn fact(&mut self, fact: Fact) -> Expr {
        let (block, at) = self.all.fact(fact);
        let mut base = self.push(Expression::GlobalVariable(block));
        for index in [at / 4, at % 4] {
            base = self.push(Expression::AccessIndex { base, index });
        }
        self.push(Expression::Load { pointer: base })
    }

    /// The copy of `function` made for the resources among `arguments`, and the other arguments.
    fn call(
        &mut self,
        function: Handle<Function>,
        arguments: &[Expr],
    ) -> Result<(Handle<Function>, Vec<Expr>), String> {
        let (mut passed, mut kept) = (vec![], vec![]);
        for argument in arguments {
            passed.push(match self.values[argument.index()] {
                Value::Is(value) => {
                    kept.push(value);
                    None
                }
                Value::Resource(global) => Some(global),
                Value::Storage(Words { buffer, .. }, ty) if ty == self.all.module.global_variables[buffer].ty => {
                    Some(buffer)
                }
                Value::Storage(..) => {
                    return Err("a pointer into a storage buffer is passed to a function; fix: pass the buffer and an index".into());
                }
            });
        }
        let key = (function, passed);
        if let Some(copy) = self.all.copies.get(&key) {
            return Ok((*copy, kept));
        }
        let (module, info) = (self.all.module, self.all.info);
        let copy = self
            .all
            .function(&module.functions[function], &info[function], &key.1)?;
        let copy = self.all.out.module.functions.append(copy, Span::UNDEFINED);
        self.all.copies.insert(key, copy);
        Ok((copy, kept))
    }

    fn block(&mut self, source: &Block) -> Result<Block, String> {
        use Statement as S;
        let mut out = Block::new();
        for statement in source.iter() {
            let mut made = statement.clone();
            match &mut made {
                S::Emit(range) => {
                    for source in range.clone() {
                        self.emit(source, &mut out);
                    }
                    continue;
                }
                S::Block(block) => *block = self.block(block)?,
                S::If {
                    condition,
                    accept,
                    reject,
                } => {
                    *condition = self.is(*condition)?;
                    *accept = self.block(accept)?;
                    *reject = self.block(reject)?;
                }
                S::Switch { selector, cases } => {
                    *selector = self.is(*selector)?;
                    for case in cases {
                        case.body = self.block(&case.body)?;
                    }
                }
                S::Loop {
                    body,
                    continuing,
                    break_if,
                } => {
                    *body = self.block(body)?;
                    *continuing = self.block(continuing)?;
                    *break_if = break_if.map(|end| self.is(end)).transpose()?;
                }
                S::Return { value } => *value = value.map(|value| self.is(value)).transpose()?,
                S::Store { pointer, value } => {
                    (*pointer, *value) = (self.is(*pointer)?, self.is(*value)?)
                }
                S::Call {
                    function,
                    arguments,
                    result,
                } => {
                    (*function, *arguments) = self.call(*function, arguments)?;
                    if let Some(result) = result {
                        *result = self.is(*result)?;
                        *self.out.expressions.get_mut(*result) = Expression::CallResult(*function);
                    }
                }
                S::Break | S::Continue | S::Kill => (),
                other => return Err(format!("the GLES target has no {other:?}")),
            }
            out.push(made, Span::UNDEFINED);
        }
        Ok(out)
    }

    /// Emits what `source` became, without the parts that a function has in scope from its start.
    fn emit(&self, source: Expr, out: &mut Block) {
        let made = self.made[source.index()].clone();
        for (handle, expression) in self
            .out
            .expressions
            .iter()
            .skip(made.start)
            .take(made.len())
        {
            if !expression.needs_pre_emit() {
                out.push(
                    Statement::Emit(Range::new_from_bounds(handle, handle)),
                    Span::UNDEFINED,
                );
            }
        }
    }
}
