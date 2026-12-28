//! A Markdown text's inline atoms (LLP 1045.000 D4, D6 to D8). Layout and paint read one
//! table of faces. Each pill is one unbreakable item in its line.
use super::{markdown, markdown_pieces, owned_text, transform_pieces};
use alloc::{boxed::Box, rc::Rc, string::String, vec::Vec};
use core::{cell::RefCell, fmt::Write};
use exact_core::layout_seam::{AtomSource, MarkdownRuns};
use exact_core::scene_delta::{Properties, TextNode};
use exact_core_plan::{AtomLength, AtomLink, AtomPaint, ColumnLink};
#[cfg(exact_atom_press)]
use exact_markdown::AtomRole;
use exact_markdown::{pieces_with, AtomPiece, Atoms, Piece};
#[cfg(exact_atom_press)]
use exact_plan::Value;
use exact_plan::{value::quote_json, Plan};
use exact_schema::{PropId, INLINE_BOX_TEXT};

pub(crate) struct Reader {
    link: AtomLink,
    // The rows of a list usually share one list of faces.
    held: RefCell<Option<(AtomSource, Rc<Atoms>)>>,
}

impl Reader {
    pub(crate) fn new(columns: Option<&'static ColumnLink>) -> Rc<Self> {
        Rc::new(Self {
            link: columns.map_or(AtomLink::NONE, |c| c.atoms),
            held: Default::default(),
        })
    }

    /// A text draws its atoms once it is given faces, even an empty list. A face matches the
    /// source as written, so `text-transform` changes the pieces.
    fn pieces(&self, text: &str, transform: u8, source: &AtomSource) -> Vec<Piece> {
        if source.kinds.is_empty() || source.faces.is_empty() {
            return markdown_pieces(text, transform);
        }
        let mut held = self.held.borrow_mut();
        let atoms = match held.as_ref().filter(|(key, _)| key == source) {
            Some((_, atoms)) => atoms.clone(),
            None => {
                let atoms = Rc::new(Atoms::parse(&source.kinds, &source.faces));
                *held = Some((source.clone(), atoms.clone()));
                atoms
            }
        };
        let mut pieces = pieces_with(text, &atoms);
        transform_pieces(&mut pieces, transform);
        pieces
    }

    /// The runs layout measures. A pill's run is the object replacement character, the room
    /// beside its label and the label, which the host measures as one box.
    pub(crate) fn runs(self: &Rc<Self>) -> MarkdownRuns {
        let reader = self.clone();
        Rc::new(move |text, style, source| {
            let mut pieces = reader.pieces(text, style.text_transform(), source);
            let atoms = take(&mut pieces);
            let mut runs = markdown::runs(pieces, style);
            for (run, atom) in runs.iter_mut().zip(atoms) {
                if let Some(atom) = atom {
                    let room = reader.room(&source.kinds, &atom, run.size);
                    run.text = alloc::format!("{INLINE_BOX_TEXT}{room}{}", run.text);
                }
            }
            runs
        })
    }

    /// The width beside a pill's label, in points: the inset of each side, then the icon's
    /// side and the gap after it. An icon of -1 is as tall as the font's capitals.
    fn room(&self, kinds: &str, atom: &AtomPiece, size: f32) -> String {
        let room = (self.link.room)(kinds, &atom.kind).unwrap_or_default();
        let length = |[points, em]: AtomLength| points + em * size;
        let inset = length(room.padding.unwrap_or([0., 0.3])) + room.border;
        let (icon, gap) = if atom.icon.is_empty() {
            (0., 0.)
        } else {
            (
                room.icon.map_or(-1., length),
                length(room.gap.unwrap_or([0., 0.25])),
            )
        };
        alloc::format!("{inset} {icon} {gap} ")
    }

    /// A text's pieces, and what paints the atoms among them.
    pub(crate) fn read<'a>(
        &'a self,
        plan: &'a Plan,
        props: &Properties,
        text: &str,
        transform: u8,
        #[cfg(exact_atom_press)] press: bool,
    ) -> (Vec<Piece>, Pills<'a>) {
        let table = |prop| owned_text(props, prop).unwrap_or_default();
        let source = AtomSource {
            kinds: table(PropId::Atoms),
            faces: table(PropId::AtomFaces),
        };
        let mut pieces = self.pieces(text, transform, &source);
        let spoken = pieces
            .iter()
            .any(|piece| piece.atom.is_some())
            .then(|| exact_markdown::spoken(&pieces));
        #[cfg(exact_atom_press)]
        let places = pieces.iter().map(|piece| {
            let place = piece.source.as_ref().filter(|_| press);
            place.map(|place| [place.start, place.end])
        });
        #[cfg(exact_atom_press)]
        let places = places.collect::<Vec<_>>().into_iter();
        let atoms = take(&mut pieces).into_iter();
        let pills = Pills {
            reader: self,
            plan,
            kinds: source.kinds,
            styles: table(PropId::AtomStyles),
            spoken,
            atoms,
            #[cfg(exact_atom_press)]
            places,
            start: 0,
            rows: String::new(),
        };
        (pieces, pills)
    }

    /// What a Markdown field draws its atoms with as its text changes, in JSON: the kinds, the
    /// faces, and a paint row for each kind and then for each face, in the styler's order. A pill
    /// takes the font size of the words around it, so a row holds its room in text of size 0 and,
    /// last, of size 1. A length in between and beyond lies on the line through both.
    pub(crate) fn publish_field(
        &self,
        plan: &Plan,
        row: &TextNode,
        node: u32,
        sides: &mut exact_scene::Sides,
        #[cfg(exact_atom_press)] press: bool,
    ) {
        let wire = self.field(
            plan,
            &row.properties,
            #[cfg(exact_atom_press)]
            press,
        );
        if let Some(wire) = wire {
            crate::publication::insert(sides, exact_scene::MarkdownRuns::new(node), wire);
        }
    }

    fn field(
        &self,
        plan: &Plan,
        props: &Properties,
        #[cfg(exact_atom_press)] press: bool,
    ) -> Option<String> {
        let table = |prop| owned_text(props, prop).filter(|text| !text.is_empty());
        let (kinds, faces) = (table(PropId::Atoms)?, table(PropId::AtomFaces)?);
        let styles = table(PropId::AtomStyles).unwrap_or_default();
        let atoms = Atoms::parse(&kinds, &faces);
        if atoms.kinds.is_empty() {
            return None;
        }
        let plain = atoms.kinds.iter().map(|kind| AtomPiece {
            kind: kind.name.clone(),
            role: kind.role,
            ..AtomPiece::default()
        });
        let faced = atoms.faces.keys().map(|source| alone(&atoms, source));
        let mut out = String::from("[");
        quote_json(&kinds, &mut out);
        out.push(',');
        quote_json(&faces, &mut out);
        out.push_str(",[");
        for (at, atom) in plain.chain(faced).enumerate() {
            out.push_str(if at == 0 { "[0,0," } else { ",[0,0," });
            self.paint(plan, [&kinds, &styles], &atom, 0., &mut out);
            out.push(',');
            quote_json(&self.room(&kinds, &atom, 1.), &mut out);
            #[cfg(exact_atom_press)]
            if press {
                target(&atom, [0, 0], &mut out);
            }
            out.push(']');
        }
        out.push_str("]]");
        Some(out)
    }

    /// What an atom's row holds after its range: its room, its icon, its source and its paint.
    fn paint(
        &self,
        plan: &Plan,
        [kinds, styles]: [&str; 2],
        atom: &AtomPiece,
        size: f32,
        out: &mut String,
    ) {
        let kind = (self.link.paint)(plan, styles, &atom.kind).unwrap_or_default();
        let colour = |face: &str, own: Option<[u32; 2]>| {
            if face.is_empty() {
                own
            } else {
                (self.link.colour)(plan, face).or(own)
            }
        };
        let paint = AtomPaint {
            ink: colour(&atom.color, kind.ink),
            fill: colour(&atom.background_color, kind.fill),
            ..kind
        };
        let (icon, source) = icon(plan, &atom.icon);
        quote_json(&self.room(kinds, atom, size), out);
        write!(out, ",{icon},").unwrap();
        quote_json(&source, out);
        out.push(',');
        quote_json(&atom.source, out);
        let border = (self.link.room)(kinds, &atom.kind).map_or(0., |r| r.border);
        write!(out, ",{border},{}", paint.radius.unwrap_or(-1.)).unwrap();
        for pair in [paint.ink, paint.fill, paint.border] {
            match pair {
                Some([light, dark]) => write!(out, ",[{light},{dark}]"),
                None => write!(out, ",null"),
            }
            .unwrap();
        }
        let direction = match atom.direction.as_str() {
            "ltr" => 1,
            "rtl" => 2,
            _ => 0,
        };
        write!(out, ",{},{direction}", u32::from(paint.underline)).unwrap();
    }
}

/// The atom of a source that stands alone. A token stands between spaces, and at the start of a
/// line it could open a block. In a plain field it can hold what Markdown reads as code or a link.
fn alone(atoms: &Atoms, source: &str) -> AtomPiece {
    let mut pieces = pieces_with(&alloc::format!("a {source} "), atoms).into_iter();
    pieces
        .find_map(|piece| piece.atom)
        .map_or_else(|| atoms.token(source), |atom| *atom)
}

/// What a press on a pill needs: 1 for a button or 2 for a link, and the source's range.
#[cfg(exact_atom_press)]
fn target(atom: &AtomPiece, [start, end]: [u32; 2], out: &mut String) {
    let role = match atom.role {
        AtomRole::None => return,
        AtomRole::Button => 1,
        AtomRole::Link => 2,
    };
    write!(out, ",[{role},{start},{end}]").unwrap();
}

/// The `AtomEvent` of a press, from "start end modifiers", a newline and the pill's source.
#[cfg(exact_atom_press)]
pub(crate) fn press(props: &Properties, value: &str) -> Option<Value> {
    let (place, source) = value.split_once('\n')?;
    let mut place = place.split(' ').map(|part| part.parse::<u32>().ok());
    let [start, end, keys] = [place.next()??, place.next()??, place.next()??];
    let table = |prop| owned_text(props, prop).unwrap_or_default();
    let atoms = Atoms::parse(&table(PropId::Atoms), &table(PropId::AtomFaces));
    let atom = alone(&atoms, source);
    let key = |bit: u32| Value::Bool(keys & bit != 0);
    (atom.source == source && atom.role != AtomRole::None).then(|| {
        Value::record(alloc::vec![
            Value::str(&atom.kind),
            Value::str(source),
            Value::str(&atom.href),
            Value::Number(start.into()),
            Value::Number(end.into()),
            key(1),
            key(2),
            key(4),
            key(8),
        ])
    })
}

/// Take each piece's atom. A pill without a label still needs a place in the text.
fn take(pieces: &mut [Piece]) -> Vec<Option<Box<AtomPiece>>> {
    let atom = |piece: &mut Piece| {
        if piece.atom.is_some() && piece.text.is_empty() {
            piece.text.push('\u{200B}');
        }
        piece.atom.take()
    };
    pieces.iter_mut().map(atom).collect()
}

/// The paint rows of one text's pills.
pub(crate) struct Pills<'a> {
    reader: &'a Reader,
    plan: &'a Plan,
    kinds: String,
    styles: String,
    /// What assistive technology reads of the whole text, when it holds an atom.
    pub(crate) spoken: Option<String>,
    atoms: alloc::vec::IntoIter<Option<Box<AtomPiece>>>,
    /// Each piece's place in the source, for a text that hears a press.
    #[cfg(exact_atom_press)]
    places: alloc::vec::IntoIter<Option<[u32; 2]>>,
    start: usize,
    rows: String,
}

impl Pills<'_> {
    /// Advance past one run's text, and write its row if it is an atom's label.
    pub(crate) fn run(&mut self, size: f32, shown: &str) {
        let (start, length) = (self.start, shown.encode_utf16().count());
        self.start += length;
        #[cfg(exact_atom_press)]
        let place = self.places.next().flatten();
        let Some(Some(atom)) = self.atoms.next() else {
            return;
        };
        let out = &mut self.rows;
        out.push_str(if out.is_empty() { "[[" } else { ",[" });
        write!(out, "{start},{length},").unwrap();
        self.reader
            .paint(self.plan, [&self.kinds, &self.styles], &atom, size, out);
        out.push(',');
        quote_json(&atom.aria_label, out);
        #[cfg(exact_atom_press)]
        if let Some(place) = place {
            target(&atom, place, out);
        }
        out.push(']');
    }

    /// The text's encoded runs, with the rows in JSON after them.
    pub(crate) fn finish(self, runs: String) -> String {
        if self.rows.is_empty() {
            runs
        } else {
            alloc::format!("{runs}\n{}]", self.rows)
        }
    }
}

/// An icon's kind (0 a URL, 1 a bundled file, 2 a platform symbol, 3 none) and its source.
fn icon(plan: &Plan, source: &str) -> (u32, String) {
    if source.is_empty() {
        return (3, String::new());
    }
    let resolved = exact_core_plan::icons::resolve_source(plan, source);
    let source = resolved.as_deref().unwrap_or(source);
    if let Some(symbol) = source.strip_prefix("symbol:") {
        let name = if cfg!(exact_android_canvas) {
            symbol
        } else {
            exact_schema::apple_symbol_name(symbol)
        };
        (2, name.into())
    } else if source.starts_with("https://") || source.starts_with("http://") {
        (0, source.into())
    } else {
        (1, source.into())
    }
}
