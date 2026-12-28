//! Contacts that a person chooses in the system's picker (LLP 1209.003 D1).
//! The names are those of the Contact Picker API: <https://w3c.github.io/contact-picker/>.
#![forbid(unsafe_code)]

pub use exact_module_schema::local::contacts::*;
use exact_module_schema::*;

pub const ANDROID_SOURCE: &str = include_str!("../android/Contacts.kt");
pub const KOTLIN_PACKAGE: &str = "exact.modules.exact_contacts";

fn list(item: TypeRef) -> TypeRef {
    TypeRef::List {
        item: Box::new(item),
        max_len: None,
    }
}

fn named(name: &str) -> TypeRef {
    TypeRef::Named { name: name.into() }
}

fn field(name: &str, ty: TypeRef, optional: bool, doc: &str) -> FieldDecl {
    FieldDecl {
        name: name.into(),
        ty,
        optional,
        doc: doc.into(),
    }
}

pub fn schema() -> ModuleSchema {
    let mut supported = Vec::new();
    let mut contributions = Vec::new();
    let targets = Target::ALL
        .into_iter()
        .map(|target| {
            let adapter = match target {
                Target::Ios => Some(("CNContactPickerViewController", "swift/Contacts.swift")),
                Target::Android => Some(("ACTION_PICK_CONTACTS", "android/Contacts.kt")),
                Target::Web => Some(("ContactsManager", "web/contacts.mjs")),
                Target::Macos | Target::Linux | Target::Windows | Target::Tvos => None,
            };
            if let Some((_, path)) = adapter {
                supported.push(target);
                contributions.push(BundleContribution::AdapterSources {
                    target,
                    paths: vec![path.into()],
                });
            }
            TargetSupport {
                target,
                supported: adapter.is_some(),
                min_os: None,
                refusal_reason: adapter
                    .is_none()
                    .then(|| "Let the person type the address or number instead.".into()),
                binding: adapter.map(|(binding, _)| binding.into()),
                predicates: vec![],
                receipt_class: ReceiptClass::Attended,
            }
        })
        .collect();
    let part = || TypeRef::String {
        max_bytes: Some(4096),
    };
    let text = || list(part());
    ModuleSchema {
        package_id: PACKAGE_ID.into(),
        kind: ModuleKind::FirstParty,
        version: env!("CARGO_PKG_VERSION").into(),
        doc: "Let a person choose contacts in the system's picker.".into(),
        allowed_profiles: vec![],
        coordinators: vec![],
        shapes: vec![
            ShapeDecl {
                name: "ContactAddress".into(),
                fields: vec![
                    field("addressLine", text(), false, "The street, one line each."),
                    field(
                        "dependentLocality",
                        part(),
                        false,
                        "A district of the city.",
                    ),
                    field("city", part(), false, "The city."),
                    field("region", part(), false, "The state or province."),
                    field("postalCode", part(), false, "The postal code."),
                    field(
                        "country",
                        part(),
                        false,
                        "The ISO 3166-1 code, or the name as written.",
                    ),
                ],
                doc: "A postal address. A part that the contact does not have is empty.".into(),
            },
            ShapeDecl {
                name: "ContactInfo".into(),
                fields: vec![
                    field("name", text(), false, "Display names."),
                    field("email", text(), false, "Email addresses."),
                    field("tel", text(), false, "Telephone numbers as written."),
                    field(
                        "address",
                        list(named("ContactAddress")),
                        false,
                        "Postal addresses.",
                    ),
                ],
                doc: "The requested properties of one contact. The others are empty.".into(),
            },
        ],
        enums: vec![EnumDecl {
            name: "ContactProperty".into(),
            members: vec![
                "name".into(),
                "email".into(),
                "tel".into(),
                "address".into(),
            ],
            doc: "What the app receives of each contact.".into(),
        }],
        slices: vec![SliceDecl {
            name: CORE.into(),
            link_unit: "exact_pkg_contacts_core".into(),
            shared_rust_core: None,
            host_services: vec![],
            grants: vec![],
            contributions,
            required_config_keys: vec![],
            doc: "Choose contacts without access to the others.".into(),
        }],
        providers: vec![ProviderDecl {
            name: "default".into(),
            default_for_targets: supported,
            targets,
            contributions: vec![],
            required_config_keys: vec![],
        }],
        operations: vec![OperationDecl {
            name: SELECT.into(),
            slice: CORE.into(),
            affinity: ExecutionAffinity::Main,
            sync_from_owner: false,
            read_only: false,
            args: vec![
                field(
                    "properties",
                    list(named("ContactProperty")),
                    false,
                    "At least one property.",
                ),
                field(
                    "multiple",
                    TypeRef::Bool,
                    true,
                    "Let the person choose several contacts.",
                ),
            ],
            result: list(named("ContactInfo")),
            errors: vec![
                "InvalidArgument".into(),
                "Busy".into(),
                "Unavailable".into(),
                "Cancelled".into(),
            ],
            resources: vec![ResourceKey::new(PACKAGE_ID, "picker")],
            coordinators: vec![],
            contention: ContentionPolicy::Busy,
            retain_lease_across_callbacks: false,
            callbacks: vec![],
            durable: None,
            grants: vec![],
            requires_user_activation: true,
            requires_foreground: true,
            doc: "Open the picker. Closing it answers an empty list.".into(),
        }],
        published_values: vec![],
        streams: vec![],
        views: vec![],
        activation_roots: vec![],
    }
}

#[cfg(test)]
mod tests;
