use super::*;

pub(super) fn manifest(
    input: Manifest,
    api: u32,
    requests: &mut Requests,
    errors: &mut Vec<String>,
    approvals: &mut Approvals,
) {
    let (source, data, archive) = input;
    let mut refuse = |message: &str| {
        let line = format!("{source}: {message}");
        let unsafe_text = line.contains(char::is_control);
        errors.push(if unsafe_text {
            format!("{line:?}")
        } else {
            line
        });
    };
    let utf16 = |decode: fn([u8; 2]) -> u16| {
        let (units, tail) = data.as_chunks::<2>();
        let units = units.iter().copied().map(decode).collect::<Vec<_>>();
        String::from_utf16(&units).ok().filter(|_| tail.is_empty())
    };
    let text = match data.as_slice() {
        [0xff, 0xfe, ..] | [b'<', 0, ..] => utf16(u16::from_le_bytes),
        [0xfe, 0xff, ..] | [0, b'<', ..] => utf16(u16::from_be_bytes),
        _ => String::from_utf8(data).ok(),
    };
    let Some(text) = text else {
        return refuse("Invalid text encoding. Supply a valid Android manifest.");
    };
    let mut options = roxmltree::ParsingOptions::default();
    options.allow_dtd = true;
    let doc = match roxmltree::Document::parse_with_options(&text, options) {
        Ok(doc) => doc,
        Err(e) => return refuse(&format!("{e}. Supply a valid Android manifest.")),
    };
    let root = doc.root_element();
    if root.tag_name() != "manifest".into() {
        return refuse("expected a manifest root element. Supply a valid Android manifest.");
    }
    for attr in root.attributes() {
        let key = match (attr.namespace(), attr.name()) {
            (None, "package") | (Some(ANDROID), "versionCode" | "versionName") => continue,
            (Some(ns), name) => format!("{{{ns}}}{name}"),
            (None, name) => name.into(),
        };
        refuse(&format!(
            "unsupported Android manifest attribute {key}. Remove the attribute."
        ));
    }
    let mut check = |approvals: &mut Approvals, parent: &str, node: roxmltree::Node| {
        let mut origin = source.clone();
        if source == "AndroidManifest.xml" && !node.has_tag_name("uses-permission") {
            // The provider itself speaks, so its query needs no library approval.
            if parent == "queries/" && tts_query(node) {
                approvals
                    .selected
                    .insert(BundleContribution::AndroidQueryAction { name: TTS.into() });
                return Ok(());
            }
            let name = node.attribute((ANDROID, "name")).unwrap_or("");
            let private_provider = node.has_tag_name("provider")
                && node.attribute((ANDROID, "exported")) == Some("false");
            if parent != "application/" || !(node.has_tag_name("service") || private_provider) {
                return Err(format!("unsupported Android contribution {parent}{:?} {name}. Remove this element from the module manifest (LLP 1172.008.003 D2–D3).", node.tag_name()));
            }
            origin = format!("modules/{}/android/{source}", approvals.module);
            let package = kotlin_package(&approvals.module).replace('`', "");
            if !name
                .strip_prefix(&package)
                .is_some_and(|class| class.starts_with('.'))
            {
                return Err(format!(
                    "Declare the {} {name} in the module's package, as {package}.<Class> (LLP 1172.008.003 D2–D3).", node.tag_name().name()
                ));
            }
        }
        approvals.element(&origin, archive.as_deref(), parent, node, requests)
    };
    for node in root.children().filter(roxmltree::Node::is_element) {
        let tag = node.tag_name();
        let attrs = node.attributes().len();
        let empty = node.first_element_child().is_none();
        match (tag.namespace(), tag.name()) {
            (None, "uses-sdk") if source != APP => {
                let min = node.attribute((ANDROID, "minSdkVersion"));
                let library = source.ends_with("!/AndroidManifest.xml");
                let target = library && node.has_attribute((ANDROID, "targetSdkVersion"));
                // It lifts no minimum here: each library that it names is checked by its own.
                let lifted = library && node.has_attribute((approvals::TOOLS, "overrideLibrary"));
                let lint = library && node.has_attribute((approvals::TOOLS, "ignore"));
                let known = [min.is_some(), target, lifted, lint];
                if !empty || attrs != known.into_iter().filter(|known| *known).count() {
                    refuse(if library {
                        "unsupported uses-sdk declaration. Keep only android:minSdkVersion, android:targetSdkVersion, tools:overrideLibrary and tools:ignore."
                    } else {
                        "unsupported uses-sdk declaration. Keep only android:minSdkVersion."
                    });
                }
                let raw = min.unwrap_or("1");
                let value = raw.trim();
                let digits = value.trim_start_matches(['+', '-']);
                let number = value
                    .replace('_', "")
                    .parse::<i64>()
                    .ok()
                    .filter(|_| digits.split('_').all(|part| !part.is_empty()));
                match number {
                    None => refuse(&format!("invalid minSdkVersion {raw}. Use a literal API level.")),
                    Some(n) if n > i64::from(api) => refuse(&format!("requires API {n} but the app selects API {api}. Choose a compatible library or raise host.android.minSdkVersion if supported.")),
                    _ => {}
                }
            }
            (None, "application" | "queries") => {
                let parent = if tag.name() == "application" {
                    "application/"
                } else {
                    "queries/"
                };
                for attr in node.attributes() {
                    let known = attr.namespace() == Some(ANDROID)
                        && match attr.name() {
                            "supportsRtl" => attr.value() == "true",
                            "appComponentFactory" => approvals::component_name(attr.value()),
                            _ => false,
                        };
                    if parent == "application/" && source != "AndroidManifest.xml" && known {
                        if let Err(error) =
                            approvals.application(&source, attr.name(), attr.value())
                        {
                            refuse(&error);
                        }
                    } else {
                        refuse(&format!("unsupported Android contribution {tag:?}/{}. Remove this container attribute.", attr.name()));
                    }
                }
                if parent == "queries/" && empty {
                    refuse("Remove the empty queries element.");
                }
                for child in node.children().filter(roxmltree::Node::is_element) {
                    if let Err(error) = check(approvals, parent, child) {
                        refuse(&error);
                    }
                }
            }
            _ => {
                if let Err(error) = check(approvals, "", node) {
                    refuse(&error);
                }
            }
        }
    }
}
