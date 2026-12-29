//! The canvases of `@exact/shader` in an app's plan (LLP 1181). The web and the Android build
//! share this reading of a canvas's WGSL and the check of its arguments.
use exact_core_eval::{lower, run, Scope, Step, Trap};
use exact_filesystem::Directory;
use exact_gpu_bake::canvas::{fragment, ARGUMENTS, BUILT_INS};
use exact_plan::{ArmsId, Code, NodesId, NodesRow, Plan, RegionKind, SlotsId, SurfacesId, Value};
use exact_plan_analysis::surface_record::{shader_number, surface_name, SOURCE};
use serde_json::{json, Map};
use std::collections::BTreeMap;
use std::path::Path;

pub use exact_gpu_bake::canvas::{Fragment, Member};
#[cfg(feature = "vulkan")]
pub use exact_gpu_bake::SpirvValidator;

pub const ONE_PLACE: &str = "a bundled surface name needs one canvas outside a repeated region";
/// What to do about a refusal of [`Canvas::read`].
pub const FIX: &str =
    "Give the shader one @fragment entry, and pass each member of its uniform struct by name";

/// One canvas, its shader and its arguments.
pub struct Canvas {
    /// The path of the WGSL file in the app.
    pub src: String,
    pub wgsl: String,
    pub shader: Fragment,
    pub alpha: String,
    /// The arguments that the build knows, without `src` and `alphaMode`.
    pub values: Map<String, serde_json::Value>,
    /// The arguments that the app computes.
    pub live: Vec<(String, Code)>,
}

impl Canvas {
    /// Reads a canvas's WGSL and holds its arguments to what that declares.
    pub fn read(plan: &Plan, surface: SurfacesId, app: &Path) -> Result<Self, String> {
        let mut values = Map::new();
        let mut live = Vec::new();
        for id in plan.surface(surface).args.iter() {
            let arg = plan.surface_arg(id);
            let name = plan.str(arg.name).to_owned();
            match constant(plan, arg.expr) {
                Some(known) => {
                    values.insert(name, value(&known));
                }
                None => live.push((name, arg.expr)),
            }
        }
        let mut text = |name| match values.remove(name) {
            Some(serde_json::Value::String(text)) => Some(text),
            _ => None,
        };
        let src = text("src").unwrap_or_default();
        let alpha = text("alphaMode").unwrap_or_else(|| "opaque".into());
        let wgsl = file(app, &src).map_err(|why| format!("{src}: {why}"))?;
        let wgsl = String::from_utf8(wgsl).map_err(|_| format!("{src} is not UTF-8 text"))?;
        let shader =
            fragment(&wgsl).map_err(|e| format!("{src}:{}:{}: {}", e.line, e.column, e.message))?;
        check(&shader, &src, &values, &live)?;
        Ok(Self {
            src,
            wgsl,
            shader,
            alpha,
            values,
            live,
        })
    }
}

/// Whether a resource reads the state of `name`, which more than one mounted canvas can have.
/// A build then refuses the canvas with [`ONE_PLACE`].
pub fn read_from_two_places(plan: &Plan, site: usize, name: &str) -> bool {
    let named =
        |node: &NodesRow| (node.surface).is_some_and(|id| plan.str(plan.surface(id).name) == name);
    plan.resources
        .iter()
        .any(|row| plan.str(row.source) == SOURCE && surface_name(plan, row) == Some(name))
        && (repeated(plan, plan.node(NodesId(site as u32)).arm)
            || plan.nodes.iter().filter(|node| named(node)).count() > 1)
}

fn repeated(plan: &Plan, mut arm: Option<ArmsId>) -> bool {
    while let Some(id) = arm {
        let region = plan.region(plan.arm(id).region);
        if region.kind == RegionKind::Each {
            return true;
        }
        arm = region.arm;
    }
    false
}

/// The value of an expression that reads only literals and other such derived values.
fn constant(plan: &Plan, code: Code) -> Option<Value> {
    let steps = lower(plan.code(code)).ok()?;
    let mut scope = Constants {
        plan,
        depth: 0,
        values: BTreeMap::new(),
    };
    run(&steps, plan, &mut scope).ok()
}

/// A read of anything that can change traps, and so its expression is no constant.
struct Constants<'a> {
    plan: &'a Plan,
    depth: usize,
    values: BTreeMap<u32, Value>,
}
impl Scope for Constants<'_> {
    fn slot(&mut self, _: SlotsId, pc: usize) -> Result<Value, Trap> {
        Err(Trap::Malformed { pc })
    }
    fn derive(&mut self, index: u32, pc: usize) -> Result<Value, Trap> {
        if let Some(value) = self.values.get(&index) {
            return Ok(value.clone());
        }
        let derive = self.plan.derives.get(index as usize);
        let derive = derive.ok_or(Trap::Malformed { pc })?;
        if self.depth >= 64 {
            return Err(Trap::CallDepth { pc });
        }
        let steps = lower(self.plan.code(derive.body)).map_err(|_| Trap::Malformed { pc })?;
        self.depth += 1;
        let value = run(&steps, self.plan, self);
        self.depth -= 1;
        let value = value?;
        self.values.insert(index, value.clone());
        Ok(value)
    }
    fn executable(&self, _: u32) -> Option<std::rc::Rc<[Step]>> {
        None
    }
    fn cut(&self, _: Option<u32>) -> Option<u16> {
        Some(0)
    }
}

fn file(app: &Path, src: &str) -> Result<Vec<u8>, String> {
    let root = Directory::root(app.to_str().ok_or("the app's path is not UTF-8")?, false);
    root.and_then(|root| root.parent(src, false))
        .and_then(|(parent, leaf)| parent.read(&leaf))
        .map_err(|e| e.to_string())
}

/// A value no argument takes is null, which `check` refuses.
fn value(value: &Value) -> serde_json::Value {
    match value {
        Value::Number(n) => json!(n),
        Value::List(items) => items.iter().map(self::value).collect(),
        value => value.as_str().into(),
    }
}

/// Hold the arguments to the canvas's own ranges and the members the shader declares.
fn check(
    shader: &Fragment,
    src: &str,
    values: &Map<String, serde_json::Value>,
    live: &[(String, Code)],
) -> Result<(), String> {
    for (name, value) in values {
        shader_number(name, value.as_f64())?;
    }
    let given = || values.keys().chain(live.iter().map(|(name, _)| name));
    for name in given().filter(|name| !ARGUMENTS.contains(&name.as_str())) {
        let Some(member) = shader.members.iter().find(|m| m.name == *name) else {
            let members: Vec<_> = shader.members.iter().map(|m| m.name.as_str()).collect();
            return Err(format!(
                "{src} has no uniform `{name}`; its uniforms are: {}",
                members.join(", ")
            ));
        };
        if BUILT_INS.iter().any(|(built_in, _)| built_in == name) {
            return Err(format!("`{name}` is filled in by the canvas: remove it"));
        }
        if let Some(value) = values.get(name) {
            holds(member.kind, value)
                .map_err(|why| format!("`{name}: {}` takes {why}", member.kind))?;
        }
    }
    let missing = shader.members.iter().find(|m| {
        !BUILT_INS.iter().any(|(name, _)| *name == m.name) && !given().any(|name| *name == m.name)
    });
    match missing {
        Some(m) => Err(format!(
            "{src} declares the uniform `{0}`: write `{0}=…` beside `src`",
            m.name
        )),
        None => Ok(()),
    }
}

fn holds(kind: &str, value: &serde_json::Value) -> Result<(), String> {
    let float = |v: &serde_json::Value| v.as_f64().is_some_and(|n| (n as f32).is_finite());
    let whole = |min: f64, max: f64| {
        value
            .as_f64()
            .is_some_and(|n| n.fract() == 0. && (min..=max).contains(&n))
    };
    let (holds, expected) = match kind {
        "f32" => (float(value), "a number"),
        "i32" => (
            whole(i32::MIN.into(), i32::MAX.into()),
            "a whole number from -2147483648 to 2147483647",
        ),
        "u32" => (
            whole(0., u32::MAX.into()),
            "a whole number from 0 to 4294967295",
        ),
        vector => {
            let count = usize::from(vector.as_bytes()[3] - b'0');
            let list = value.as_array().filter(|list| list.len() == count);
            return list
                .is_some_and(|list| list.iter().all(float))
                .then_some(())
                .ok_or_else(|| format!("a list of {count} numbers"));
        }
    };
    holds.then_some(()).ok_or_else(|| expected.into())
}
