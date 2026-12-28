//! `Info.plist` generation for native macOS `.app` bundles (`LLP 1252` D1/D3).

use crate::MacosAppConfig;
use exact_apple_stamp::plist::{language_keys, write_info_keys, write_transport_security};
use exact_apple_tool::build::native_views::local::Packages;
use exact_apple_tool::build::xml_escape;
use std::fmt::Write;

/// The app's icon under `Resources`.
pub(crate) const ICON: &str = "ExactAppIcon.icns";

pub(crate) fn string_entry(xml: &mut String, key: &str, value: &str) {
    let key = xml_escape(key);
    let value = xml_escape(value);
    writeln!(xml, "  <key>{key}</key>\n  <string>{value}</string>").unwrap();
}

/// Render a well-formed Apple XML `Info.plist` for `config`.
pub fn render_info_plist(config: &MacosAppConfig) -> Result<String, String> {
    render_info_plist_with_fonts(config, false)
}

/// Render `Info.plist`, optionally advertising bundled `Resources/assets/fonts` via
/// `ATSApplicationFontsPath` (`LLP 1019`, `LLP 1252` Slice 1c).
pub fn render_info_plist_with_fonts(
    config: &MacosAppConfig,
    has_bundled_fonts: bool,
) -> Result<String, String> {
    let mut titles = String::new();
    menu_titles(
        &mut titles,
        "ExactMenuTitles",
        &config.lang,
        !config.documents.is_empty(),
    );
    render(config, has_bundled_fonts, &titles, &[])
}

/// The standard menu titles in `lang`, unless they are the English ones.
fn menu_titles(xml: &mut String, key: &str, lang: &str, packages: bool) {
    let titles = crate::menu_titles::for_language(lang);
    if !titles.is_empty() {
        writeln!(xml, "  <key>{}</key>\n  <dict>", xml_escape(key)).unwrap();
        for (name, title) in titles {
            string_entry(xml, name, title);
        }
        if packages {
            for (name, title) in crate::menu_titles::package_titles(lang) {
                string_entry(xml, name, title);
            }
        }
        xml.push_str("  </dict>\n");
    }
}

/// Preserve full table names for the session's locale match, including Unicode extensions.
fn localized_menu_titles(
    xml: &mut String,
    plan: &exact_plan::Plan,
    tables: &[&str],
    packages: bool,
) {
    let translated = |table: &&str| !crate::menu_titles::for_language(table).is_empty();
    if !tables.iter().any(translated) {
        return;
    }
    xml.push_str("  <key>ExactMenuTables</key>\n  <array>\n");
    for table in tables {
        writeln!(xml, "    <string>{}</string>", xml_escape(table)).unwrap();
    }
    xml.push_str("  </array>\n");
    xml.push_str("  <key>ExactMenuTitles</key>\n  <dict>\n");
    for table in tables {
        menu_titles(xml, table, table, packages);
    }
    xml.push_str("  </dict>\n");
    if plan.chooses_locale() {
        string_entry(xml, "ExactLanguageChoice", &plan.app_id);
    }
}

/// Root menu attributes are literals. Stamp each bundle, including clones of
/// the cached development host, without changing the host executable.
/// `languages` are the ones the app's own files declare.
pub(crate) fn render_plan_plist(
    config: &MacosAppConfig,
    has_bundled_fonts: bool,
    plan: &exact_plan::Plan,
    packages: &Packages,
    digest: Option<&str>,
    icon: bool,
    languages: &[String],
) -> Result<String, String> {
    use exact_plan::BindingKind::Prop;
    use exact_schema::PropId;
    let mut menus = String::new();
    if let Some(digest) = digest {
        let key = "ExactPlanSHA256";
        writeln!(menus, "  <key>{key}</key><string>{digest}</string>").unwrap();
    }
    if icon {
        string_entry(&mut menus, "CFBundleIconFile", ICON);
    }
    if !packages.callbacks.is_empty() {
        menus.push_str("  <key>ExactAuthenticationSchemes</key><array>\n");
        for scheme in &packages.callbacks {
            writeln!(menus, "    <string>{}</string>", xml_escape(scheme)).unwrap();
        }
        menus.push_str("  </array>\n");
    }
    if let Some([light, dark]) = exact_core_link::app_accent(plan) {
        writeln!(menus, "  <key>ExactAccentColor</key><array><integer>{light}</integer><integer>{dark}</integer></array>").unwrap();
    }
    for (name, value) in &packages.purposes {
        string_entry(&mut menus, name, value);
    }
    for binding in plan.bindings.iter().filter(|b| b.kind == Prop) {
        let key = match PropId::from_wire(binding.id) {
            Some(PropId::MenuKeys) => "ExactMenuKeys",
            Some(PropId::MenuRemove) => "ExactMenuRemove",
            _ => continue,
        };
        let value = exact_apple_tool::selection::literal_string(plan, binding.expr)
            .ok_or_else(|| format!("{key} requires a literal"))?;
        if !value.is_empty() {
            string_entry(&mut menus, key, value);
        }
    }
    let documents = !config.documents.is_empty();
    match crate::menu_titles::languages(plan, &config.lang).as_slice() {
        [lang] => menu_titles(&mut menus, "ExactMenuTitles", lang, documents),
        tables => localized_menu_titles(&mut menus, plan, tables, documents),
    }
    let mut config = config.clone();
    packages.list_service_types(&mut config.info_keys);
    render(&config, has_bundled_fonts, &menus, languages)
}

fn render(
    config: &MacosAppConfig,
    has_bundled_fonts: bool,
    menus: &str,
    languages: &[String],
) -> Result<String, String> {
    config.validate()?;
    let mut xml = String::from(
        r#"<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
"#,
    );
    for (key, value) in [
        ("CFBundleDisplayName", config.name.as_str()),
        ("CFBundleExecutable", &config.executable_name()),
        ("CFBundleIdentifier", &config.bundle_id),
        ("CFBundleInfoDictionaryVersion", "6.0"),
        ("CFBundleName", &config.name),
        ("CFBundlePackageType", "APPL"),
        ("CFBundleShortVersionString", &config.version),
        ("CFBundleVersion", &config.build_number),
        ("LSMinimumSystemVersion", &config.minimum_os),
    ] {
        string_entry(&mut xml, key, value);
    }
    xml.push_str("  <key>NSHighResolutionCapable</key>\n  <true/>\n");
    string_entry(&mut xml, "NSPrincipalClass", "NSApplication");
    let flag = |xml: &mut String, key: &str, enabled, pad: &str| {
        if enabled {
            writeln!(xml, "{pad}<key>{key}</key>\n{pad}<true/>").unwrap();
        }
    };
    flag(&mut xml, "LSUIElement", config.accessory, "  ");
    flag(
        &mut xml,
        "ExactAutomaticActivation",
        config.automatic_activation,
        "  ",
    );
    let otp = "NSAutoFillRequiresTextContentTypeForOneTimeCodeOnMac";
    flag(&mut xml, otp, config.explicit_otp_autofill, "  ");
    if has_bundled_fonts {
        string_entry(&mut xml, "ATSApplicationFontsPath", "assets/fonts");
    }
    if let Some(workspace) = &config.workspace {
        let json = serde_json::to_string(workspace).map_err(|e| e.to_string())?;
        string_entry(&mut xml, "ExactWorkspace", &json);
    }
    if config.workspace.is_some() || !config.viewers.is_empty() {
        xml.push_str("  <key>CFBundleDocumentTypes</key>\n  <array>\n");
        if config.workspace.is_some() {
            xml.push_str(
                r#"    <dict>
      <key>CFBundleTypeName</key>
      <string>UTF-8 Text</string>
      <key>CFBundleTypeRole</key>
      <string>Editor</string>
      <key>LSHandlerRank</key>
      <string>Alternate</string>
      <key>NSDocumentClass</key>
      <string>ExactTextDocument</string>
      <key>LSItemContentTypes</key>
      <array><string>public.plain-text</string><string>net.daringfireball.markdown</string></array>
    </dict>
"#,
            );
        }
        for (ext, viewer) in &config.viewers {
            xml.push_str("    <dict>\n");
            string_entry(&mut xml, "CFBundleTypeName", &viewer.name);
            string_entry(&mut xml, "CFBundleTypeRole", "Viewer");
            string_entry(&mut xml, "LSHandlerRank", "Alternate");
            writeln!(
                xml,
                "      <key>LSItemContentTypes</key><array><string>{}</string></array>",
                xml_escape(&viewer.identifier)
            )
            .unwrap();
            string_entry(&mut xml, "ExactFileExtension", ext);
            string_entry(&mut xml, "ExactFileAction", &viewer.action);
            xml.push_str("    </dict>\n");
        }
        xml.push_str("  </array>\n");
    }
    if !config.documents.is_empty() {
        xml.push_str("  <key>UTExportedTypeDeclarations</key>\n  <array>\n");
        for document in &config.documents {
            document.declare(&mut xml);
        }
        xml.push_str("  </array>\n");
    }
    if !config.url_schemes.is_empty() {
        xml.push_str("  <key>CFBundleURLTypes</key>\n  <array>\n    <dict>\n      <key>CFBundleURLName</key>\n      <string>");
        xml.push_str(&xml_escape(&config.bundle_id));
        xml.push_str("</string>\n      <key>CFBundleURLSchemes</key>\n      <array>\n");
        for scheme in &config.url_schemes {
            writeln!(xml, "        <string>{}</string>", xml_escape(scheme)).unwrap();
        }
        xml.push_str("      </array>\n    </dict>\n  </array>\n");
    }
    xml.push_str(menus);
    write_transport_security(
        &mut xml,
        config.transport_security.allows_local_networking,
        config.transport_security.allows_arbitrary_loads,
    );
    if languages.is_empty() {
        string_entry(&mut xml, "CFBundleDevelopmentRegion", &config.lang);
    }
    write_info_keys(&mut xml, &language_keys(languages));
    write_info_keys(&mut xml, &config.info_keys);
    string_entry(&mut xml, "ExactStartURL", &config.start_url);
    xml.push_str("  <key>ExactWindow</key>\n  <dict>\n");
    let window = &config.window;
    flag(&mut xml, "keepRunning", window.keep_running, "    ");
    flag(&mut xml, "compactToolbar", window.compact_toolbar, "    ");
    flag(&mut xml, "hiddenTitle", window.hidden_title, "    ");
    if let Some([light, dark]) = window.background {
        writeln!(xml, "    <key>background</key>\n    <array><integer>{light}</integer><integer>{dark}</integer></array>").unwrap();
    }
    if !config.named_windows.is_empty() {
        xml.push_str("    <key>named</key><dict>\n");
        for (name, sizes) in &config.named_windows {
            writeln!(xml, "      <key>{}</key><dict>", xml_escape(name)).unwrap();
            for (key, value) in sizes.dimensions() {
                writeln!(xml, "        <key>{key}</key><real>{value}</real>").unwrap();
            }
            xml.push_str("      </dict>\n");
        }
        xml.push_str("    </dict>\n");
    }
    for (key, value) in window.dimensions() {
        writeln!(xml, "    <key>{key}</key>\n    <real>{value}</real>").unwrap();
    }
    xml.push_str("  </dict>\n</dict>\n</plist>\n");
    Ok(xml)
}

pub(crate) fn module_entitlements(
    packages: &Packages,
    id: &str,
    development: bool,
    groups: &[&str],
) -> String {
    let mut xml =
        String::from(r#"<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict>"#);
    for name in &packages.entitlements {
        write!(xml, "<key>{name}</key><true/>").unwrap();
    }
    write_info_keys(&mut xml, &packages.macos_icloud(id, development));
    if !groups.is_empty() {
        xml.push_str("<key>com.apple.security.application-groups</key><array>");
        for group in groups {
            write!(xml, "<string>{}</string>", xml_escape(group)).unwrap();
        }
        xml.push_str("</array>");
    }
    if packages.apple_sign_in {
        xml.push_str(
            "<key>com.apple.developer.applesignin</key><array><string>Default</string></array>",
        );
    }
    if let Some(domain) = &packages.passkey_domain {
        write!(xml, "<key>com.apple.developer.associated-domains</key><array><string>webcredentials:{domain}</string></array>").unwrap();
    }
    xml.push_str("</dict></plist>");
    xml
}

#[test]
fn menu_titles_keep_the_whole_table_name_for_language_matching() {
    let plan = contract::compile("component App:\n  view:\n    text \"Hello\"\n").unwrap();
    let mut xml = String::new();
    localized_menu_titles(&mut xml, &plan, &["en", "fr"], true);
    assert!(xml.is_empty());
    localized_menu_titles(&mut xml, &plan, &["en", "ja-u-hc-h23"], true);
    assert!(!xml.contains("CFBundleLocalizations"));
    assert!(xml.contains("<string>ja-u-hc-h23</string>"));
    assert!(xml.contains("<key>ja-u-hc-h23</key>"));
    let mut plain = String::new();
    menu_titles(&mut plain, "ExactMenuTitles", "ja", false);
    for title in ["新規", "複製", "保存した状態に戻す…"] {
        assert!(!plain.contains(&format!("<string>{title}</string>")));
        assert!(
            xml.contains(&format!("<string>{title}</string>")),
            "{title}"
        );
    }
}
