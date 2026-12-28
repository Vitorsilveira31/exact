//! The services that devices on this network announce with DNS-SD (LLP 1133.036).
#![forbid(unsafe_code)]

pub use exact_module_schema::local::local_network::*;
use exact_module_schema::*;

pub const ANDROID_SOURCE: &str = include_str!("../android/LocalNetwork.kt");
pub const KOTLIN_PACKAGE: &str = "exact.modules.exact_local_network";
/// Before Android 14, Wi-Fi drops multicast packets unless the app holds a lock.
pub const ANDROID_PERMISSION: &str = "android.permission.CHANGE_WIFI_MULTICAST_STATE";

const STRING: TypeRef = TypeRef::String { max_bytes: None };

fn field(name: &str, ty: TypeRef, doc: &str) -> FieldDecl {
    FieldDecl {
        name: name.into(),
        ty,
        optional: false,
        doc: doc.into(),
    }
}

fn named(name: &str) -> TypeRef {
    TypeRef::Named { name: name.into() }
}

fn list(item: &str) -> TypeRef {
    TypeRef::List {
        item: Box::new(named(item)),
        max_len: None,
    }
}

fn shape(name: &str, fields: Vec<FieldDecl>, doc: &str) -> ShapeDecl {
    ShapeDecl {
        name: name.into(),
        fields,
        doc: doc.into(),
    }
}

pub fn schema() -> ModuleSchema {
    let mut supported = Vec::new();
    let mut contributions = vec![
        BundleContribution::InfoPlist {
            key: "NSLocalNetworkUsageDescription".into(),
            value: "Finds devices on your network.".into(),
        },
        BundleContribution::AndroidPermission {
            name: ANDROID_PERMISSION.into(),
        },
    ];
    let targets = Target::ALL
        .into_iter()
        .map(|target| {
            let adapter = match target {
                Target::Ios | Target::Macos => {
                    Some(("NWBrowser", Some("swift/LocalNetwork.swift")))
                }
                Target::Android => Some(("NsdManager", Some("android/LocalNetwork.kt"))),
                // The adapter is part of the Linux host.
                Target::Linux => Some(("org.freedesktop.Avahi", None)),
                Target::Web | Target::Windows | Target::Tvos => None,
            };
            if let Some((_, source)) = adapter {
                supported.push(target);
                contributions.extend(source.map(|path| BundleContribution::AdapterSources {
                    target,
                    paths: vec![path.into()],
                }));
            }
            TargetSupport {
                target,
                supported: adapter.is_some(),
                min_os: None,
                refusal_reason: match target {
                    Target::Web => Some(
                        "A page cannot search the local network, and one from HTTPS cannot \
                         talk to a device in plain HTTP. iOS, macOS, Android and Linux can do both."
                            .into(),
                    ),
                    _ => adapter.is_none().then(|| {
                        "Let the person type the device's address instead. \
                         iOS, macOS, Android and Linux can search for it."
                            .into()
                    }),
                },
                binding: adapter.map(|(binding, _)| binding.into()),
                predicates: vec![],
                receipt_class: ReceiptClass::Attended,
            }
        })
        .collect();
    ModuleSchema {
        package_id: PACKAGE_ID.into(),
        kind: ModuleKind::FirstParty,
        version: env!("CARGO_PKG_VERSION").into(),
        doc: "Find devices on the local network by the service they announce.".into(),
        allowed_profiles: vec![],
        coordinators: vec![],
        shapes: vec![
            shape(
                "NearbyServices",
                vec![
                    field("status", named("NearbyStatus"), "Whether the search runs."),
                    field("services", list("NearbyService"), "Sorted by name."),
                ],
                "The services that are there now.",
            ),
            shape(
                "NearbyService",
                vec![
                    field("name", STRING, "The name that the device announces."),
                    field(
                        "host",
                        STRING,
                        "Its address or `.local` name, as a URL writes it.",
                    ),
                    field(
                        "port",
                        TypeRef::Int {
                            min: Some(0),
                            max: Some(65535),
                        },
                        "The port of the service.",
                    ),
                    field("txt", list("NearbyServiceText"), "Sorted by key."),
                ],
                "One service with a known address.",
            ),
            shape(
                "NearbyServiceText",
                vec![
                    field("key", STRING, "The key of a TXT value."),
                    field("value", STRING, "Its text, empty for a key alone."),
                ],
                "One value of the service's TXT record.",
            ),
        ],
        enums: vec![EnumDecl {
            name: "NearbyStatus".into(),
            members: ["searching", "denied", "unavailable"]
                .map(String::from)
                .into(),
            doc: "`denied` without permission, `unavailable` without Wi-Fi or a wired network."
                .into(),
        }],
        slices: vec![SliceDecl {
            name: CORE.into(),
            link_unit: "exact_pkg_local_network_core".into(),
            shared_rust_core: None,
            host_services: vec![],
            grants: vec![GrantSpec::Capability { name: GRANT.into() }],
            contributions,
            required_config_keys: vec![],
            doc: "Follow the services of one type.".into(),
        }],
        providers: vec![ProviderDecl {
            name: "default".into(),
            default_for_targets: supported,
            targets,
            contributions: vec![],
            required_config_keys: vec![],
        }],
        operations: vec![],
        published_values: vec![],
        streams: vec![StreamDecl {
            name: NEARBY.into(),
            slice: CORE.into(),
            args: vec![field(
                "type",
                STRING,
                "A service type such as `_http._tcp`.",
            )],
            item: named("NearbyServices"),
            contract: StreamContract::LatestValue { window_ms: 16 },
            grants: vec![],
            doc: "The services of this type, again whenever one comes, changes or goes.".into(),
        }],
        views: vec![],
        activation_roots: vec![],
    }
}

#[cfg(test)]
mod tests {
    #[test]
    fn the_schema_is_valid() {
        super::schema().validate().unwrap();
    }
}
