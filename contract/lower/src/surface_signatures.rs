//! Checked surface argument types for a host's build.

use crate::theme::ThemeEntry;
use crate::{edits, LowerError, Lowerer};
use contract_syntax::{Expr, Span};
use contract_types::{Scope, Shapes, Ty};
use exact_kernel_style::style::theme;
use exact_kernel_style::{Color, ColorValue, COLOR_ROLES};
use exact_plan::{SurfaceArgsId, SurfacesId};

/// A surface argument's checked type at the drawing boundary.
/// Record fields are expanded in declaration order where the boundary admits them.
#[derive(Clone, Debug, PartialEq, Eq)]
pub enum SurfaceType {
    /// A number.
    Number,
    /// A string.
    String,
    /// A finite vocabulary of strings.
    Enum(Vec<String>),
    /// A colour that `color(…)` names.
    Color,
    /// A boolean.
    Bool,
    /// The result of a procedure.
    Unit,
    /// A value that may be absent.
    Option,
    /// A list's element type.
    List(Box<Self>),
    /// Field names and types in declaration order.
    Record(Vec<(String, Self)>),
    /// A record held within a record field.
    NestedRecord,
    /// A list held within another list or a record.
    NestedList,
    /// An action reference.
    Action,
    /// An unresolved element type, such as the item of an untyped empty list.
    Unknown,
}

#[derive(Clone, Copy)]
enum Position {
    Argument,
    Item,
    Field,
}

impl SurfaceType {
    /// What a refusal calls the type. It is empty for an unknown one.
    pub fn word(&self) -> &'static str {
        match self {
            Self::Number => "number",
            Self::String | Self::Enum(_) => "string",
            Self::Color => "color",
            Self::Bool => "boolean",
            Self::Option => "value that may be absent",
            Self::List(_) | Self::NestedList => "list",
            Self::Record(_) | Self::NestedRecord => "record",
            Self::Unit | Self::Action => "unit",
            Self::Unknown => "",
        }
    }

    fn checked(ty: &Ty, shapes: &Shapes, position: Position) -> Self {
        match ty {
            Ty::Number | Ty::Id(_, contract_syntax::IdCarrier::Number) => Self::Number,
            Ty::String | Ty::Id(_, contract_syntax::IdCarrier::String) => Self::String,
            Ty::Enum(words) => Self::Enum(words.clone()),
            Ty::TaggedEnum(_) if matches!(position, Position::Field) => Self::NestedRecord,
            Ty::TaggedEnum(name) => Self::Record(
                shapes
                    .enum_record_fields(name)
                    .unwrap_or_default()
                    .iter()
                    .map(|(field, ty)| (field.clone(), Self::checked(ty, shapes, Position::Field)))
                    .collect(),
            ),
            Ty::Bool => Self::Bool,
            Ty::Unit => Self::Unit,
            Ty::Option(_) => Self::Option,
            Ty::List(item) | Ty::BoundedList(item, _) if matches!(position, Position::Argument) => {
                Self::List(Box::new(Self::checked(item, shapes, Position::Item)))
            }
            Ty::List(_) | Ty::BoundedList(..) => Self::NestedList,
            Ty::Record(_) if matches!(position, Position::Field) => Self::NestedRecord,
            Ty::Record(name) => Self::Record(
                shapes.map[name]
                    .iter()
                    .map(|(field, ty)| (field.clone(), Self::checked(ty, shapes, Position::Field)))
                    .collect(),
            ),
            Ty::Action(_) => Self::Action,
            Ty::Unknown => Self::Unknown,
        }
    }
}

impl Lowerer<'_> {
    pub(crate) fn surface(
        &mut self,
        value: &Expr,
        scope: &Scope,
        locals: u16,
        span: Span,
        instance: Option<u32>,
    ) -> Result<SurfacesId, LowerError> {
        let (name, args): (&str, &[Expr]) = match value {
            Expr::Ident(n, _) => (n, &[]),
            Expr::Call(n, args, _) => (n, args),
            _ => return crate::err("lower-surface", "a surface is a name or `name(args)`", span),
        };
        let sites = self.sites.as_ref();
        let sites = sites.filter(|sites| sites.surface_signatures.is_some());
        let checked = sites
            .and(instance)
            .and_then(|instance| self.types.components[0].surface_arguments(instance, span))
            .filter(|checked| checked.len() == args.len());
        if checked.is_none() && sites.is_some_and(|sites| sites.needs_signatures) {
            return Err(LowerError {
                id: "lower-surface-signature",
                message: format!(
                    "Drawer {name}: place the call on a canvas with a checked argument signature"
                ),
                span,
            });
        }
        let mut signature: Option<Vec<_>> = checked.map(|checked| {
            checked
                .iter()
                .map(|ty| SurfaceType::checked(ty, &self.types.shapes, Position::Argument))
                .collect()
        });
        let mut codes = Vec::with_capacity(args.len());
        let mut colours = Vec::new();
        for (index, arg) in args.iter().enumerate() {
            let (name, value) = match arg {
                Expr::NamedArg(name, value, _) => (name.as_str(), value.as_ref()),
                _ => ("", arg),
            };
            let colour = contract_types::surface_color(value, &self.types.shapes);
            let code = if let Some(colour) = colour {
                let (text, span) = colour.map_err(|e| LowerError {
                    id: e.id,
                    message: e.message,
                    span: e.span,
                })?;
                if let Some(signature) = &mut signature {
                    signature[index] = SurfaceType::Color;
                }
                colours.push(index as u32);
                self.expr_code(
                    &Expr::Str(canonical(&self.theme, text, span)?, span),
                    scope,
                    locals,
                )?
            } else {
                self.expr_code(value, scope, locals)?
            };
            codes.push((name, code));
        }
        let id = self.b.surface(name, &codes);
        let start = self.b.plan().surface(id).args.start;
        for index in colours {
            self.b.surface_color(SurfaceArgsId(start + index));
        }
        if let Some(signature) = signature {
            self.sites
                .as_mut()
                .unwrap()
                .surface_signatures
                .as_mut()
                .unwrap()
                .insert(id.0, signature);
        }
        Ok(id)
    }
}

/// The text that the plan holds for `color("text")`: a token's name or a role's as it is declared,
/// and any other colour as sRGB hex, one or a `light-dark()` pair. A token with one value outside
/// sRGB is hex too, and so is such a colour of a role, since a running app reads no other CSS colour.
fn canonical(design: &[ThemeEntry], text: &str, span: Span) -> Result<String, LowerError> {
    let text = text.trim();
    let (value, read) = theme::recorded(|| {
        ColorValue::parse_light_dark(text).or_else(|| Color::parse(text).map(ColorValue::Fixed))
    });
    let hex = |c: Color| format!("#{:08x}", c.0);
    let srgb = |value: ColorValue| match value.fallback() {
        ColorValue::LightDark(a, b) => format!("light-dark({}, {})", hex(a), hex(b)),
        one => hex(one.resolve(false)),
    };
    let varies = |e: &ThemeEntry| !e.slices.is_empty() || !e.open.is_empty();
    // The bound theme leaves out the design's `AccentColor`, which the nearest `accent-color` precedes.
    if let Some(ColorValue::Role(id)) = value {
        let role = edits::spelled(&COLOR_ROLES[usize::from(id)]);
        let own = design
            .iter()
            .find(|e| e.role.as_deref() == Some(&role) && !varies(e));
        let own = own.and_then(|e| ColorValue::parse_light_dark(&e.value));
        if let Some(own @ ColorValue::Wide(_)) = own {
            return Ok(format!("{role}={}", srgb(own)));
        }
    }
    if let Some(name) = read.first().filter(|_| value.is_some()) {
        let named = |e: &&ThemeEntry| *e.name == **name || e.role.as_deref() == Some(name);
        let wide = matches!(value, Some(ColorValue::Wide(_)));
        if !wide || design.iter().find(named).is_none_or(varies) {
            return Ok(name.to_string());
        }
    }
    match value {
        Some(ColorValue::Role(id)) => Ok(edits::spelled(&COLOR_ROLES[usize::from(id)])),
        Some(value @ (ColorValue::Fixed(_) | ColorValue::LightDark(..) | ColorValue::Wide(_))) => {
            Ok(srgb(value))
        }
        _ => {
            let mut names = theme::colours();
            names.extend(COLOR_ROLES.iter().map(edits::spelled));
            let near = contract_syntax::suggestion(text, names.iter().map(String::as_str));
            let near = near.map_or(String::new(), |near| format!(". Did you mean `{near}`?"));
            Err(LowerError {
                id: "forma-unknown-token",
                message: format!(
                    "`color(\"{text}\")`: `{text}` is no colour token of this app's design, no role and no fixed CSS colour{near}"
                ),
                span,
            })
        }
    }
}
