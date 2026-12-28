//! `format(id, command, value)` on a field: the source, the command, its value and the result.
//! `|` marks the caret, or both ends of a selection. The tests of a host run the same cases.

pub const CASES: &[[&str; 4]] = &[
    ["😀 a |word| here", "bold", "", "😀 a **|word|** here"],
    ["a **|word|** here", "bold", "", "a |word| here"],
    ["😀 a wo|rd here", "bold", "", "😀 a wo**|**rd here"],
    ["a **wo|rd** here", "bold", "", "a wo|rd here"],
    ["a | here", "bold", "", "a **|** here"],
    ["a |word| here", "italic", "", "a *|word|* here"],
    ["a |word| here", "strike", "", "a ~~|word|~~ here"],
    ["a |word| here", "code", "", "a `|word|` here"],
    [
        "😀 the |plan| é",
        "link",
        "https://e.dev/é",
        "😀 the [|plan|](https://e.dev/é) é",
    ],
    [
        "top\n\n|one\ntwo|\n\nend",
        "bullet",
        "",
        "top\n\n- |one\n- two|\n\nend",
    ],
    ["|one\ntwo|", "ordered", "", "1. |one\n2. two|"],
    ["|one\ntwo|", "task", "", "- [ ] |one\n- [ ] two|"],
    ["|one\ntwo|", "quote", "", "> |one\n> two|"],
    ["ti|tle\n\nbody", "heading", "2", "## ti|tle\n\nbody"],
    // Neither changes anything.
    ["a |word|", "heading", "7", "a |word|"],
    ["```\nco|de\n```", "bold", "", "```\nco|de\n```"],
];
