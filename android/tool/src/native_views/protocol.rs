//! App navigation receives a separate VIEW filter for every validated custom scheme and web host.
use crate::{verify::quoted, Result};
use std::collections::BTreeMap;
use std::path::Path;

pub(crate) const DOCUMENT: &str = "exact.android.ExactDocumentActivity";

/// What a VIEW filter matches, by the attribute names that aapt2 prints.
pub(crate) type Filter = Vec<(&'static str, String)>;

const NAME: &str = "name(0x01010003)";
const SCHEME: &str = "scheme(0x01010027)";
const HOST: &str = "host(0x01010028)";

/// A filter for each entry of `host.android.appLinks`.
pub(crate) fn web_links(app: &Path) -> Result<Vec<Filter>> {
    let config = crate::hybrid_verify::app_config(app)?;
    let Some(links) = config.pointer("/host/android/appLinks") else {
        return Ok(Vec::new());
    };
    // The schema admits only names and paths that XML and aapt2 read as they are.
    contract::Manifest::read(app)?;
    let filter = |link: &serde_json::Value| {
        let mut filter = vec![(SCHEME, "https".into())];
        for (attribute, key) in [
            (HOST, "host"),
            ("pathPrefix(0x0101002b)", "pathPrefixes"),
            ("path(0x0101002a)", "paths"),
        ] {
            let one = std::slice::from_ref(&link[key]);
            let values = link[key].as_array().map_or(one, Vec::as_slice);
            let values = values.iter().filter_map(|value| value.as_str());
            filter.extend(values.map(|value| (attribute, value.to_owned())));
        }
        filter
    };
    Ok(links.as_array().into_iter().flatten().map(filter).collect())
}

/// The hosts that the web links name.
pub(super) fn hosts(web: &[Filter]) -> impl Iterator<Item = &String> {
    let named = web.iter().flatten().filter(|(key, _)| *key == HOST);
    named.map(|(_, host)| host)
}

fn filters(routes: &BTreeMap<String, String>, web: &[Filter]) -> Vec<Filter> {
    let schemes = routes.keys().map(|scheme| vec![(SCHEME, scheme.clone())]);
    schemes.chain(web.iter().cloned()).collect()
}

/// Android opens the app for a web link only after the link's host confirms the app.
fn verified(filter: &Filter) -> bool {
    filter[0].1 == "https"
}

fn children(filter: &Filter) -> Vec<(&str, &str, &str)> {
    let mut children = vec![
        ("action", NAME, "android.intent.action.VIEW"),
        ("category", NAME, "android.intent.category.DEFAULT"),
        ("category", NAME, "android.intent.category.BROWSABLE"),
    ];
    children.extend(
        filter
            .iter()
            .map(|(key, value)| ("data", *key, value.as_str())),
    );
    children
}

pub(super) fn literal(s: &str) -> Result<String> {
    serde_json::to_string(s)
        .map(|quoted| quoted.replace('$', "\\$"))
        .map_err(|e| e.to_string())
}

/// Check the routes and report whether new windows need a separate document activity.
pub(crate) fn validate(
    plan: &exact_plan::Plan,
    routes: &BTreeMap<String, String>,
    web: &[Filter],
) -> Result<bool> {
    contract::native::check_protocol_routes(plan, routes)?;
    // One launcher that takes links or taps while it runs cannot also open a second window. The tap
    // on a live activity needs no such launcher, because its intent has the flags itself.
    let linked = !(routes.is_empty() && web.is_empty());
    Ok((linked || super::push::used(plan)) && exact_core_link::plan_opens_android_windows(plan))
}

pub(super) fn stage(
    dir: &Path,
    manifest: String,
    routes: &BTreeMap<String, String>,
    web: &[Filter],
    document: bool,
    pushes: bool,
) -> Result<String> {
    if routes.is_empty() && web.is_empty() && !pushes {
        return Ok(manifest);
    }
    if pushes || !routes.is_empty() {
        let mut kotlin = String::from("package exact.android\n\ninternal fun exactProtocolTemplate(scheme: String): String? = when (scheme) {\n");
        for (scheme, url) in routes {
            kotlin.push_str(&format!("    {} -> {}\n", literal(scheme)?, literal(url)?));
        }
        // Android starts the app with a message's data after a tap on a message that it showed itself.
        let path = if pushes {
            r#"extra("navigate")?.takeIf { it.startsWith("/") }"#
        } else {
            "null"
        };
        kotlin.push_str(&format!(
            "    else -> null\n}}\n\ninternal fun exactPushPath(extra: (String) -> String?): String? = {path}\n"
        ));
        super::write(dir, "ExactProtocol.kt", &kotlin)?;
    }
    let mut xml_filters = String::new();
    for filter in filters(routes, web) {
        let verify = if verified(&filter) {
            r#" android:autoVerify="true""#
        } else {
            ""
        };
        xml_filters.push_str(&format!("            <intent-filter{verify}>\n"));
        for (tag, key, value) in children(&filter) {
            let name = key.split('(').next().unwrap_or(key);
            xml_filters.push_str(&format!(
                "                <{tag} android:{name}=\"{value}\" />\n"
            ));
        }
        xml_filters.push_str("            </intent-filter>\n");
    }
    let missing = "Android protocol handlers require one launch activity";
    let (start, activity) = manifest.split_once("<activity").ok_or(missing)?;
    let (body, end) = activity.split_once("        </activity>").ok_or(missing)?;
    if end.contains(r#"android:name="exact.android.ExactActivity""#) {
        return Err(missing.into());
    }
    let mut xml = format!(
        "{start}<activity android:launchMode=\"singleTop\"{body}{xml_filters}        </activity>"
    );
    if document {
        // Share the launcher's orientation, resize and configuration rules, without its filters.
        let (attrs, _) = body.split_once('>').ok_or(missing)?;
        let attrs = attrs
            .replace(crate::hybrid_verify::HYBRID_ACTIVITY, DOCUMENT)
            .replace(r#"android:exported="true""#, r#"android:exported="false""#);
        xml.push_str(&format!("\n        <activity{attrs} />"));
        super::write(dir, "document-activity", "")?;
    }
    xml.push_str(end);
    Ok(xml)
}

// The pinned aapt2 emits direct filter children indented by four spaces and
// platform attributes by another two. Each child must have just one attribute.
fn child<'a>(element: &'a str, attribute: &'a str) -> Option<(&'a str, &'a str, &'a str)> {
    let tag = element
        .strip_prefix("                  E: ")?
        .split_once(' ')?
        .0;
    let (key, value) = attribute
        .strip_prefix("                    A: http://schemas.android.com/apk/res/android:")?
        .split_once('=')?;
    Some((tag, key, quoted(value)?))
}

pub(crate) fn verify(
    tree: &str,
    activity: &str,
    routes: &BTreeMap<String, String>,
    web: &[Filter],
    document: bool,
    pushes: bool,
) -> Result<()> {
    const ACTIVITY: &str = "          E: activity ";
    const LAUNCHER: [(&str, &str, &str); 2] = [
        ("action", NAME, "android.intent.action.MAIN"),
        ("category", NAME, "android.intent.category.LAUNCHER"),
    ];
    const AUTO_VERIFY: &str =
        "                A: http://schemas.android.com/apk/res/android:autoVerify(0x010104ee)=true";
    let invalid = "unexpected Android protocol intent filter in packaged manifest";
    let mut filters = filters(routes, web);
    let linked = pushes || !filters.is_empty();
    let (mut launcher, mut window) = (None, None);
    let mut lines = tree.lines().peekable();
    let mut in_launcher = false;
    while let Some(line) = lines.next() {
        let element = line.trim_start();
        if element.starts_with("E: ") && line.len() - element.len() <= 10 {
            in_launcher = line.starts_with(ACTIVITY);
            if in_launcher {
                let mut block = format!("{line}\n");
                while let Some(attr) = lines.next_if(|s| s.starts_with("            A: ")) {
                    block.push_str(attr);
                    block.push('\n');
                }
                let names = crate::verify::attribute(&block, ACTIVITY, "name(0x01010003)");
                let exported = crate::verify::attribute(&block, ACTIVITY, "exported(0x01010010)");
                let Some([name]) = names.as_deref() else {
                    return Err(invalid.into());
                };
                in_launcher = quoted(name) == Some(activity);
                if (in_launcher && launcher.is_some())
                    || exported != Some(vec![if in_launcher { "true" } else { "false" }])
                {
                    return Err(format!("Set android:exported to true only for {activity}, the Android protocol launcher, and to false for every other activity."));
                }
                if in_launcher {
                    launcher = Some(block);
                } else if quoted(name) == Some(DOCUMENT) && window.replace(block).is_some() {
                    bail!("Android protocol windows require one {DOCUMENT}");
                }
            }
        }
        if !element.starts_with("E: intent-filter ") {
            continue;
        }
        if !in_launcher || !line.starts_with("              E: intent-filter ") {
            return Err(invalid.into());
        }
        let verify = lines.next_if(|row| *row == AUTO_VERIFY).is_some();
        let mut tags = Vec::new();
        while let Some(row) = lines.next_if(|row| row.starts_with("               ")) {
            let attribute = lines.next().ok_or(invalid)?;
            tags.push(child(row, attribute).ok_or(invalid)?);
        }
        if tags == LAUNCHER && !verify {
            continue;
        }
        let expected = |f: &Filter| children(f) == tags && verified(f) == verify;
        filters.swap_remove(filters.iter().position(expected).ok_or(invalid)?);
    }
    if let Some(filter) = filters.first() {
        let values: Vec<_> = filter.iter().map(|(_, value)| value.as_str()).collect();
        bail!(
            "packaged Android manifest lacks protocol {}",
            values.join(" ")
        );
    }

    fn read<'a>(activity: &'a Option<String>, key: &str) -> Option<Vec<&'a str>> {
        crate::verify::attribute(activity.as_deref()?, ACTIVITY, key)
    }
    const MODE: &str = "launchMode(0x0101001d)";
    if linked && read(&launcher, MODE).as_deref() != Some(&["1"]) {
        bail!("Set android:launchMode=\"singleTop\" on {activity}, so that protocol links and taps reach the running app");
    }
    if document {
        if !matches!(read(&window, MODE).as_deref(), Some([] | ["0"])) {
            bail!("Android protocol windows require a private {DOCUMENT} with the standard launch mode");
        }
        for key in [
            "screenOrientation(0x0101001e)",
            "configChanges(0x0101001f)",
            "windowSoftInputMode(0x0101022b)",
            "resizeableActivity(0x010104f6)",
        ] {
            if read(&window, key) != read(&launcher, key) {
                bail!(
                    "Android protocol windows require the same {key} on {DOCUMENT} and {activity}"
                );
            }
        }
    }
    Ok(())
}

#[test]
fn a_launcher_that_a_tap_reaches_is_single_top() {
    let android = "            A: http://schemas.android.com/apk/res/android:";
    let tree = format!(
        "          E: activity (line=9)\n{android}name(0x01010003)=\"app.Main\"\n{android}exported(0x01010010)=true\n"
    );
    let single = format!("{tree}{android}launchMode(0x0101001d)=1\n");
    let check = |tree: &str, pushes| {
        verify(tree, "app.Main", &Default::default(), &[], false, pushes).is_ok()
    };
    assert!(check(&tree, false) && check(&single, true));
    assert!(!check(&tree, true));
}

#[test]
fn seeded_kotlin_template_literal_escapes_quoted_interpolation() {
    assert_eq!(
        literal(r#"/next?label="$value"&path=\x&url=%s"#).unwrap(),
        r#""/next?label=\"\$value\"&path=\\x&url=%s""#
    );
}
