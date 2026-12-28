# Fonts

Typefaces drawn for Exact. An app that uses one copies its files, because the compiler reads a font only from the app's own `assets/` ([bundled fonts](../docs/site/pages/styles.md#bundled-fonts)).

| Family | For | Weights | Characters |
|---|---|---|---|
| Explain Sans | text | 400 to 700, upright and italic | Western European |
| Extra | menus, titles, buttons and headings | 400 | Western European, arrows and key signs such as ⌘ |
| Exchequer Mono | code | 400, 700 | Latin, line drawing and blocks |

Copy the files you need into `assets/fonts/` and declare them:

```contract
font "Explain Sans":
  400 = "assets/fonts/ExplainSans-Regular.ttf"
  400 italic = "assets/fonts/ExplainSans-Italic.ttf"
  700 = "assets/fonts/ExplainSans-Bold.ttf"

font "Extra" = "assets/fonts/Extra-Regular.ttf"

font "Exchequer Mono" = "assets/fonts/ExchequerMono-Regular.ttf"

component App:
  view:
    column gap=8 padding=16 font-family="Explain Sans, system-ui":
      text "Chapter one" font-family="Extra, system-ui" font-size=24 font-weight=400
      text "Read this first." font-weight=700
      text "Then come back to it." font-style="italic"
      text "let village = 3" font-family="Exchequer Mono, ui-monospace"
```

Extra is a strong companion to Explain Sans, with the same letter heights and line spacing. Its one style is weight 400, so set `font-weight=400` where the default is bolder.

Explain Sans has separate files for weights 400, 500, 600 and 700, each with an italic. It also has two variable fonts, which hold every weight from 400 to 700. Use them for a weight in between, such as 450, or when the app uses several weights. They replace the separate files:

```contract
font "Explain Sans":
  400 700 = "assets/fonts/ExplainSans-Variable.ttf"
  400 700 italic = "assets/fonts/ExplainSans-VariableItalic.ttf"
```

Extra and Exchequer Mono have no italic. Every character of Exchequer Mono has the same width, in both weights.

All three families are under the SIL Open Font License 1.1, which lets an app bundle them. Each folder has the text in `OFL.txt`, and every font file carries the notice.
