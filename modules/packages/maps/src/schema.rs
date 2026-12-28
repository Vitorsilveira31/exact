use crate::*;

pub const PACKAGE_ID: &str = "@exact/maps";

/// How much of the map an app links. Points and positions each extend Layers independently.
#[derive(Clone, Copy, Debug, PartialEq, Eq, PartialOrd, Ord)]
pub enum Level {
    Camera,
    /// Markers, lines and areas.
    Layers,
    /// The points of a file.
    Points,
    User,
    PointsAndUser,
}

impl Level {
    /// How the extension of the placed view starts. The digest of the declaration follows.
    pub const fn prefix(self) -> &'static str {
        match self {
            Self::Camera => CAMERA,
            Self::Layers => OVERLAYS,
            Self::Points => POINTS,
            Self::User => "local/@exact/maps:user:",
            Self::PointsAndUser => "local/@exact/maps:points-user:",
        }
    }

    pub fn has_points(self) -> bool {
        matches!(self, Self::Points | Self::PointsAndUser)
    }

    pub fn has_user(self) -> bool {
        matches!(self, Self::User | Self::PointsAndUser)
    }

    /// The base sources in the pinned declaration. Each native tool adds the position adapter separately.
    pub fn native_source_count(self, target: Target) -> usize {
        let points = (target == Target::Android || target.is_apple()) && self.has_points();
        1 + usize::from(self != Self::Camera) + usize::from(points)
    }

    pub fn of(plan: &exact_plan::Plan) -> Self {
        let mut maps = plan.views.iter();
        let map = maps.find(|v| plan.str(v.package) == super::MAPS_PROVIDER);
        let extension = map.map_or("", |v| plan.str(v.extension));
        Self::from_extension(extension)
    }

    pub fn from_extension(extension: &str) -> Self {
        [Self::PointsAndUser, Self::User, Self::Points, Self::Layers]
            .into_iter()
            .find(|level| extension.starts_with(level.prefix()))
            .unwrap_or(Self::Camera)
    }
}

pub fn web(level: Level) -> String {
    // The installed view uses every block. Camera builds skip each marked pair.
    let mut source: String = include_str!("../../../schema/src/local/install/maps/index.mjs")
        .split("/*layers*/")
        .step_by(if level >= Level::Layers { 1 } else { 2 })
        .collect();
    if level.has_points() {
        source.push_str(include_str!("../web/points.mjs"));
    }
    if level.has_user() {
        source.push_str(include_str!("../web/user.mjs"));
    }
    source
}

pub const CAMERA: &str = "local/@exact/maps:camera:";
pub const OVERLAYS: &str = "local/@exact/maps:layers:";
pub const POINTS: &str = "local/@exact/maps:points:";

pub fn has_layers(plan: &exact_plan::Plan) -> bool {
    Level::of(plan) >= Level::Layers
}

pub const PROVIDER: &str = "mapkit";
pub const EVENT: &str = "onregionchange";
pub(super) const SWIFT_POINTS: &[u8] = include_bytes!("../swift/MapPoints.swift");
pub(super) const LAYERS: &[u8] = include_bytes!("../swift/MapLayers.swift");
pub(super) const USER: &[u8] = include_bytes!("../swift/MapUser.swift");

/// A Swift source as an app with a position compiles it. The position view is the last and final
/// one, so the points open their view to it. Path updates leave its accuracy circles in place.
pub fn under_user(file: &str) -> Option<String> {
    Some(match file {
        "MapLayers.swift" => include_str!("../swift/MapLayers.swift").replacen(
            "let old = map.overlays",
            "let old = map.overlays.filter { !($0 is MKCircle) }",
            1,
        ),
        "MapPoints.swift" => include_str!("../swift/MapPoints.swift")
            .replace("MapSurface", "MapContent")
            .replacen("final class MapContent:", "class MapContent:", 1),
        _ => return None,
    })
}

pub(super) const SWIFT: &[u8] = include_bytes!("../swift/MapProvider.swift");

fn field(name: &str, ty: TypeRef) -> FieldDecl {
    FieldDecl {
        name: name.into(),
        ty,
        optional: false,
        doc: String::new(),
    }
}

fn enumeration(name: &str, members: &[&str], doc: &str) -> EnumDecl {
    EnumDecl {
        name: name.into(),
        members: members.iter().map(|&m| m.into()).collect(),
        doc: doc.into(),
    }
}

const TEXT: TypeRef = TypeRef::String { max_bytes: None };

fn optional(name: &str, ty: TypeRef, doc: &str) -> FieldDecl {
    FieldDecl {
        optional: true,
        doc: doc.into(),
        ..field(name, ty)
    }
}

fn number(min: f64, max: f64) -> TypeRef {
    TypeRef::Float {
        min: Some(min),
        max: Some(max),
    }
}

fn named(name: &str) -> TypeRef {
    TypeRef::Named { name: name.into() }
}

fn target_support(target: Target) -> TargetSupport {
    let reason = match target {
        Target::Ios | Target::Macos => None,
        Target::Android | Target::Web => Some("MapKit requires an Apple host."),
        Target::Tvos => Some("The MapKit camera has no tvOS focus and remote binding."),
        Target::Linux | Target::Windows => {
            Some("This host cannot embed a MapLibre Native surface.")
        }
    };
    TargetSupport {
        target,
        supported: reason.is_none(),
        min_os: None,
        refusal_reason: reason
            .map(|why| format!("{why} Use the map on iOS, Android, macOS or web.")),
        binding: reason.is_none().then(|| "MKMapView".into()),
        predicates: vec![],
        receipt_class: ReceiptClass::Unattended,
    }
}

fn maplibre(target: Target) -> TargetSupport {
    let mut row = target_support(target);
    let binding = match target {
        Target::Android => Some("org.maplibre.android.maps.MapView"),
        Target::Web => Some("maplibre-gl"),
        _ => None,
    };
    if binding.is_some() {
        row.supported = true;
        row.refusal_reason = None;
        row.binding = binding.map(Into::into);
    } else if row.supported {
        row.supported = false;
        row.refusal_reason = Some("Use the MapKit provider on Apple hosts.".into());
        row.binding = None;
    }
    row
}

pub fn schema() -> ModuleSchema {
    projected(Level::PointsAndUser)
}

pub fn projected(level: Level) -> ModuleSchema {
    let layers = level >= Level::Layers;
    let apple = [Target::Ios, Target::Macos];
    let latitude = number(-90., 90.);
    let longitude = number(-180., 180.);
    let center = field("center", named("MapCenter"));
    let zoom = field("zoom", number(0., 22.));
    let sources = |target, folder: &str, extension: &str| {
        let files = ["MapProvider", "MapLayers", "MapPoints"];
        let linked = files.into_iter().take(level.native_source_count(target));
        BundleContribution::AdapterSources {
            target,
            paths: linked
                .map(|file| format!("{folder}/{file}.{extension}"))
                .collect(),
        }
    };
    let mut schema = ModuleSchema {
        package_id: PACKAGE_ID.into(),
        kind: ModuleKind::FirstParty,
        version: env!("CARGO_PKG_VERSION").into(),
        doc: "Interactive map with a camera and visible bounds.".into(),
        allowed_profiles: vec![],
        coordinators: vec![],
        shapes: vec![
            ShapeDecl {
                name: "MapCenter".into(),
                fields: vec![
                    field("latitude", latitude.clone()),
                    field("longitude", longitude.clone()),
                ],
                doc: "Geographic coordinates in degrees.".into(),
            },
            ShapeDecl {
                name: "MapBounds".into(),
                fields: vec![
                    field("north", latitude.clone()),
                    field("south", latitude),
                    field("east", longitude.clone()),
                    field("west", longitude),
                ],
                doc:
                    "The east longitude is smaller than the west longitude across the antimeridian."
                        .into(),
            },
            ShapeDecl {
                name: "MapRegion".into(),
                fields: vec![
                    center.clone(),
                    zoom.clone(),
                    field("bounds", named("MapBounds")),
                ],
                doc: "Settled camera and visible bounds.".into(),
            },
        ],
        enums: vec![enumeration(
            "MapType",
            &["standard", "muted", "satellite", "hybrid"],
            "How the map looks.",
        )],
        slices: vec![SliceDecl {
            name: "core".into(),
            link_unit: String::new(),
            shared_rust_core: None,
            host_services: vec![],
            grants: vec![],
            contributions: vec![
                sources(Target::Ios, "swift", "swift"),
                sources(Target::Macos, "swift", "swift"),
                sources(Target::Android, "android", "kt"),
            ],
            required_config_keys: vec![],
            doc: "Map view.".into(),
        }],
        providers: vec![ProviderDecl {
            name: PROVIDER.into(),
            default_for_targets: apple.to_vec(),
            targets: Target::ALL.into_iter().map(target_support).collect(),
            contributions: vec![],
            required_config_keys: vec![],
        }],
        operations: vec![],
        published_values: vec![],
        streams: vec![],
        views: vec![ViewDecl {
            name: "Map".into(),
            slice: "core".into(),
            props: vec![
                center,
                zoom,
                FieldDecl {
                    name: "cameraPaddingBottom".into(),
                    ty: TypeRef::Option {
                        inner: Box::new(TypeRef::Float {
                            min: Some(0.),
                            max: None,
                        }),
                    },
                    optional: true,
                    doc: "Space above the map’s bottom safe edge in CSS pixels.".into(),
                },
                optional(
                    "mapType",
                    named("MapType"),
                    "The look on iOS and macOS. The default is `standard`.",
                ),
            ],
            commands: vec![],
            events: vec![ViewEventDecl {
                name: EVENT.into(),
                payload: named("MapRegion"),
                doc: "Reports the viewport after a move settles.".into(),
            }],
            grants: vec![],
            doc: "A pan and zoom map.".into(),
        }],
        activation_roots: vec![],
    };
    schema.providers.push(ProviderDecl {
        name: "maplibre".into(),
        default_for_targets: vec![Target::Android, Target::Web],
        targets: Target::ALL.into_iter().map(maplibre).collect(),
        contributions: vec![],
        required_config_keys: vec!["styleUrl".into()],
    });
    // The installed web view calls the same point a MapCoordinate.
    let source = include_str!("../../../schema/src/local/install/maps/module.contract")
        .replace("MapCoordinate", "MapCenter");
    let (interface, _) = super::parse::read(&source, "local/maps").expect("maps interface");
    let overlay = interface.schema.views.into_iter().next().unwrap();
    let view = &mut schema.views[0];
    view.events.extend(
        overlay
            .events
            .into_iter()
            .filter(|e| layers || e.name == "unavailable"),
    );
    if !layers {
        return schema;
    }
    view.props.extend(
        overlay
            .props
            .into_iter()
            .filter(|p| matches!(p.ty, TypeRef::Option { .. }) && p.name != "cameraPaddingBottom")
            .map(|p| FieldDecl {
                optional: true,
                ..p
            }),
    );
    schema.shapes.extend(
        interface
            .schema
            .shapes
            .into_iter()
            .filter(|s| s.name != "MapCenter"),
    );
    let any = TypeRef::Float {
        min: None,
        max: None,
    };
    let marker = schema.shapes.iter_mut().find(|s| s.name == "MapMarker");
    marker.expect("maps interface").fields.extend([
        optional("title", TEXT, "The name for assistive technology. The default is the label."),
        optional("image", TEXT, "A PNG, JPEG or WebP file under assets/, or on iOS and macOS `symbol:sf/<name>`, in place of the pin and its label."),
        optional("anchor", named("MapAnchor"), "The part of the image at the coordinate. The default is `center`."),
        optional("offsetX", any.clone(), "Logical pixels to the right of the coordinate."),
        optional("offsetY", any, "Logical pixels below the coordinate."),
        optional("collisionPriority", number(0., 999.), "The map hides the marker while one with a higher priority, or with none, covers it."),
    ]);
    schema.enums.push(enumeration(
        "MapAnchor",
        &["center", "bottom"],
        "A point of a marker image.",
    ));
    if level.has_points() {
        points(&mut schema);
    }
    if level.has_user() {
        schema.shapes.push(ShapeDecl {
            name: "MapUser".into(),
            fields: vec![
                field("center", named("MapCenter")),
                optional(
                    "accuracy",
                    TypeRef::Float {
                        min: Some(0.),
                        max: None,
                    },
                    "The radius of the circle in meters.",
                ),
                optional(
                    "heading",
                    number(0., 360.),
                    "Degrees clockwise from true north.",
                ),
            ],
            doc: "A position supplied by the app.".into(),
        });
        schema.views[0].props.push(optional(
            "users",
            TypeRef::Option {
                inner: Box::new(TypeRef::List {
                    item: Box::new(named("MapUser")),
                    max_len: None,
                }),
            },
            "Positions to draw.",
        ));
    }
    schema
}

fn points(schema: &mut ModuleSchema) {
    let list = |item| TypeRef::List {
        item: Box::new(item),
        max_len: None,
    };
    schema.shapes.extend([
        ShapeDecl {
            name: "MapFilter".into(),
            fields: vec![field("property", TEXT), field("values", list(TEXT))],
            doc: "Shows the points whose text property has one of the values.".into(),
        },
        ShapeDecl {
            name: "MapPoints".into(),
            fields: vec![
                field("src", TEXT),
                optional(
                    "cluster",
                    TypeRef::Bool,
                    "Draws near points as one circle with their number.",
                ),
                optional(
                    "color",
                    TEXT,
                    "`AccentColor`, the default, a hex color or a `light-dark()` of two.",
                ),
                optional(
                    "filter",
                    named("MapFilter"),
                    "The points to show. The default is all of them.",
                ),
            ],
            doc: "The points of a GeoJSON file.".into(),
        },
    ]);
    let view = &mut schema.views[0];
    view.props.push(optional(
        "points",
        TypeRef::Option {
            inner: Box::new(list(named("MapPoints"))),
        },
        "Files of points.",
    ));
    view.events.push(ViewEventDecl {
        name: "pointpress".into(),
        payload: TEXT,
        doc: "Sends the ID of a pressed point.".into(),
    });
}
