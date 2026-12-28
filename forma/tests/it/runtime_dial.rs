//! A dial that changes while the app runs (`runtime`, LLP 1172.020 E3): its
//! line, the colours that follow it, the refusals, and the contrast of a pair
//! at each of its values.

use crate::common::vocab;
use exact_color::dial::{Colour, Formula, Hue};
use exact_color::Rgba8;
use exact_forma::{accent_as_text, check, format, white_over};
use exact_forma::{AccentContrast, Folding, Half, Op, Value};

const DIAL: &str = "  hue: number = 295  in 0..360  step=1  runtime persist\n";
const LOBE: &str = "calc(0.11 + 0.1 * pow(max(0, cos((hue - 295) * 1deg)), 3))";

fn design(dials: &str, theme: &str) -> String {
    format!("forma t\n\ndials\n{dials}\ntheme\n{theme}")
}

fn folded(src: &str) -> Folding {
    check(src, &vocab()).unwrap_or_else(|e| panic!("{src}\n{e:?}"))
}

/// The 8-bit colours of `ui.fill`, light then dark, as a plan would hold them.
fn sides(f: &Folding) -> [Half; 2] {
    match f.value("ui.fill", 0) {
        Some(Value::Color(exact_forma::Folded::One(h))) => [h.clone(), h.clone()],
        Some(Value::Color(exact_forma::Folded::Pair(l, d))) => [l.clone(), d.clone()],
        other => panic!("{other:?}"),
    }
}

fn colour(h: &Half) -> Colour {
    match h {
        Half::Dial(f) => f.formula,
        other => panic!("{other:?}"),
    }
}

fn formula(h: &Half) -> Formula {
    match colour(h) {
        Colour::One(formula) => formula,
        mix => panic!("{mix:?}"),
    }
}

fn hex(c: Rgba8) -> String {
    let a = (c.a * 255.0).round() as u8;
    format!("#{:02x}{:02x}{:02x}{a:02x}", c.r, c.g, c.b)
}

/// The step at which `formula` first differs from the colour that `written`
/// gives with the number in the dial's place.
fn differs(formula: Colour, written: &dyn Fn(f64) -> String) -> Option<f64> {
    (0..=360).map(f64::from).find(|&v| {
        let fixed = folded(&format!("forma t\n\ntheme\n  ui.fill = {}\n", written(v)));
        hex(formula.at(v).srgb8()) != sides(&fixed)[0].clip()
    })
}

#[test]
fn a_formula_is_the_colour_written_with_the_number_at_every_step() {
    let lobe =
        |v: f64, peak: f64, n: i32| 0.11 + 0.1 * (v - peak).to_radians().cos().max(0.0).powi(n);
    type Written = Box<dyn Fn(f64) -> String>;
    let forms: [(&str, Written); 7] = [
        ("oklch(0.7 0.1 hue)", Box::new(|v| format!("oklch(0.7 0.1 {v})"))),
        ("oklch(70% 25% hue / 35%)", Box::new(|v| format!("oklch(0.7 0.1 {v} / 0.35)"))),
        ("oklch(0.7 0.1 calc(hue + 60))", Box::new(|v| format!("oklch(0.7 0.1 {})", v + 60.0))),
        ("oklch(0.7 0.1 calc(hue - 60))", Box::new(|v| format!("oklch(0.7 0.1 {})", v - 60.0))),
        ("oklch(0.54 calc(0.11 + 0.1 * pow(max(0, cos((hue - 295) * 1deg)), 3)) hue)", Box::new(move |v| format!("oklch(0.54 {} {v})", lobe(v, 295.0, 3)))),
        ("oklch(0.54 calc(0.11 + 0.1 * max(0, cos((hue - 295) * 1deg))) hue)", Box::new(move |v| format!("oklch(0.54 {} {v})", lobe(v, 295.0, 1)))),
        // The constant parts written with a token, a dial and `calc()`.
        ("oklch(calc(tone / 100) calc(0.01 + 0.1 + 0.05 * 2 * pow(max(0, cos((hue - calc(shift * 5 - 5)) * 1deg)), 6 / 2)) calc(hue + shift / 2))", Box::new(move |v| format!("oklch(0.54 {} {})", lobe(v, 295.0, 3), v + 30.0))),
    ];
    for (form, written) in &forms {
        let dials = format!("{DIAL}  shift: number = 60  in 0..90\n");
        let theme =
            format!("  ui.fill = {form}\n  tone = calc(shift - 6)\n  gap = calc(shift * 1px)\n");
        let f = folded(&design(&dials, &theme));
        let read = formula(&sides(&f)[0]);
        assert_eq!(
            differs(Colour::One(read), written),
            None,
            "{form}: {read:?}"
        );
        assert_eq!(Formula::parse(&read.css("hue")), Some((read, "hue")));
    }
    // CSS writes a zero without its sign, so a formula holds none either.
    for (form, text) in [
        ("oklch(0.5 calc(0.1 + -0 * max(0, cos((hue - 5) * 1deg))) hue)", "oklch(0.5 0.1 var(--exact-dial-hue))"),
        ("oklch(-0 -0 calc(hue + -0) / -0)", "oklch(0 0 var(--exact-dial-hue) / 0)"),
        ("oklch(0.5 calc(-0 + 0.1 * max(0, cos((hue - -0) * 1deg))) hue)", "oklch(0.5 calc(0 + 0.1 * max(0, cos((var(--exact-dial-hue) - 0) * 1deg))) var(--exact-dial-hue))"),
    ] {
        let read = formula(&sides(&folded(&design(DIAL, &format!("  ui.fill = {form}\n"))))[0]);
        let (back, _) = Formula::parse(text).unwrap();
        assert_eq!(read.css("hue"), text);
        // `Debug` tells -0 from 0, which `==` does not.
        assert_eq!(format!("{read:?}"), format!("{back:?}"), "{form}");
    }
    // What the comparison is there to refuse: the lobe without its power,
    // and with its peak on the other side.
    let read = formula(
        &sides(&folded(&design(
            DIAL,
            &format!("  ui.fill = oklch(0.54 {LOBE} hue)\n"),
        )))[0],
    );
    for wrong in [
        Formula { n: 1, ..read },
        Formula {
            peak: -295.0 + 90.0,
            ..read
        },
        Formula {
            hue: Hue::Own(1.0),
            ..read
        },
    ] {
        assert!(
            differs(Colour::One(wrong), &forms[4].1).is_some(),
            "{wrong:?}"
        );
    }
}

/// A mix with the dial is, at every step, the mix of the same colours written with the number.
#[test]
fn a_mix_is_the_mix_written_with_the_number_at_every_step() {
    for mix in [
        "color-mix(in oklch, oklch(0.5 0.1 240), oklch(0.5 0.1 hue) 15%)",
        "color-mix(in oklch longer hue, oklch(0.5 0.1 hue) 30%, #336699)",
        "color-mix(in oklab, oklch(0.5 0.1 hue), white 92%)",
        "color-mix(oklch(0.5 0.1 hue), transparent)",
        "color-mix(in srgb, oklch(0.5 0.1 hue / 0.5) 20%, rgb(200 40 60 / 0.8) 30%)",
        "color-mix(in lch, oklch(0.5 0.1 calc(hue + 60)), oklch(0.9 0.02 hue) 40%)",
        "color-mix(in hsl, oklch(0.5 0.1 hue), #336699)",
        "color-mix(in hwb decreasing hue, #808080, oklch(0.6 0.05 hue))",
        "color-mix(in display-p3, black 0%, oklch(0.5 0.1 hue))",
        "color-mix(in oklab, oklch(0.5 0.1 hue), hsl(210 50% 40%))",
        "color-mix(in hsl, oklch(0.5 0.1 hue), hsl(210 0% 40% / 0.5) 30%)",
        "color-mix(in hwb, hwb(210 20% 40%) -0%, oklch(0.5 0.1 hue))",
    ] {
        let read = colour(&sides(&folded(&design(DIAL, &format!("  ui.fill = {mix}\n"))))[0]);
        let written = |v: f64| {
            let text = mix
                .replace("calc(hue", "calc(HUE")
                .replace(" hue)", &format!(" {v})"));
            text.replace("0.1 hue /", &format!("0.1 {v} /"))
                .replace("HUE", &v.to_string())
        };
        assert!(!written(5.0).contains("1 hue"), "{}", written(5.0));
        assert_eq!(differs(read, &written), None, "{mix}: {read:?}");
        assert_eq!(Colour::parse(&read.css("hue")), Some((read, "hue")));
        let other = |v: f64| written(v).replace("oklch(0.5 0.1", "oklch(0.55 0.1");
        assert!(mix.contains("hwb") || differs(read, &other).is_some());
    }
    // A fixed colour past its range is kept as CSS text holds it. The preview, the export and
    // the hosts then show one colour at the default.
    for fixed in [
        "oklch(from #ffeedd calc(l + 0.3) c h)",
        "lab(from #ffeedd calc(l + 40) a b)",
    ] {
        let theme = format!("  ui.fill = color-mix(in oklab, oklch(0.5 0.1 hue), {fixed})\n");
        let [side, _] = sides(&folded(&design(DIAL, &theme)));
        assert_eq!(side.css(), colour(&side).at(295.0).css(), "{fixed}");
    }
    // Only the side of a scheme that follows is a formula, and a token can name the colours.
    let theme = "  base = oklch(0.5 0.1 hue)\n  soft = light-dark(base, #111111)\n  ui.fill = color-mix(in oklab, soft 60%, #ffffff)\n  ink = #ffffff  pair=ui.fill\n";
    let f = folded(&design(DIAL, theme));
    let [light, dark] = sides(&f);
    assert_eq!(
        colour(&light).css("hue"),
        "color-mix(in oklab, oklch(0.5 0.1 var(--exact-dial-hue)) 60%, color(srgb 1 1 1) 40%)"
    );
    assert!(!matches!(dark, Half::Dial(_)), "{dark:?}");
    // The contrast of a pair is read at each step of a mix too.
    let [warning] = f.warnings.as_slice() else {
        panic!("{:?}", f.warnings);
    };
    assert!(warning.message.contains("of 361 values"), "{warning:?}");
}

#[test]
fn each_scheme_and_mode_keeps_its_own_formula() {
    let src = "forma t\n\naxes\n  tone = calm | loud\n\ndials\n  hue: number = 295  in 0..360  step=1  runtime\n\ntheme\n  ui.fill = light-dark(oklch(0.5 0.1 hue), oklch(0.8 0.05 hue))\n    when tone=loud: light-dark(#ffffff, oklch(0.8 0.2 hue))\n  ui.link = ui.fill\n";
    let f = folded(src);
    for name in ["ui.fill", "ui.link"] {
        let text = |tuple: usize| match f.value(name, tuple) {
            Some(Value::Color(c)) => c.formula(&|_| "hue".into()),
            other => panic!("{other:?}"),
        };
        assert_eq!(text(0), "light-dark(oklch(0.5 0.1 var(--exact-dial-hue)), oklch(0.8 0.05 var(--exact-dial-hue)))");
        assert_eq!(
            text(1),
            "light-dark(#ffffffff, oklch(0.8 0.2 var(--exact-dial-hue)))"
        );
    }
}

#[test]
fn the_intermediate_form_says_the_dial_and_the_formulas() {
    let theme = "  ui.fill = light-dark(oklch(0.5 0.1 hue), #000000)\n  ink = #ffffff\n";
    let ir = folded(&design(DIAL, theme)).ir();
    for said in [
        r#""meta": {"step": "1"}, "runtime": true, "persist": true}"#,
        r##""values": ["light-dark(oklch(0.5 0.1 295), #000000ff)"], "formulas": ["light-dark(oklch(0.5 0.1 var(--exact-dial-hue)), #000000ff)"], "entries": null, "dials": ["hue"]"##,
        r##""values": ["#ffffffff"], "entries": null"##,
    ] {
        assert!(ir.contains(said), "{said}\n{ir}");
    }
    // Without the word, the design is what it was.
    let fixed = folded(&design(&DIAL.replace("  runtime persist", ""), theme)).ir();
    for word in ["runtime", "persist", "formulas", "var("] {
        assert!(!fixed.contains(word), "{word}\n{fixed}");
    }
}

/// The one diagnostic of a design, with its line.
fn refusal(src: &str) -> (&'static str, u32, String) {
    match check(src, &vocab()).unwrap_err().as_slice() {
        [d] => (d.id, d.line, d.message.clone()),
        all => panic!("{src}\n{all:?}"),
    }
}

#[test]
fn a_run_time_dial_needs_a_range_whose_every_step_the_check_can_read() {
    let theme = "  ui.fill = oklch(0.5 0.1 hue)\n";
    let needs = "changes while the app runs, so its line needs a range and a step: ";
    for (line, why) in [
        ("hue: number = 295  runtime", format!("`hue` {needs}`hue: number = 295  in 0..360  step=1  runtime`")),
        ("hue: number = 5  in 0..10  runtime", format!("`hue` {needs}`hue: number = 5  in 0..10  step=1  runtime`")),
        ("hue: number = 5  step=2  runtime", format!("`hue` {needs}`hue: number = 5  in 0..360  step=2  runtime`")),
        ("hue: number = 5  in 0..10  step=0  runtime", "`step=0`: the step of `hue`, which changes while the app runs, is a number above 0".into()),
        ("hue: number = 5  in 0..10  step=-1  runtime", "`step=-1`: the step of `hue`, which changes while the app runs, is a number above 0".into()),
        ("hue: number = 6  in 0..10  step=3  runtime", "`in 0..10` does not end on a step of `hue`, which changes while the app runs: from 0, each step adds 3".into()),
        ("hue: number = 5  in 0..9  step=3  runtime", "`hue`'s default `5` is not on a step: from 0, each step adds 3".into()),
        ("hue: number = inherit  in 0..9  step=3  runtime", "`hue`'s default `inherit` is not on a step: from 0, each step adds 3".into()),
        ("hue: number = 0  in 0..1000  step=1  runtime", "`hue` has 1001 values: a dial that changes while the app runs has at most 1000, so that the check looks at each; use a larger step".into()),
        ("hue: length = 5px  in 0px..10px  step=1  runtime", "`hue` is a length: only a `number` dial can change while the app runs".into()),
        ("hue: color = #ff0000  runtime", "`hue` is a color: only a `number` dial can change while the app runs".into()),
        ("hue: number = 5  in 0..10  step=1  persist", "`hue` has `persist` without `runtime`: only a dial that changes while the app runs has a value to keep".into()),
    ] {
        let src = design(&format!("  {line}\n"), theme);
        assert_eq!(refusal(&src), ("forma-dial-runtime", 4, why), "{line}");
    }
    // Decimal steps, a range that starts off 0, and as many values as may be.
    for line in [
        "hue: number = 0.7  in 0..1  step=0.1  runtime",
        "hue: number = -9.1  in -10..350  step=0.9  runtime",
        "hue: number = 999  in 0..999  runtime step=1",
    ] {
        folded(&design(&format!("  {line}\n"), theme));
    }
    // What any dial refuses stays its own refusal.
    let (id, ..) = refusal(&design(
        "  hue: number = 400  in 0..360  step=1  runtime\n",
        theme,
    ));
    assert_eq!(id, "forma-dial-range");
}

#[test]
fn the_words_stand_alone_on_a_dials_line() {
    let theme = "  ui.fill = oklch(0.5 0.1 hue)\n";
    let src = design("  hue: number = 5  in 0..10  step=1  runtime=true\n", theme);
    let (id, line, why) = refusal(&src);
    assert_eq!((id, line), ("forma-syntax", 4));
    assert_eq!(why, "`runtime=true`: `runtime` is written alone");
    // A component's param has neither word.
    let param =
        "forma t\n\ncomponent Card\n  params\n    gap: length = 8px  in 0px..9px  step=1  runtime\n";
    assert_eq!(refusal(param).0, "forma-syntax");
}

#[test]
fn only_a_colour_in_a_known_form_follows_the_dial() {
    let only = |token: &str| {
        format!(
            "`{token}` reads `hue`, which changes while the app runs. Only a colour can follow it"
        )
    };
    let form = "`x.y` uses `hue` in a form that the hosts do not compute. Write `oklch(L C hue)`, with `calc(c0 + c1 * pow(max(0, cos((hue - peak) * 1deg)), n))` for a chroma that depends on it";
    let mix = "`x.y` mixes `hue` in with `color-mix()`, in a form that the hosts do not compute. Mix two colours that are each fixed or `oklch(L C hue)`, with a share above 0%";
    let lobe = |from: &str, to: &str| {
        assert!(LOBE.contains(from), "{from}");
        format!("oklch(0.5 {} hue)", LOBE.replacen(from, to, 1))
    };
    let cases: Vec<(String, &str)> = vec![
        // A lightness, an opacity, and a chroma or a hue of another shape.
        ("oklch(calc(hue / 360) 0.1 240)".into(), form),
        ("oklch(calc(hue / 360) 0.1 hue)".into(), form),
        ("oklch(0.5 0.1 hue / calc(hue / 360))".into(), form),
        ("oklch(0.5 calc(hue / 3600) hue)".into(), form),
        ("oklch(0.5 0.1 calc(hue * 2))".into(), form),
        ("oklch(0.5 0.1 calc(60 - hue))".into(), form),
        ("oklch(0.5 0.1 calc(hue + 60 - hue))".into(), form),
        ("oklch(0.5 0.1 calc(hue + 60deg))".into(), form),
        (format!("oklch(0.5 {LOBE} 240)"), form),
        (lobe(", 3)", ", 9)"), form),
        (lobe(", 3)", ", 0)"), form),
        (lobe(", 3)", ", 2.5)"), form),
        (lobe("1deg", "2deg"), form),
        (lobe("1deg", "1rad"), form),
        (lobe("max(0", "max(0.1"), form),
        (lobe("hue - ", "hue + "), form),
        // Below 0 at the lobe's foot, and at its peak.
        (lobe("0.11", "-0.01"), form),
        (lobe("+ 0.1", "+ -0.2"), form),
        // Near misses of the lobe: a term that `*` does not bind to it, and
        // a lobe taken away, divided, doubled or in another order.
        (lobe("+ 0.1 *", "+ 0.1 - 0.05 *"), form),
        (lobe("0.11 + 0.1 *", "0.21 - 0.05 *"), form),
        (lobe("+ 0.1 *", "+ 0.1 /"), form),
        (lobe("+ 0.1 *", "+"), form),
        (lobe("0.11 + ", ""), form),
        (lobe(", 3))", ", 3) * 2)"), form),
        (lobe(", 3))", ", 3) - 0.01)"), form),
        (lobe("(hue - 295)", "(hue - 295 - 5)"), form),
        (lobe("(hue - 295)", "(295 - hue)"), form),
        (lobe("* 1deg", "/ 1deg"), form),
        (lobe("* 1deg", "* 1deg + 5deg"), form),
        (lobe("max(0, ", "max(0, 0.5, "), form),
        (lobe("max(", "min("), form),
        (lobe("+ 0.1 *", "+ 0.1 * cos(hue * 1deg) *"), form),
        ("oklch(pow(hue, 2) 0.1 hue)".into(), form),
        ("oklch(0.5 0.1 hue / pow(hue, 2))".into(), form),
        (lobe("cos(", "sin("), form),
        ("oklch(0.5 0.1 calc(hue + 60 - 30))".into(), form),
        ("oklch(0.5 0.1 calc(hue / 2))".into(), form),
        // Another function, and a colour computed from one that follows.
        ("oklch(from red l c hue)".into(), form),
        ("oklch(from ui.fill l c h)".into(), form),
        ("lch(50 30 hue)".into(), form),
        ("contrast-color(ui.fill)".into(), form),
        (
            "hue".into(),
            "`x.y` reads `hue`, which changes while the app runs. Only a colour can follow it",
        ),
        // A mix of three colours, of one, of another mix, and of nothing.
        (
            "color-mix(in oklab, oklch(0.5 0.1 240), ui.fill, white)".into(),
            mix,
        ),
        ("color-mix(in oklab, ui.fill)".into(), mix),
        ("color-mix(in oklab, ui.mix, white)".into(), mix),
        ("color-mix(in oklab, ui.fill 0%, white 0%)".into(), mix),
        // A share is a number of the design.
        (
            "color-mix(in oklab, ui.fill calc(hue * 1%), white)".into(),
            form,
        ),
    ];
    for (value, why) in cases {
        let theme = format!("  ui.fill = oklch(0.5 0.1 hue)\n  ui.mix = color-mix(in oklab, ui.fill, black)\n  x.y = {value}\n");
        let (id, line, said) = refusal(&design(DIAL, &theme));
        assert_eq!(
            (id, line, said.as_str()),
            ("forma-dial-runtime", 9, why),
            "{value}"
        );
    }
    for (line, name) in [
        ("radius.card = calc(hue * 1px)", "radius.card"),
        ("turn = calc(hue + 60)", "turn"),
        ("lift: box-shadow = 0 1px 2px oklch(0.5 0.1 hue)", "lift"),
        ("lift: box-shadow = 0 1px 2px ui.fill", "lift"),
    ] {
        let theme = format!("  ui.fill = oklch(0.5 0.1 hue)\n  {line}\n");
        let (id, at, said) = refusal(&design(DIAL, &theme));
        assert_eq!(
            (id, at, said),
            ("forma-dial-runtime", 8, only(name)),
            "{line}"
        );
    }
}

#[test]
fn a_when_line_is_refused_at_its_own_line() {
    let src = "forma t\n\naxes\n  tone = calm | loud\n\ndials\n  hue: number = 295  in 0..360  step=1  runtime\n\ntheme\n  ui.fill = oklch(0.5 0.1 hue)\n    when tone=loud: oklch(0.5 0.1 calc(hue * 2))\n";
    let (id, line, _) = refusal(src);
    assert_eq!((id, line), ("forma-dial-runtime", 11));
}

#[test]
fn a_token_and_its_pair_follow_one_dial() {
    let dials = format!("{DIAL}  tint: number = 5  in 0..360  step=5  runtime\n");
    let two = |token: &str| {
        format!("`{token}` reads `hue` and `tint`. A token, and a token with its `pair`, can follow one run-time dial")
    };
    for (theme, line) in [
        ("  a = oklch(0.5 0.1 hue)\n  b = oklch(0.5 0.1 tint)\n  x.y = light-dark(oklch(0.5 0.1 hue), oklch(0.5 0.1 tint))\n", 10),
        ("  a = oklch(0.5 0.1 hue)\n  b = oklch(0.5 0.1 tint)\n  x.y = light-dark(a, b)\n", 10),
        ("  a = oklch(0.5 0.1 hue)\n  b = oklch(0.5 0.1 tint)\n  x.y = color-mix(in oklch, b, a 15%)\n", 10),
        ("  b = oklch(0.5 0.1 tint)\n  x.y = oklch(0.5 0.1 hue / calc(tint / 360))\n", 9),
        ("  x.y = oklch(0.3 0.1 hue)  pair=b\n  b = oklch(0.9 0.1 tint)\n", 8),
    ] {
        let (id, at, said) = refusal(&design(&dials, theme));
        assert_eq!((id, at, said), ("forma-dial-runtime", line, two("x.y")), "{theme}");
    }
    // Two tokens, each with its own, are no pair.
    folded(&design(
        &dials,
        "  a = oklch(0.5 0.1 hue)\n  b = oklch(0.5 0.1 tint)\n",
    ));
}

#[test]
fn no_colour_role_but_the_accent_can_follow() {
    for role in ["LinkText", "-exact-secondary-label"] {
        let (id, line, why) = refusal(&design(DIAL, &format!("  {role} = oklch(0.5 0.1 hue)\n")));
        assert_eq!((id, line), ("forma-dial-runtime", 7));
        assert_eq!(why, format!("`{role}` replaces a colour role and cannot follow `hue` yet. Give the colour a name of its own, such as `accent.fill`"));
    }
}

/// The two warnings name the step where the accent has its lowest contrast, which the default
/// does not have.
#[test]
fn the_accent_is_judged_at_every_step() {
    let accent = |side: &str| folded(&design(DIAL, &format!("  AccentColor = {side}\n")));
    let at = |low: &AccentContrast| (low.dark, low.at.clone().unwrap());
    let both = "light-dark(oklch(0.54 0.21 hue), oklch(0.8 0.15 hue))";
    let sides = [(0.54, 0.21), (0.8, 0.15)];
    // Every step, by the formulas written out by hand.
    let lowest = |under: [&str; 2]| {
        let steps = (0..=360).flat_map(|hue| [0, 1].map(|side| (f64::from(hue), side)));
        let hex = |c: Rgba8| format!("#{:08x}", c.packed());
        let read = steps.map(|(hue, side)| {
            let (l, c) = sides[side];
            let ink = exact_color::Wide::new(exact_color::Space::Oklch, [l, c, hue], 1.0);
            let ratio = exact_forma::ratio(&hex(ink.srgb8()), under[side]).unwrap();
            ((ratio * 100.).floor() / 100., side == 1, hue)
        });
        read.reduce(|a, b| if b.0 < a.0 { b } else { a }).unwrap()
    };
    for (low, under) in [
        (
            white_over(&accent(both), "AccentColor").unwrap(),
            ["#ffffff", "#ffffff"],
        ),
        (
            accent_as_text(&accent(both)).unwrap(),
            ["#ffffff", "#121212"],
        ),
    ] {
        let (ratio, dark, hue) = lowest(under);
        assert!((low.ratio - ratio).abs() < 1e-9, "{} {ratio}", low.ratio);
        assert_eq!(at(&low), (dark, ("hue".to_owned(), hue)));
        assert_ne!(hue, 295.0, "the default");
        let scheme = if dark { "dark" } else { "light" };
        assert_eq!(low.place(), format!("{scheme} at hue={hue}"));
    }
    let fixed = accent("light-dark(#c8102e, #ff453a)\n  ui.fill = oklch(0.5 0.1 hue)");
    for low in [white_over(&fixed, "AccentColor"), accent_as_text(&fixed)] {
        assert_eq!(low.unwrap().at, None);
    }
}

/// The settled palette but its mixed colour, `primary.fill`'s light side at
/// `lightness`.
fn palette(lightness: &str) -> String {
    design(
        DIAL,
        &format!(
            "  bg.page = light-dark(oklch(0.985 0.005 hue), oklch(0.17 0.015 hue))
  text.primary = light-dark(oklch(0.25 0.03 hue), oklch(0.93 0.015 hue))  pair=bg.page
  primary.fill = light-dark(oklch({lightness} {LOBE} hue), oklch(0.8 0.15 hue))
  primary.on-fill = light-dark(#ffffff, oklch(0.2 0.03 hue))  pair=primary.fill
"
        ),
    )
}

#[test]
fn a_pair_is_read_at_every_value_of_the_dial() {
    assert_eq!(folded(&palette("0.54")).warnings, []);
    let warned = folded(&palette("0.57")).warnings;
    let [w] = warned.as_slice() else {
        panic!("{warned:?}");
    };
    assert_eq!((w.id, w.line), ("forma-contrast", 10));
    assert_eq!(w.message, "`primary.on-fill` on `primary.fill` is 4.13:1 in light at hue=187: below 4.5:1, WCAG's ratio for text, at 169 of 361 values");
    // Neither the default alone nor every fifth value shows it.
    let fixed = palette("0.57")
        .replace(LOBE, "0.21")
        .replace("  runtime persist", "");
    assert_eq!(folded(&fixed).warnings, []);
    let fifth = folded(&palette("0.57").replace("step=1", "step=5")).warnings;
    assert!(!fifth[0].message.contains("hue=187"), "{fifth:?}");
}

#[test]
fn a_pair_is_read_in_every_mode() {
    let src = palette("0.54")
        .replace("dials\n", "axes\n  tone = calm | loud\n\ndials\n")
        .replace(
            "  primary.on-fill",
            "    when tone=loud: light-dark(oklch(0.57 calc(0.11 + 0.1 * pow(max(0, cos((hue - 295) * 1deg)), 3)) hue), oklch(0.8 0.15 hue))\n  primary.on-fill",
        );
    let warned = folded(&src).warnings;
    assert_eq!(warned.len(), 1, "{warned:?}");
    assert!(
        warned[0]
            .message
            .contains("is 4.13:1 in tone=loud, light at hue=187: "),
        "{warned:?}"
    );
}

#[test]
fn the_words_survive_the_formatter_and_a_new_default() {
    let messy = "forma t\ndials\n  hue:number=295 in 0 .. 360 step=1 runtime   persist  // picked\ntheme\n  ui.fill = oklch(0.5 0.1 hue)\n";
    let tidy = "forma t\n\ndials\n  hue: number = 295  in 0..360  step=1  runtime persist  // picked\n\ntheme\n  ui.fill = oklch(0.5 0.1 hue)\n";
    assert_eq!(format(messy).unwrap(), tidy);
    assert_eq!(format(tidy).unwrap(), tidy);
    let set = |value: &str| {
        let op = Op::SetDial {
            name: "hue".into(),
            value: value.into(),
        };
        exact_forma::apply(tidy, &op, &vocab())
    };
    let edited = set("120").unwrap().text;
    assert_eq!(edited, tidy.replace("295", "120"));
    assert!(set("120.5").is_err());
    // A value edit changes no word of the line, on a dial with or without it.
    for text in [tidy.to_owned(), tidy.replace("  runtime persist", "")] {
        for value in ["200 runtime", "200 persist", "200 runtime persist"] {
            let op = Op::SetDial {
                name: "hue".into(),
                value: value.into(),
            };
            let refused = exact_forma::apply(&text, &op, &vocab()).unwrap_err();
            assert_eq!(
                refused[0].message,
                format!("`{value}`: a value alone, with no comment, metadata or range after it")
            );
        }
    }
    // An export and every reader of a colour see the one at the default.
    let f = folded(&edited);
    let fixed = folded(&edited.replace("  runtime persist", ""));
    assert_eq!(sides(&f)[0].css(), "oklch(0.5 0.1 120)");
    assert_eq!(sides(&f)[0].clip(), sides(&fixed)[0].clip());
    let exported = |f: &Folding| {
        let text = exact_forma::export::dtcg(f, &vocab()).unwrap();
        text.lines()
            .filter(|l| !l.contains("digest"))
            .collect::<Vec<_>>()
            .join("\n")
    };
    assert_eq!(exported(&f), exported(&fixed));
}

/// A wide bound on the check of a large palette: a check of the whole design
/// for each value would take many times it.
#[test]
fn a_large_palette_checks_quickly() {
    let mut theme = String::new();
    for i in 0..20 {
        theme +=
            &format!("  bg.b{i} = light-dark(oklch(0.98{i} 0.005 hue), oklch(0.1{i} 0.015 hue))\n");
    }
    for i in 0..40 {
        theme += &format!("  ink.i{i} = light-dark(oklch(0.2{i} {LOBE} hue), oklch(0.9{i} 0.03 hue))  pair=bg.b{}\n", i % 20);
    }
    let src = design(DIAL, &theme);
    let started = std::time::Instant::now();
    let f = folded(&src);
    let took = started.elapsed();
    assert_eq!((f.tokens.len(), f.warnings.len()), (60, 0));
    println!("{took:?}");
    assert!(took.as_secs() < 5, "{took:?}");
}
