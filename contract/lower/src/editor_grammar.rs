//! Table-generated editor syntax grammars (`P11`/`P15`, `LLP 1209.009` D3, `LLP 1223.000` D1).
//!
//! Derives TextMate (`.tmLanguage.json`) and Tree-sitter (`grammar.js`) syntax definitions
//! directly from [`contract_syntax::grammar_table`], [`crate::vocab::tags`],
//! [`crate::vocab::attrs`], and [`contract_syntax::HOST_COMMANDS`] with zero hand-maintained
//! second tables.

use crate::vocab;
use contract_syntax::grammar_table::{KEYWORDS as SYNTAX_KEYWORDS, KNOWN_UNITS, OPERATORS};
use contract_syntax::HOST_COMMANDS;
use serde_json::{json, Value};
use std::collections::BTreeSet;

/// Authoritative Contract structural and expression keywords (single source from `contract_syntax`).
pub const KEYWORDS: &[&str] = SYNTAX_KEYWORDS;

fn regex_escape(word: &str) -> String {
    let mut out = String::with_capacity(word.len());
    for ch in word.chars() {
        if matches!(
            ch,
            '\\' | '.' | '+' | '*' | '?' | '(' | ')' | '|' | '[' | ']' | '{' | '}' | '^' | '$'
        ) {
            out.push('\\');
        }
        out.push(ch);
    }
    out
}

fn alternation(words: &[&str]) -> String {
    let mut sorted = words.to_vec();
    sorted.sort_unstable();
    sorted.dedup();
    // Longest first so regex engines prefer `border-top-color` over `border`.
    sorted.sort_by(|a, b| b.len().cmp(&a.len()).then_with(|| a.cmp(b)));
    sorted
        .into_iter()
        .map(regex_escape)
        .collect::<Vec<_>>()
        .join("|")
}

/// Matches a whole word: not a part of `font-size`, nor the field in `item.state`.
fn word(words: &[&str]) -> String {
    format!("(?<![\\w.-])({})(?![\\w-])", alternation(words))
}

/// Generates the canonical TextMate grammar (`source.contract`) directly from the live
/// compiler tables (`P11`/`P15`, `LLP 1223.000` D1).
pub fn generate_textmate_grammar() -> Value {
    let tags: Vec<&str> = vocab::tags().into_iter().map(|(n, _)| n).collect();
    let attrs: Vec<&str> = vocab::attrs().into_iter().map(|(n, _)| n).collect();
    let commands: Vec<&str> = HOST_COMMANDS.to_vec();
    let units = alternation(KNOWN_UNITS);
    let compound_ops = alternation(
        &OPERATORS
            .iter()
            .copied()
            .filter(|op| op.len() >= 2 && *op != "/-")
            .collect::<Vec<_>>(),
    );

    json!({
        "$schema": "https://raw.githubusercontent.com/martinring/tmlanguage/master/tmlanguage.json",
        "name": "Contract",
        "scopeName": "source.contract",
        "fileTypes": ["contract"],
        "patterns": [
            { "include": "#comment" },
            { "include": "#slashdash" },
            { "include": "#string" },
            { "include": "#directive" },
            { "include": "#pseudo" },
            { "include": "#color" },
            { "include": "#number" },
            { "include": "#operator" },
            { "include": "#attribute" },
            { "include": "#keyword" },
            { "include": "#command" },
            { "include": "#tag" }
        ],
        "repository": {
            "comment": {
                "name": "comment.line.double-slash.contract",
                "match": "//.*$"
            },
            "slashdash": {
                "name": "comment.line.slashdash.contract",
                "match": "/-"
            },
            "string": {
                "patterns": [
                    {
                        "name": "string.quoted.double.contract",
                        "begin": "\"",
                        "end": "\"",
                        "patterns": [{ "name": "constant.character.escape.contract", "match": "\\\\." }]
                    },
                    {
                        "name": "string.template.contract",
                        "begin": "`",
                        "end": "`",
                        "patterns": [
                            { "name": "constant.character.escape.contract", "match": "\\\\." },
                            {
                                "name": "meta.embedded.expression.contract",
                                "begin": "\\$\\{",
                                "end": "\\}",
                                "patterns": [
                                    { "include": "#string" },
                                    { "include": "#number" },
                                    { "include": "#operator" },
                                    { "include": "#keyword" },
                                    { "name": "variable.other.contract", "match": "[A-Za-z_][\\w-]*" }
                                ]
                            }
                        ]
                    }
                ]
            },
            "directive": {
                "name": "keyword.other.directive.contract",
                "match": "@[a-zA-Z_][a-zA-Z0-9_-]*"
            },
            "pseudo": {
                "name": "entity.other.attribute-name.pseudo.contract",
                "match": "(?:&?:|::)[a-z][a-z-]*"
            },
            "color": {
                "name": "constant.other.color.contract",
                "match": "(?<![\\w-])#(?:[0-9A-Fa-f]{8}|[0-9A-Fa-f]{6}|[0-9A-Fa-f]{3,4})(?![\\w-])"
            },
            "number": {
                "name": "constant.numeric.contract",
                "match": format!("\\b[0-9]+(\\.[0-9]+)?(?:(?:{units})\\b|%|\\b)")
            },
            "operator": {
                "name": "keyword.operator.contract",
                "match": compound_ops
            },
            "keyword": {
                "name": "keyword.control.contract",
                "match": word(KEYWORDS)
            },
            "command": {
                "name": "support.function.command.contract",
                "match": word(&commands)
            },
            // A colon that ends its line opens a block. The one in `label: string` does not.
            "tag": {
                "name": "entity.name.tag.contract",
                "match": format!("(?<=^|\\s)({})(?=\\s|\\(|\\{{|:\\s*(?://.*)?$|$)", alternation(&tags))
            },
            "attribute": {
                "name": "entity.other.attribute-name.contract",
                "match": format!("(?<=[\\s(,])({})(?==(?!=))", alternation(&attrs))
            }
        }
    })
}

/// Generates the Tree-sitter `grammar.js`, which tells words, attributes and
/// literals apart. The words themselves are in [`generate_treesitter_highlights`]:
/// a parser that knows each word is 26 times as long, and Tree-sitter refuses
/// a word that two rules name.
pub fn generate_treesitter_grammar() -> String {
    let mut ops: Vec<&str> = OPERATORS
        .iter()
        .copied()
        .filter(|op| *op != "/-" && !"(){}[]".contains(op))
        .collect();
    ops.sort_unstable();
    format!(
        r#"// Generated by `exact check --grammar-treesitter`. Do not edit.
module.exports = grammar({{
  name: 'contract',
  extras: $ => [/\s/, $.comment],
  rules: {{
    source_file: $ => repeat($._item),
    _item: $ => choice($.group, $.slashdash, $.directive, $.pseudo, $.attribute, $.block, $.label, $.member, $.template_string, $.string, $.number, $.color, $.operator, $.identifier),
    group: $ => choice(seq('(', repeat($._item), ')'), seq('[', repeat($._item), ']'), seq('{{', repeat($._item), '}}')),
    comment: _ => token(seq('//', /.*/)),
    slashdash: _ => '/-',
    directive: _ => /@[A-Za-z_][A-Za-z0-9_-]*/,
    pseudo: _ => /(?:&?:|::)[a-z][a-z-]*/,
    attribute: $ => seq(alias($.identifier, $.attribute_name), token.immediate('=')),
    block: $ => seq($.identifier, token.immediate(':'), '\n'),
    label: $ => seq($.identifier, token.immediate(':')),
    member: _ => /\??\.[A-Za-z_][A-Za-z0-9_-]*/,
    string: _ => /"([^"\\\n]|\\.)*"/,
    template_string: $ => seq('`', repeat(choice($._template_text, $.escape, $.interpolation)), token.immediate('`')),
    _template_text: _ => token.immediate(prec(1, /[^`\\$\n]+|\$/)),
    escape: _ => token.immediate(/\\./),
    interpolation: $ => seq(token.immediate(prec(2, '${{')), repeat($._item), '}}'),
    number: _ => /[0-9]+(\.[0-9]+)?({units}|%)?/,
    color: _ => /#[A-Za-z0-9_-]+/,
    operator: _ => token(choice({ops})),
    identifier: _ => /-{{0,2}}[A-Za-z_][A-Za-z0-9_-]*/,
  }},
}});
"#,
        units = alternation(KNOWN_UNITS),
        ops = quoted(&ops, ", "),
    )
}

fn quoted(words: &[&str], separator: &str) -> String {
    let quoted: Vec<_> = words.iter().map(|word| format!("\"{word}\"")).collect();
    quoted.join(separator)
}

/// Generates the Tree-sitter `highlights.scm` that colours the words of
/// [`generate_treesitter_grammar`] from the compiler tables. Each word has one
/// colour, so the order in which an editor applies the patterns does not matter.
pub fn generate_treesitter_highlights() -> String {
    let mut seen: BTreeSet<&str> = KEYWORDS.iter().copied().collect();
    let keywords = quoted(&seen.iter().copied().collect::<Vec<_>>(), " ");
    let mut rest = |words: Vec<&'static str>| {
        let words: BTreeSet<_> = words.into_iter().filter(|word| seen.insert(word)).collect();
        quoted(&words.into_iter().collect::<Vec<_>>(), " ")
    };
    let commands = rest(HOST_COMMANDS.to_vec());
    let tags = rest(vocab::tags().into_iter().map(|(name, _)| name).collect());
    format!(
        r#"; Generated by `exact check --grammar-treesitter --json`. Do not edit.
[(comment) (slashdash)] @comment
[(string) (template_string)] @string
(escape) @string.escape
(interpolation) @embedded
[(number) (color)] @number
(operator) @operator
[(directive) (pseudo) (attribute_name)] @attribute
(member) @property
["(" ")" "[" "]" "{{" "}}"] @punctuation.bracket
((identifier) @keyword (#any-of? @keyword {keywords}))
((identifier) @function (#any-of? @function {commands}))
(source_file [(identifier) @tag (block (identifier) @tag)] (#any-of? @tag {tags}))
"#
    )
}

/// Parses, type-checks, analyzes, and lowers Contract source for save-time editor
/// diagnostics (`exact check`, `LLP 1209.009` D3).
pub fn check_source(src: &str, asset_root: Option<&std::path::Path>) -> Result<(), Vec<String>> {
    let file = contract_syntax::parse(src).map_err(|e| vec![e.to_string()])?;
    let checked =
        contract_types::check(&file, crate::tags::style).map_err(|e| vec![e.to_string()])?;
    let analysis = contract_analyze::check(&checked).map_err(|e| vec![e.to_string()])?;
    crate::lower_all(
        &checked,
        &analysis,
        asset_root,
        false,
        crate::Profile::Web,
        None,
    )
    .map(|_| ())
    .map_err(|errs| errs.into_iter().map(|e| e.to_string()).collect())
}

#[cfg(test)]
#[path = "editor_grammar_tests.rs"]
mod tests;
