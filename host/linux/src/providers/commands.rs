//! Commands that an action sends to a mounted GTK child (LLP 1231.000 D29).
use super::*;
use exact_engine_api::{CallFailure, CallFailureKind};

pub(super) struct Method {
    pub tag: String,
    pub name: String,
    pub fields: Vec<String>,
    /// The type of the answer. A command without one ends when it is sent.
    pub result: Option<Shape>,
}

impl Method {
    pub fn link(
        schema: &ModuleSchema,
        view: &str,
        name: &str,
        substitution: &str,
        result: impl FnOnce() -> Result<Shape, String>,
    ) -> Result<Self, String> {
        let tag = exact_module_schema::local::view_tag(&schema.package_id, view);
        let metadata: Json = serde_json::from_str(substitution).map_err(|e| e.to_string())?;
        let method = schema
            .views
            .iter()
            .find(|v| v.name == view)
            .and_then(|v| v.commands.iter().find(|c| c.name == name))
            .filter(|c| c.replay == exact_module_schema::ViewReplayPolicy::Once)
            .ok_or_else(|| format!("undeclared Linux command {view}.{name}"))?;
        if metadata["viewCommand"] != serde_json::json!({"tag":tag,"command":name,"replay":"once"})
        {
            return Err(format!("mismatched Linux command {view}.{name}"));
        }
        let mut fields = method
            .args
            .iter()
            .map(|f| f.name.clone())
            .collect::<Vec<_>>();
        fields.push("target".into());
        fields.sort();
        Ok(Self {
            tag,
            name: name.into(),
            fields,
            result: method.answers().then(result).transpose()?,
        })
    }
}

pub(crate) struct Address {
    tag: String,
    pub id: String,
}

/// The worker can name a mounted child without owning it or keeping it alive.
#[derive(Default, Clone)]
pub(crate) struct Mounts(Arc<Mutex<Vec<std::sync::Weak<Address>>>>);

impl Mounts {
    pub fn register(&self, tag: &str, id: &str) -> Arc<Address> {
        let address = Arc::new(Address {
            tag: tag.into(),
            id: id.into(),
        });
        let mut mounts = self.0.lock().unwrap();
        mounts.retain(|item| item.strong_count() > 0);
        mounts.push(Arc::downgrade(&address));
        address
    }

    pub fn unique(&self, tag: &str, id: &str) -> Option<std::sync::Weak<Address>> {
        let mounts = self.0.lock().unwrap();
        let mut matching = mounts
            .iter()
            .filter_map(std::sync::Weak::upgrade)
            .filter(|a| a.tag == tag && a.id == id);
        let first = matching.next()?;
        matching.next().is_none().then(|| Arc::downgrade(&first))
    }
}

pub struct ViewCommand {
    pub(super) owner: std::sync::Weak<()>,
    pub(super) address: std::sync::Weak<Address>,
    pub(crate) name: String,
    pub(crate) fields: Fields,
    pub(super) result: Option<Shape>,
    pub(super) answer: Option<Answer>,
}

/// No single visible view has the ID, or the view left before its command arrived.
pub(super) fn target_gone() -> CallFailure {
    CallFailure::with_source_code(
        CallFailureKind::Unavailable,
        "View command target is gone",
        Some("targetGone".into()),
    )
}

impl ViewCommand {
    /// Keep the caller's answer until the view gives it. Returns that of a command without one.
    pub(crate) fn hold(&mut self, answer: Answer) -> Option<Answer> {
        if self.result.is_none() {
            return Some(answer);
        }
        self.answer = Some(answer);
        None
    }

    pub(crate) fn answers(&self) -> bool {
        self.result.is_some()
    }

    pub(crate) fn finish(&mut self, result: Result<Json, String>) {
        if let (Some(answer), Some(shape)) = (self.answer.take(), &self.result) {
            answer.give(result.and_then(|value| from_json(&value, shape)));
        }
    }

    pub(crate) fn targets(&self, mounted: &Arc<Address>) -> bool {
        self.owner.upgrade().is_some() && self.address.ptr_eq(&Arc::downgrade(mounted))
    }
}

/// A command that no view took still answers its caller.
impl Drop for ViewCommand {
    fn drop(&mut self) {
        if let Some(answer) = self.answer.take() {
            answer.complete(Err(target_gone()));
        }
    }
}
