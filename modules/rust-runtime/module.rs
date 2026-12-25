//! What a phone gives an app's Rust provider (LLP 1172.008.003 D3). The build compiles this file
//! into the provider's own crate, whose lock belongs to the app, so it uses only `std`.
use std::{
    collections::BTreeMap,
    ops::{Index, IndexMut},
    panic::{catch_unwind, AssertUnwindSafe},
    path::Path,
    sync::atomic::{AtomicBool, Ordering},
};

pub struct Context<'a> {
    data_dir: &'a Path,
    cancelled: &'a AtomicBool,
}

impl<'a> Context<'a> {
    pub(super) fn new(data_dir: &'a Path, cancelled: &'a AtomicBool) -> Self {
        Self {
            data_dir,
            cancelled,
        }
    }

    /// The package owns this directory. Merely resolving the path creates no files.
    pub fn data_dir(&self) -> Result<&Path, String> {
        Ok(self.data_dir)
    }

    pub fn cancelled(&self) -> bool {
        self.cancelled.load(Ordering::Acquire)
    }
}

#[derive(Clone, Debug, PartialEq)]
pub enum Json {
    Null,
    Bool(bool),
    Number(f64),
    String(String),
    /// JSON has the value itself or null. The encoding of the plan tells an absent value from `()`.
    Option(Option<Box<Json>>),
    List(Vec<Json>),
    Object(Fields),
}

pub type Fields = BTreeMap<String, Json>;

/// The generated adapter converts fields to the provider's own argument type.
pub trait Service: Send {
    fn invoke(
        &mut self,
        context: &Context,
        operation: &str,
        fields: &Fields,
    ) -> Result<Json, String>;
}

/// One session's provider. The first call makes it.
#[derive(Default)]
pub struct Module<P> {
    provider: Option<P>,
    retired: bool,
}

impl<P: Service + Default> Module<P> {
    /// A panic fails this call and every later one. `fields` is empty when they cannot be read.
    pub fn call(
        &mut self,
        context: &Context,
        operation: &str,
        fields: Option<Fields>,
    ) -> Result<Json, String> {
        if self.retired || context.cancelled() {
            return Err("provider retired".into());
        }
        let provider = &mut self.provider;
        let call = AssertUnwindSafe(|| {
            let fields = fields.ok_or("invalid module arguments")?;
            let provider = provider.get_or_insert_with(P::default);
            provider.invoke(context, operation, &fields)
        });
        catch_unwind(call).unwrap_or_else(|_| {
            self.retired = true;
            Err("provider panicked".into())
        })
    }
}

impl Json {
    pub fn as_bool(&self) -> Option<bool> {
        match self {
            Json::Bool(value) => Some(*value),
            _ => None,
        }
    }

    pub fn as_f64(&self) -> Option<f64> {
        match self {
            Json::Number(value) => Some(*value),
            _ => None,
        }
    }

    pub fn as_str(&self) -> Option<&str> {
        match self {
            Json::String(value) => Some(value),
            _ => None,
        }
    }
}

impl From<()> for Json {
    fn from((): ()) -> Self {
        Json::Null
    }
}

impl From<bool> for Json {
    fn from(value: bool) -> Self {
        Json::Bool(value)
    }
}

impl From<f64> for Json {
    fn from(value: f64) -> Self {
        Json::Number(value)
    }
}

impl From<String> for Json {
    fn from(value: String) -> Self {
        Json::String(value)
    }
}

impl<T: Into<Json>> From<Option<T>> for Json {
    fn from(value: Option<T>) -> Self {
        Json::Option(value.map(|value| Box::new(value.into())))
    }
}

impl<T: Into<Json>> From<Vec<T>> for Json {
    fn from(items: Vec<T>) -> Self {
        Json::List(items.into_iter().map(Into::into).collect())
    }
}

impl Index<&str> for Json {
    type Output = Json;

    fn index(&self, name: &str) -> &Json {
        match self {
            Json::Object(fields) => fields.get(name).unwrap_or(&Json::Null),
            _ => &Json::Null,
        }
    }
}

impl IndexMut<&str> for Json {
    fn index_mut(&mut self, name: &str) -> &mut Json {
        if !matches!(self, Json::Object(_)) {
            *self = Json::Object(Fields::new());
        }
        match self {
            Json::Object(fields) => fields.entry(name.to_owned()).or_insert(Json::Null),
            _ => unreachable!(),
        }
    }
}
