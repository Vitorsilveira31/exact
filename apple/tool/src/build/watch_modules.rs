//! Local Swift providers of the watch plan (LLP 1126.002 D9).
use super::*;
use exact_module_schema::{codegen, local, ModuleSchema, Target};
use std::collections::BTreeMap;
use std::fmt::Write as _;

#[derive(Default)]
pub(super) struct Modules {
    workouts: bool,
    providers: BTreeMap<String, (ModuleSchema, Vec<PathBuf>)>,
    pub(super) purposes: BTreeMap<String, String>,
}

impl Modules {
    pub fn select(
        &mut self,
        app: &Path,
        plan: &exact_plan::Plan,
        id: &str,
    ) -> std::result::Result<(), String> {
        if self.providers.contains_key(id) {
            return Ok(());
        }
        if !local::app_owned(id) {
            return Err(String::new());
        }
        let slug = local::slug(id)?;
        let path = format!("modules/{slug}/watchos");
        let missing = || format!("Add the Swift provider for {id} in {path}/.");
        let mut files = Vec::new();
        let dir = app.join(&path);
        if dir.canonicalize().map_err(|_| missing())?
            != app.canonicalize().map_err(|e| e.to_string())?.join(&path)
        {
            return Err(format!(
                "Use a directory inside the app without symlinks for {path}."
            ));
        }
        for file in fs::read_dir(dir).map_err(|_| missing())? {
            let file = file.map_err(|e| e.to_string())?;
            if file.path().extension().is_some_and(|ext| ext == "swift") {
                if !file.file_type().map_err(|e| e.to_string())?.is_file() {
                    return Err(format!("Use a regular Swift file in {path}."));
                }
                files.push(file.path());
            }
        }
        if files.is_empty() {
            return Err(missing());
        }
        files.sort();
        let schema = local::interface(app, id)?;
        local::check_operation_modes(plan, &schema)?;
        if !schema.views.is_empty() {
            return Err(format!(
                "Move the native views of {id} to a phone-only module."
            ));
        }
        let grants: Vec<_> = schema
            .slices
            .iter()
            .flat_map(|s| s.grants.iter().cloned())
            .collect();
        let access = local::apple_access(app, id, Target::Ios, &grants).map_err(|e| e.message)?;
        for name in access.names {
            match name.as_str() {
                "device.health-read" | "device.health-write" => {}
                "device.workout-processing" if access.purposes.is_empty() => {
                    return Err(format!(
                        "Declare requires device.health-read or requires device.health-write alongside requires device.workout-processing in {id}."
                    ));
                }
                "device.workout-processing" => self.workouts = true,
                _ => return Err(format!(
                    "Move {name} to a phone-only module. Watch providers support only HealthKit grants."
                )),
            }
        }
        self.purposes.extend(access.purposes);
        self.providers.insert(id.into(), (schema, files));
        Ok(())
    }

    pub fn properties(&self, info: &mut Value) {
        for (key, purpose) in &self.purposes {
            info[key] = json!(purpose);
        }
        if self.workouts {
            info["WKBackgroundModes"] = json!(["workout-processing"]);
        }
    }

    pub fn features(&self, args: &mut Vec<String>, plan: &exact_plan::Plan) {
        if self.providers.is_empty() {
            return;
        }
        args.extend(strings(&["--features", "exact-apple-session/app-modules"]));
        if plan.modules.iter().any(|m| m.live) {
            args.extend(strings(&[
                "--features",
                "exact-apple-session/event-streams",
            ]));
        }
    }

    pub fn inputs(&self) -> impl Iterator<Item = &PathBuf> {
        self.providers.values().flat_map(|(_, files)| files)
    }

    pub fn link(
        &self,
        work: &Path,
        cache: &Path,
        sdk: &str,
        triple: &str,
        args: &mut Vec<String>,
    ) -> crate::Result<()> {
        if self.providers.is_empty() {
            return Ok(());
        }
        args.extend(strings(&["-D", "WATCH_MODULES"]));
        args.push(
            root()
                .join("apple/watch/WatchModules.swift")
                .display()
                .to_string(),
        );
        let mut compile = |name: &str, files: &[PathBuf]| -> crate::Result<()> {
            let mut command = strings(&["--sdk", sdk]);
            command.extend(swift_link::optimized_module(name, "5", sdk, triple));
            swift_link::emit_module(&mut command, work, name);
            let object = work.join(format!("{name}.o")).display().to_string();
            command.extend([
                "-I".into(),
                work.display().to_string(),
                "-c".into(),
                "-o".into(),
                object.clone(),
            ]);
            command.extend(files.iter().map(|p| p.display().to_string()));
            run_swift(&command, cache)?;
            args.push(object);
            Ok(())
        };
        compile(
            "ExactModules",
            &[root().join("modules/apple-runtime/ExactModules.swift")],
        )?;
        compile(
            "ExactAppModules",
            &[
                root().join("apple/watch/ModuleContext.swift"),
                root().join("modules/apple-runtime/UnsafeInteger.swift"),
            ],
        )?;
        let mut imports =
            String::from("import Foundation\nimport ExactModules\nimport ExactAppModules\n");
        let mut cases = String::new();
        for (id, (schema, files)) in &self.providers {
            let module = codegen::pascal_slug(id);
            let provider = codegen::swift_provider(&module);
            let name = format!("Watch{module}");
            let slices: Vec<_> = schema.slices.iter().map(|s| s.name.as_str()).collect();
            let mut bindings = String::from("import Foundation\nimport ExactAppModules\n");
            for file in codegen::generate_swift6_package(schema, &slices, "ExactModules")? {
                bindings.push_str(&file.content);
            }
            writeln!(bindings,"@MainActor public func {module}Provider() -> ExactModule.Type {{ {provider}.self }}").unwrap();
            native_views::calls::adapter(schema, &module, &provider, &mut bindings);
            if bindings.contains("ExactByteLayout.") {
                bindings.push_str(include_str!("../../../native-views/NativeBytes.swift"));
            }
            let file = work.join(format!("{name}Bindings.swift"));
            fs::write(&file, bindings)?;
            let mut sources = files.clone();
            sources.push(file);
            compile(&name, &sources)?;
            writeln!(imports, "import {name}").unwrap();
            writeln!(cases,"case {id:?}: return try await {module}Invoke(instance({module}Provider()), operation, context, bytes, publish)").unwrap();
        }
        let registry = work.join("WatchProviders.swift");
        fs::write(
            &registry,
            format!(
                r#"{imports}
extension WatchProviders {{
  func invoke(_ target: String, _ context: CallContext, _ bytes: Data, _ publish: @MainActor (Data) async -> Bool) async throws -> Data {{
    let parts = target.split(separator: ".", maxSplits: 1)
    guard parts.count == 2 else {{ throw ModuleCallError.declaredRefusal(reason: target) }}
    let operation = String(parts[1])
    switch String(parts[0]) {{
    {cases}
    default: throw ModuleCallError.declaredRefusal(reason: target)
    }}
  }}
}}
"#
            ),
        )?;
        args.push(registry.display().to_string());
        Ok(())
    }
}
