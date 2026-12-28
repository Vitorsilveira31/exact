use super::*;
use exact_core::style_ir::{Language, TextFace};

/// Numbers the languages it is asked for, as a platform's shaper does, and keeps what it shapes.
#[derive(Default)]
struct Languages {
    inner: DeterministicShaper,
    tags: Vec<String>,
    shaped: Rc<RefCell<Vec<(String, String)>>>,
    features: Rc<RefCell<Vec<(String, FeatureSetId)>>>,
}

impl Shaper for Languages {
    fn shape(&mut self, req: &ShapeRequest<'_>) -> ShapedRun {
        let tag = match req.lang.0 {
            0 => String::new(),
            n => self.tags[n as usize - 1].clone(),
        };
        let text = req.paragraph[req.target.clone()].to_owned();
        self.features
            .borrow_mut()
            .push((text.clone(), req.features));
        self.shaped.borrow_mut().push((text, tag));
        self.inner.shape(req)
    }
    fn metrics(&mut self, font: FontId) -> FontMetrics {
        self.inner.metrics(font)
    }
    fn fallback(
        &mut self,
        text: &str,
        style: &FontStyle,
        lang: Lang,
    ) -> Vec<(Range<usize>, FontId)> {
        self.inner.fallback(text, style, lang)
    }
    fn word_boundaries(&mut self, text: &str, lang: Lang) -> Option<Segmentation> {
        self.inner.word_boundaries(text, lang)
    }
    fn language(&mut self, tag: &str) -> Lang {
        self.tags.push(tag.into());
        Lang(self.tags.len() as u32)
    }
    fn capabilities(&self) -> ShaperCapabilities {
        self.inner.capabilities()
    }
}

#[test]
fn a_paragraph_and_each_of_its_runs_are_shaped_in_their_language() {
    let shaped = Rc::default();
    let (mut session, root) = label_session_with(Languages {
        shaped: Rc::clone(&shaped),
        ..Default::default()
    });
    let language = |tag| Language::new(exact_schema::Language::parse(tag).bytes());
    let ja = (StylePropId::LANGUAGE, StyleValue::Language(language("ja")));
    let text = label(&mut session, root, "plain", [ja]);
    let seen = || std::mem::take(&mut *shaped.borrow_mut());
    let pair = |text: &str, tag: &str| (text.to_owned(), tag.to_owned());
    assert!(seen().contains(&pair("plain", "ja")));

    let run = |text: &str, tag| OwnedTextRun {
        text: text.into(),
        size: 16.,
        weight: 400,
        language: language(tag),
        ..Default::default()
    };
    let runs = Box::new([run("one", "ja"), run("two", "zh-Hans")]);
    session.turn(|t| t.set_text_runs(text, Some(runs))).unwrap();
    let runs = seen();
    assert!(runs.contains(&pair("one", "ja")), "{runs:?}");
    assert!(runs.contains(&pair("two", "zh-Hans")), "{runs:?}");
}

#[test]
fn a_text_is_shaped_with_the_features_that_its_style_asks_for() {
    let features = Rc::default();
    let (mut session, root) = label_session_with(Languages {
        features: Rc::clone(&features),
        ..Default::default()
    });
    let seen = |text: &str, set| {
        let mut asked = std::mem::take(&mut *features.borrow_mut());
        asked.retain(|(shaped, _)| shaped == text);
        assert!(!asked.is_empty(), "{text} was not shaped");
        assert!(asked.iter().all(|(_, asked)| *asked == set), "{asked:?}");
    };
    let spacing = |px: f32| {
        (
            StylePropId::LETTER_SPACING,
            StyleValue::Factor(px.to_bits()),
        )
    };
    label(&mut session, root, "office", [spacing(0.)]);
    seen("office", FeatureSetId(0));
    let text = label(&mut session, root, "efficient", [spacing(-0.25)]);
    seen("efficient", FeatureSetId::SPACED);
    let tabular = (StylePropId::FONT_VARIANT_NUMERIC, StyleValue::Keyword(1));
    let both = FeatureSetId::SPACED.with(FeatureSetId::TABULAR);
    label(&mut session, root, "0123", [spacing(1.), tabular]);
    seen("0123", both);

    // A run has its own spacing and digits, whatever the paragraph around it has.
    for (word, letter_spacing, numeric, set) in [
        ("plain", 0., 0, FeatureSetId(0)),
        ("wide", 3., 0, FeatureSetId::SPACED),
        ("4567", 0., 1, FeatureSetId::TABULAR),
    ] {
        let run = OwnedTextRun {
            text: word.into(),
            size: 16.,
            weight: 400,
            letter_spacing,
            face: TextFace {
                numeric,
                ..Default::default()
            },
            ..Default::default()
        };
        session
            .turn(|t| t.set_text_runs(text, Some(Box::new([run]))))
            .unwrap();
        seen(word, set);
    }
}
