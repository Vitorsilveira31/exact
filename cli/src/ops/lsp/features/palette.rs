//! The design tokens that a Contract file can name.

use super::*;
use contract_lower::var_tokens::Tokens;
use contract_syntax::{Attr, DesignSource, Expr, ThemeDecl};

/// What declares an app's tokens: its design or its inline `theme`, and the
/// designs of its packages (LLP 1121 D11).
pub(super) struct Palette {
    root: PathBuf,
    design: Option<(PathBuf, Arc<str>)>,
    theme: Option<ThemeDecl>,
    /// The theme is from an earlier text, because the block does not parse now.
    theme_is_stale: bool,
    packages: Vec<DesignSource>,
}

pub(super) struct Declaration {
    pub value: String,
    /// The file, line and column, when they are known in the current text.
    place: Option<(PathBuf, u32, u32)>,
}

impl Palette {
    pub fn tokens(&self) -> Tokens {
        let design = self.design.as_ref().map(|(_, text)| text.as_ref());
        Tokens::of(design, &self.packages, self.theme.as_ref())
    }

    /// The declaration the build uses. An app's own token replaces a package's.
    pub fn declaration(
        &self,
        compiler: &mut contract::CompileSession,
        name: &str,
    ) -> Option<Declaration> {
        let theme = self.theme.as_ref().filter(|_| self.design.is_none());
        let named = |entry: &&Attr| entry.name == name;
        if let Some(entry) = theme.and_then(|theme| theme.entries.iter().find(named)) {
            let Expr::Str(value, _) = &entry.value else {
                return None;
            };
            return Some(Declaration {
                value: value.clone(),
                place: (!self.theme_is_stale).then(|| {
                    let Span { line, col, .. } = entry.span;
                    (self.root.clone(), line, col)
                }),
            });
        }
        let own = match &self.design {
            Some((_, text)) => Some((*compiler.parse_design(text).ok()?).clone()),
            None => None,
        };
        let joined = contract_lower::with_package_designs(own, &self.packages)?;
        let token = joined.tokens.into_iter().find(|t| t.name.value == name)?;
        let (file, line) = match contract_lower::package_line(token.name.line) {
            Some((package, line)) => ((&self.packages.get(package)?.path).into(), line),
            None => (self.design.as_ref()?.0.clone(), token.name.line),
        };
        Some(Declaration {
            value: token.value.value,
            place: Some((file, line, token.name.col)),
        })
    }
}

/// The inline `theme` at its lines in `text`. It is parsed alone, because the
/// parser keeps no declarations when the root component has a syntax error.
fn live_theme(text: &str) -> Option<ThemeDecl> {
    let text = text.strip_prefix('\u{feff}').unwrap_or(text);
    let header = |line: &str| {
        line.strip_prefix("theme").is_some_and(|rest| {
            let rest = rest.trim_start();
            rest.is_empty() || rest.starts_with(':') || rest.starts_with("//")
        })
    };
    let start = text.lines().position(header)?;
    let mut lines = text.split_inclusive('\n').skip(start);
    let mut block = "\n".repeat(start) + lines.next()?;
    block.extend(
        lines.take_while(|line| line.starts_with(char::is_whitespace) || line.starts_with("//")),
    );
    completion::parse(&block)?.theme
}

impl Server {
    /// The tokens that `file` can name. The app at `root` may not use the file
    /// yet, so the file's own packages join the app's.
    pub(super) fn palette(&mut self, root: &Path, file: &Path) -> Palette {
        let design = self
            .design_path(root)
            .and_then(|path| Some((path.clone(), self.text(&path)?)));
        let live = self.text(root).and_then(|text| live_theme(&text));
        let theme_is_stale = live.is_none();
        let theme = live.or_else(|| completion::parse(&self.indexed_text(root)?)?.theme);
        let mut packages: Vec<DesignSource> = Vec::new();
        for entry in std::iter::once(root).chain((file != root).then_some(file)) {
            if let Ok(graph) = self.compiler.source_graph_base(entry) {
                for package in graph.package_designs() {
                    if !packages.iter().any(|p| p.path == package.path) {
                        packages.push(package);
                    }
                }
            }
        }
        for package in &mut packages {
            if let Some(path) = canonical(Path::new(&package.path)) {
                if let Some(open) = self.designs.get(&path) {
                    package.text = open.text.to_string();
                }
                package.path = path.display().to_string();
            }
        }
        Palette {
            root: root.to_owned(),
            design,
            theme,
            theme_is_stale,
            packages,
        }
    }

    /// Hover text or the declaration's location for the token `name`.
    pub(super) fn token(&mut self, file: &Path, name: &str, show: bool) -> Option<Value> {
        let root = self.root(file);
        let palette = self.palette(&root, file);
        let found = palette.declaration(&mut self.compiler, name)?;
        if show {
            let kind = palette.tokens().kind(name)?.name();
            return Some(help::hover(format!(
                "token {name}: {kind} = {}",
                found.value
            )));
        }
        let (path, line, col) = found.place?;
        let text = self.text(&path)?;
        let span = Span::at(line, col, col + name.len() as u32, 0);
        let (start, end) = contract::edits::span_byte_range(&text, span)?;
        Some(json!({"uri":self.uri(&path)?,"range":self.range(&text,start,end)}))
    }
}
