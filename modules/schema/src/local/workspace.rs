use super::*;

pub(super) struct Workspace {
    app: PathBuf,
    manifest: Value,
    stack: Vec<String>,
    consulted: BTreeSet<PathBuf>,
    cache: BTreeMap<String, Interface>,
    bound: Option<PathBuf>,
}

/// The named types a value of `ty` needs, with the entity of each `Id` that `shapes` declares.
fn references<'a>(ty: &'a TypeRef, shapes: &[ShapeDecl], out: &mut Vec<&'a str>) {
    match ty {
        TypeRef::Named { name } => out.push(name),
        TypeRef::Id { entity } if shapes.iter().any(|s| s.name == *entity) => out.push(entity),
        TypeRef::List { item, .. } => references(item, shapes, out),
        TypeRef::Option { inner } => references(inner, shapes, out),
        _ => (),
    }
}

fn import_types(dst: &mut Interface, src: &Interface, name: &str) -> Result<(), String> {
    let mut todo = vec![name];
    let mut seen = BTreeSet::new();
    while let Some(n) = todo.pop() {
        if !seen.insert(n) {
            continue;
        }
        let origin = src.origins.get(n).unwrap_or(&src.schema.package_id);
        if let Some(declared) = src.schema.enums.iter().find(|e| e.name == n) {
            if let Some(existing) = dst.schema.enums.iter().find(|e| e.name == n) {
                if existing != declared || dst.origins.get(n) != Some(origin) {
                    return Err(format!("ambiguous type {n}"));
                }
            } else {
                dst.schema.enums.push(declared.clone());
                dst.origins.insert(n.to_owned(), origin.clone());
            }
            continue;
        }
        let shape = src
            .schema
            .shapes
            .iter()
            .find(|s| s.name == n)
            .ok_or_else(|| format!("{} exports no type {n}", src.schema.package_id))?;
        if let Some(existing) = dst.schema.shapes.iter().find(|s| s.name == n) {
            if existing != shape || dst.origins.get(n) != Some(origin) {
                return Err(format!("ambiguous type {n}"));
            }
        } else {
            dst.schema.shapes.push(shape.clone());
            dst.origins.insert(n.to_owned(), origin.clone());
        }
        for f in &shape.fields {
            references(&f.ty, &src.schema.shapes, &mut todo)
        }
    }
    Ok(())
}

impl Workspace {
    pub(super) fn read(app: &Path, id: &str) -> Result<(Interface, Vec<PathBuf>), String> {
        Self::read_inputs(app, id, &Target::ALL)
    }
    pub(super) fn read_inputs(
        app: &Path,
        id: &str,
        targets: &[Target],
    ) -> Result<(Interface, Vec<PathBuf>), String> {
        Self::read_within(app, id, targets, None)
    }
    pub(super) fn read_within(
        app: &Path,
        id: &str,
        targets: &[Target],
        bound: Option<&Path>,
    ) -> Result<(Interface, Vec<PathBuf>), String> {
        let app = dunce::canonicalize(app).map_err(|e| e.to_string())?;
        let file = child(&app, "app.json")?;
        let manifest = serde_json::from_slice(&fs::read(&file).map_err(|e| e.to_string())?)
            .map_err(|e| format!("app.json: {e}"))?;
        let mut ws = Workspace {
            app,
            manifest,
            stack: vec![],
            consulted: BTreeSet::new(),
            cache: BTreeMap::new(),
            bound: bound.map(Path::to_owned),
        };
        ws.visit(id)?;
        let mut unit = ws.cache.remove(id).unwrap();
        let slug = slug(id)?;
        let root = ws.app.join("modules").join(slug);
        if let (Some(line), [target]) = (unit.push_line, targets) {
            if refuses_local_push(target.as_str()) {
                return Err(format!(
                    "modules/{slug}/module.contract:{line}:3: {PUSH_REFUSAL}"
                ));
            }
        }
        if !targets.is_empty() {
            unit.schema.providers[0].targets.clear();
            add_sources(&root, targets, &mut unit.schema, &mut ws.consulted)?;
            if let [target] = targets {
                install::document_provider(&mut unit.schema, *target);
            }
        }
        unit.schema.validate().map_err(|errors| {
            format!("{}: {}", root.join("module.contract").display(), errors[0])
        })?;
        Ok((unit, ws.consulted.into_iter().collect()))
    }

    fn visit(&mut self, id: &str) -> Result<(), String> {
        if self.cache.contains_key(id) {
            return Ok(());
        }
        let slug = slug(id)?;
        if !listed(&self.manifest, id) {
            return Err(format!("app.json: add {id} to packages"));
        }
        if self.stack.iter().any(|p| p == id) {
            return Err(format!(
                "module import cycle: {} -> {id}",
                self.stack.join(" -> ")
            ));
        }
        if self.stack.len() >= 64 {
            return Err("module type import depth exceeds 64".into());
        }
        self.stack.push(id.to_string());
        let root = linked::module(&self.app, slug, self.bound.as_deref())?;
        let file = child(&root, "module.contract")?;
        self.consulted.insert(file.clone());
        let text = fs::read_to_string(&file).map_err(|e| format!("{}: {e}", file.display()))?;
        let (mut unit, uses) =
            parse::read(&text, id).map_err(|e| format!("{}: {e}", file.display()))?;
        for import in uses {
            self.visit(&import.path)?;
            let other = &self.cache[&import.path];
            for n in import.names {
                if n.alias.is_some() {
                    return Err(format!(
                        "{}: use the original type name {}",
                        file.display(),
                        n.name
                    ));
                }
                import_types(&mut unit, other, &n.name)
                    .map_err(|e| format!("{}: {e}", file.display()))?;
            }
        }
        for target in Target::ALL {
            unit.schema.providers[0].targets.push(TargetSupport {
                target,
                supported: false,
                min_os: None,
                binding: None,
                refusal_reason: Some("interface only".into()),
                predicates: vec![],
                receipt_class: ReceiptClass::Unattended,
            });
        }
        unit.schema
            .validate()
            .map_err(|errors| format!("{}: {}", file.display(), errors[0]))?;
        parse::named_defaults(&unit).map_err(|e| format!("{}: {e}", file.display()))?;
        self.stack.pop();
        self.cache.insert(id.into(), unit);
        Ok(())
    }
}
