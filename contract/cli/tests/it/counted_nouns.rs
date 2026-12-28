use super::*;

/// One screen over a count and a name, its view's lines at 9 on, with a
/// `fn` on line 1 for the cases that need one.
fn counted(view: &str, function: &str) -> String {
    let view: String = view.lines().map(|l| format!("      {l}\n")).collect();
    format!(
        "{function}\ntype Event = {{\n  going: number,\n  capacity: number,\n}}\ncomponent App\n  state known = 1\n  state total = 3\n  state name = \"One\"\n  state events = [Event(going=3, capacity=4)]\n  view\n    column\n{view}"
    )
}

#[test]
fn a_count_before_a_plural_noun_is_named_with_its_repair() {
    // flashcards' and event-rsvp's lines: the noun fixed, the count
    // free to be 1, under a choice made on something else.
    let cards = counted(
        "text (known == total ? \"You worked through every card.\" : `${total - known} cards to keep practicing next time.`)",
        "",
    );
    assert_eq!(warned(&cards), [(COUNT_PLURAL.to_string(), 13)]);
    let (_, warnings) = contract::compile_warned(&cards);
    assert!(
        warnings[0]
            .message
            .starts_with("this count reads \"1 cards\" when it is 1")
            && warnings[0]
                .message
                .contains("`${n} ${n == 1 ? \"card\" : \"cards\"}`")
            && warnings[0].message.contains("`contract vocab plural`"),
        "{warnings:?}"
    );
    let spots = counted(
        "for e in events key=e.going\n  text (e.going >= e.capacity ? \"Full · no spots left\" : `${e.going} going · ${e.capacity - e.going} spots left`)",
        "",
    );
    assert_eq!(warned(&spots), [(COUNT_PLURAL.to_string(), 14)]);
    for (view, function) in [
        ("text `${events.length} events`", ""),
        ("text `${known} of ${total} cards`", ""),
        ("text `This week ${total} events`", ""),
        ("text `This week ${total + 1} events`", ""),
        ("text `Save ${total} cards`", ""),
        // One is in the branch that is taken for a small count.
        ("text (total > 12 ? \"Many\" : `${total} cards`)", ""),
        ("if total < 12\n  text `${total} cards`", ""),
        ("if total > 12\n  text `${known} cards`", ""),
        ("text (total < 0 ? `${0 - total} days late` : \"\")", ""),
        // `-1` stands for "none" in another number.
        ("text (known == -1 ? \"\" : `${total} cards`)", ""),
        (
            "text daysText(total)",
            "fn daysText(d: number) -> string = `${d} days`",
        ),
    ] {
        let src = counted(view, function);
        let warnings = warned(&src);
        assert_eq!(warnings.len(), 1, "{src}");
        assert_eq!(warnings[0].0, COUNT_PLURAL, "{src}");
    }
    let nouns = [
        ("people", "person"),
        ("movies", "movie"),
        ("Movies", "Movie"),
        ("MOVIES", "MOVIE"),
        ("CARDS", "CARD"),
        ("PDFs", "PDF"),
        ("cookies", "cookie"),
        ("calories", "calorie"),
        ("lives", "life"),
        ("sizes", "size"),
        ("prizes", "prize"),
        ("quizzes", "quiz"),
        ("bonuses", "bonus"),
        ("entries", "entry"),
        ("boxes", "box"),
    ];
    let view: String = nouns
        .iter()
        .map(|(many, _)| format!("text `${{total}} {many}`\n"))
        .collect();
    let (result, warnings) = contract::compile_warned(&counted(&view, ""));
    result.unwrap();
    assert_eq!(warnings.len(), nouns.len(), "{warnings:?}");
    for ((many, one), warning) in nouns.into_iter().zip(warnings) {
        assert!(warning.is_warning(), "{warning}");
        assert_eq!(warning.id, COUNT_PLURAL);
        assert!(
            warning
                .message
                .contains(&format!("`${{n}} ${{n == 1 ? \"{one}\" : \"{many}\"}}`")),
            "{warning:?}"
        );
    }
    // A count passed to a component is named where the component writes the noun.
    let passed = counted("Total(n=events.length)", "")
        + "component Total(n: number)\n  view\n    text `${n} events`\n";
    assert_eq!(warned(&passed), [(COUNT_PLURAL.to_string(), 16)]);
    let toast = counted("text name", "").replace(
        "  view\n",
        "  action add\n    let n = total + 1\n    name = `${n} entries saved`\n  view\n",
    );
    assert_eq!(warned(&toast), [(COUNT_PLURAL.to_string(), 13)]);
}

#[test]
fn a_chosen_noun_a_string_a_unit_or_a_total_is_not_named() {
    for (view, function) in [
        // The noun chosen by the number, in the template or around it.
        (
            "text `${total} ${total == 1 ? \"card\" : \"cards\"} left`",
            "",
        ),
        ("text (total == 1 ? \"1 card\" : `${total} cards`)", ""),
        ("text (total != 1 ? `${total} cards` : \"1 card\")", ""),
        ("if total > 1\n  text `${total} cards`", ""),
        // A branch that one never reaches.
        (
            "if total > 1400\n  text `Shorten these ${total} letters`",
            "",
        ),
        ("text (12 <= total ? `${total} cards` : \"A few\")", ""),
        ("if total > 12 && known < 3\n  text `${total} cards`", ""),
        (
            "text (total < -1 ? `${0 - total} days late` : total == -1 ? \"1 day late\" : \"\")",
            "",
        ),
        (
            "text (total == -1 ? \"1 day late\" : `${-total} days late`)",
            "",
        ),
        // The noun counts the product.
        ("text `${known} × ${total} patches`", ""),
        ("text `${known} by ${total} squares`", ""),
        (
            "text cardsText(total)",
            "fn cardsText(n: number) -> string = n == 1 ? \"1 card\" : `${n} cards`",
        ),
        // A string, a unit's abbreviation, a percent, a word that is no
        // plural.
        ("text `${name} votes`", ""),
        ("text `${total} lbs · ${total} ms · ${total} kg`", ""),
        ("text `${total}% done`", ""),
        ("text `${total} plus tax, ${total} was`", ""),
        ("text `${total} GPS points · ${total} GPS`", ""),
        // A label makes the number a name.
        ("text `Up next: Ch. ${known} begins Week ${total}`", ""),
        ("text `Order # ${known} ships, Round ${total} starts`", ""),
        ("text `FRAME ${known + 1} DIGITS`", ""),
    ] {
        let src = counted(view, function);
        assert_eq!(warned(&src), [], "{src}");
    }
    // Counts that a component derives, in conditions that read them again.
    let derived = counted("Long(most=events.find(e => e.going > 2)?.going, known=total)\nfor e in events key=e.going\n  Tray(items=events)", "")
        + "component Long(most: number?, known: number)\n  derive count = most ?? known\n  view\n    if count > 12\n      text `${count} cards`\n"
        + "component Tray(items: Event[])\n  derive many = items.filter(e => e.going > 2)\n  view\n    if many.length > 1 && many.length <= 9\n      text `Open these ${many.length} events`\n";
    let ids = warned(&derived).into_iter().map(|(id, _)| id);
    assert_eq!(ids.filter(|id| id == COUNT_PLURAL).count(), 0, "{derived}");
}
