//! Finder viewers and packages written by Swift (LLP 1115.002).
use crate::{
    admit::keyed, links::hooks, plist::string_entry, select::SelectedPlan, MacosAdmissionRefusal,
    MacosAppConfig,
};
use exact_apple_tool::{build::native_views::local, reject_if, swift_sources};
use exact_plan::Plan;
use serde::{Deserialize, Serialize};

const KEY: &str = "host.macos.document";

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct DocumentConfig {
    /// The kind that Finder shows.
    pub name: String,
    #[serde(rename = "type")]
    pub identifier: String,
    pub extension: String,
}

impl DocumentConfig {
    pub(crate) fn validate(&self) -> Result<(), String> {
        let word =
            |s: &str| !s.is_empty() && s.bytes().all(|b| b.is_ascii_alphanumeric() || b == b'-');
        reject_if!(self.name.trim().is_empty() || self.name.contains(char::is_control) =>
            "{KEY}.name must be the document kind that Finder shows, such as \"Lesson\"");
        let id = &self.identifier;
        let system = ["public.", "com.apple.", "dyn."];
        reject_if!(!id.contains('.') || !id.split('.').all(word)
            || system.iter().any(|prefix| id.to_ascii_lowercase().starts_with(prefix)) =>
            "{KEY}.type {id:?} must be a reverse-DNS name that your app owns, such as \"org.example.lesson\"");
        reject_if!(!word(&self.extension) =>
            "{KEY}.extension {:?} must use letters, digits or hyphens without a dot, such as \"lesson\"",
            self.extension);
        Ok(())
    }

    /// Finder shows a folder of an exported package type as one file.
    pub(crate) fn declare(&self, xml: &mut String) {
        xml.push_str("  <dict>\n");
        string_entry(xml, "UTTypeIdentifier", &self.identifier);
        string_entry(xml, "UTTypeDescription", &self.name);
        xml.push_str("  <key>UTTypeConformsTo</key>\n  <array><string>com.apple.package</string></array>\n  <key>UTTypeTagSpecification</key>\n  <dict><key>public.filename-extension</key><array><string>");
        xml.push_str(&self.extension);
        xml.push_str("</string></array></dict>\n  </dict>\n");
    }
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Handler {
    action: String,
    name: Option<String>,
    accept: std::collections::BTreeMap<String, Vec<String>>,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
pub(crate) struct Viewer {
    pub name: String,
    pub identifier: String,
    pub action: String,
}

impl MacosAppConfig {
    pub(crate) fn read_viewers(&mut self, manifest: &serde_json::Value) -> Result<(), String> {
        let Some(handlers) = manifest.get("file_handlers") else {
            return Ok(());
        };
        let handlers = Vec::<Handler>::deserialize(handlers).map_err(|e| {
            format!(
                "Invalid file_handlers in app.json. Supply action and accept for each type. {e}"
            )
        })?;
        if handlers.is_empty() {
            return Ok(());
        }
        reject_if!(!crate::launches_documents(manifest) =>
            "For macOS file_handlers, set launch_handler.client_mode to navigate-new.");
        reject_if!(!local::approves(manifest, "fs.read doc:/") =>
            "For macOS file_handlers, add fs.read doc:/ to grants.");
        for Handler {
            action,
            name,
            accept,
        } in handlers
        {
            reject_if!(name.as_ref().is_some_and(|s| s.trim().is_empty() || s.contains(char::is_control)) =>
                "Give file_handlers.name a document kind or omit it.");
            reject_if!(accept.is_empty() => "List at least one MIME type in file_handlers.accept.");
            for (mime, extensions) in accept {
                let (ext, identifier, kind) = match mime.as_str() {
                    "application/epub+zip" => ("epub", "org.idpf.epub-container", "EPUB"),
                    "application/pdf" => ("pdf", "com.adobe.pdf", "PDF"),
                    "text/plain" => ("txt", "public.plain-text", "Plain Text"),
                    "text/markdown" => ("md", "net.daringfireball.markdown", "Markdown"),
                    _ => return Err(format!("Unsupported macOS file_handlers.accept type {mime:?}. Use EPUB, PDF, plain text or Markdown.")),
                };
                reject_if!(extensions != [format!(".{ext}")] =>
                    "For {mime} in file_handlers.accept, list only .{ext}.");
                reject_if!(self.workspace.is_some() && matches!(ext, "txt" | "md") =>
                    "Remove {mime} from file_handlers. The workspace edits this type.");
                reject_if!(self.documents.iter().any(|d| d.extension.eq_ignore_ascii_case(ext) || d.identifier.eq_ignore_ascii_case(identifier)) =>
                    "Choose a different host.macos.document type and extension. file_handlers already opens .{ext}.");
                let row = Viewer {
                    name: name.clone().unwrap_or_else(|| kind.into()),
                    identifier: identifier.into(),
                    action: action.clone(),
                };
                reject_if!(self.viewers.insert(ext.into(), row).is_some() =>
                    "Keep only one file_handlers entry for .{ext}.");
            }
        }
        Ok(())
    }

    pub(crate) fn admit_document(
        &self,
        plan: &Plan,
        standalone: bool,
    ) -> Result<(), MacosAdmissionRefusal> {
        if !self.viewers.is_empty() {
            reject_if!(!standalone => keyed("file_handlers", crate::admit::VIEWER_STANDALONE));
            let routes = exact_core_route::route_table(plan);
            for viewer in self.viewers.values() {
                let path = &viewer.action;
                reject_if!(!path.starts_with('/') || path.starts_with("//")
                    || path.contains(['?', '#', '\\']) || path.chars().any(char::is_control)
                    || routes.matches_pattern(path).is_none()
                    || exact_core_route::canonical_url(plan, Some(path)).as_ref() != Ok(path) =>
                    keyed("file_handlers", format!("Set file_handlers.action {path:?} to a declared local route path without a query or fragment.")));
            }
        }
        reject_if!(!self.documents.is_empty() && !local::has_calls(plan) && !local::has_views(plan) =>
            keyed(KEY, format!("{KEY} needs a Swift module that calls openDocument. Add one with `exact module new` and use it in app.contract, or remove the setting.")));
        Ok(())
    }
}

pub(crate) fn emit(selected: &SelectedPlan, header: &mut String, swift: &mut String) {
    swift_sources! { swift;
        selected.workspace && !selected.document => ["@MainActor func installMacDocumentCommands() { ExactTextDocument.installCommands() }\n"];
        selected.workspace && selected.document => ["@MainActor func installMacDocumentCommands() { ExactTextDocument.installCommands(); installPackageCommands() }\n"];
        !selected.workspace && selected.document => [include_str!("../swift/DocumentCommands.swift")];
        !selected.workspace && !selected.document => ["@inline(__always) func installMacDocumentCommands() {}\n"];
        !selected.document => ["@inline(__always) func installMacDocuments() {}\n"];
    }
    if !selected.document {
        return;
    }
    swift_sources!(swift; !selected.field => ["extension SessionView { @inline(__always) func commitActiveFieldDraft() -> Bool { true } }\n"]);
    // A worker counts pending Swift calls with its own turns.
    let calls = selected.archive_plan.app_modules && !selected.worker_engine;
    swift_sources!(header; calls => ["bool exact_app_modules_settled(void *);\n"]);
    hooks! { swift, calls;
        @MainActor "macModulesSettled(_ host: SessionView) -> Bool" =>
            "host.session.map { exact_app_modules_settled($0) } ?? false", "true";
    }
    hooks! { swift, selected.has_menu_host();
        @MainActor "remountMacMenus(_ host: SessionView)" =>
            "(host.menuHostStorage as? MacMenuHost)?.remountProjection()";
    }
}
