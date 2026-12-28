// A chart whose loops stand in a translated group, and the shapes that each of its states draws.

struct Series {
    id: &'static str,
    x: u32,
    r: u32,
    hot: bool,
    ticks: &'static [u32],
}

/// What an item draws in the translated group. Capitals stand for its values.
const ITEM: &str = r##"          circle cx=X cy=8 r=R fill=FILL
          g transform="translate(0 16)" stroke=INK:
            path d=`M0 8H${X}` stroke-width=2 stroke-dasharray=`${R} 2`
"##;
/// The colours of an item that is hot, and of one that is not.
const FILL: [&str; 2] = ["\"#d62728\"", "\"#1f77b4\""];
const INK: [&str; 2] = ["\"#9467bd\"", "\"#ff7f0e\""];
const TICK: &str = "            line x1=AT y1=0 x2=AT y2=6 stroke-width=R\n";

fn drawing(items: &str) -> String {
    format!(
        r##"      svg width=120 height=80 viewBox="0 0 60 40" testId="chart":
        rect width=60 height=6 fill="#888888"
        g transform="translate(6 8)" opacity=0.5:
{items}          rect x=20 y=4 width=6 height=6 fill="#2ca02c"
        circle cx=50 cy=30 r=3 fill="#000000"
"##
    )
}

fn series() -> Vec<Vec<Series>> {
    let a = |r| Series { id: "a", x: 14, r, hot: true, ticks: &[2, 9] };
    let b = |ticks| Series { id: "b", x: 20, r: 6, hot: false, ticks };
    let c = Series { id: "c", x: 34, r: 3, hot: true, ticks: &[30] };
    vec![
        vec![a(4), b(&[14])],
        vec![a(7), b(&[14])],
        vec![b(&[14]), a(7)],
        vec![b(&[14, 40])],
        vec![],
        vec![c, b(&[40])],
    ]
}

/// The app. The button `show1` brings its second state, and so on.
pub fn app() -> String {
    let list = |series: &Vec<Series>| {
        let one =
            |s: &Series| format!("Series(id={:?}, x={}, r={}, hot={}, ticks={:?})", s.id, s.x, s.r, s.hot, s.ticks);
        format!("[{}]", series.iter().map(one).collect::<Vec<_>>().join(", "))
    };
    let (names, values) = (["X", "R", "AT"], ["s.x", "s.r", "n"]);
    let choice = |[hot, cold]: [&str; 2]| format!("(s.hot ? {hot} : {cold})");
    let colours = |text: &str| text.replace("FILL", &choice(FILL)).replace("INK", &choice(INK));
    let bound = |text: &str| names.iter().zip(values).fold(text.to_owned(), |text, (from, to)| text.replace(from, to));
    let bound = |text: &str| colours(&bound(text));
    let deeper = |text: String| text.lines().map(|line| format!("  {line}\n")).collect::<String>();
    let ticks = format!("            for n in s.ticks key=n:\n{}", deeper(bound(TICK)));
    let each = format!("          for s in series key=s.id:\n{}", deeper(bound(ITEM) + &ticks));
    let states = series();
    let mut source = format!(
        "type Series = {{ id: string, x: number, r: number, hot: bool, ticks: number[] }}\ncomponent App:\n  state series: Series[] = {}\n",
        list(&states[0])
    );
    for (i, state) in states.iter().enumerate().skip(1) {
        source += &format!("  action show{i}():\n    series = {}\n", list(state));
    }
    source += &format!("  view:\n    column align-items=\"start\":\n{}", drawing(&each));
    for i in 1..states.len() {
        source += &format!("      button \"{i}\" press=show{i} testId=\"show{i}\"\n");
    }
    source
}

/// An app for each state, without loops.
pub fn stills() -> Vec<String> {
    let item = |s: &Series| {
        let written = |text: &str| {
            text.replace("${X}", &s.x.to_string())
                .replace("${R}", &s.r.to_string())
                .replace("X", &s.x.to_string())
                .replace("R", &s.r.to_string())
                .replace("FILL", FILL[usize::from(!s.hot)])
                .replace("INK", INK[usize::from(!s.hot)])
        };
        written(ITEM) + &s.ticks.iter().map(|n| written(TICK).replace("AT", &n.to_string())).collect::<String>()
    };
    let still = |state: &Vec<Series>| {
        let items: String = state.iter().map(item).collect();
        format!("component App:\n  view:\n    column align-items=\"start\":\n{}", drawing(&items))
    };
    series().iter().map(still).collect()
}
