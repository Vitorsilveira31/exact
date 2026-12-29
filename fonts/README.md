# Fonts

Typefaces drawn for Exact. An app that uses one copies its files, because the compiler reads a font only from the app's own `assets/` ([bundled fonts](../docs/site/pages/styles.md#bundled-fonts)).

| Family | For | Weights | Characters |
|---|---|---|---|
| Explain Sans | text | 400 to 700, upright and italic | Western, Central and Baltic European, Turkish, Greek, Cyrillic |
| Exeter | news articles and other long reading, in a serif | 400 to 700, upright and italic | Western, Central and Baltic European, Turkish |
| Extra | menus, titles, buttons and headings | 400 | Western, Central and Baltic European, Turkish, Greek, Cyrillic, arrows and key signs such as ⌘ |
| Exchequer Mono | code | 400, 700 | Latin, line drawing and blocks |

Copy the files you need into `assets/fonts/` and declare them:

```contract
font "Explain Sans":
  400 = "assets/fonts/ExplainSans-Regular.ttf"
  400 italic = "assets/fonts/ExplainSans-Italic.ttf"
  700 = "assets/fonts/ExplainSans-Bold.ttf"

font "Exeter":
  400 = "assets/fonts/Exeter-Regular.ttf"
  400 italic = "assets/fonts/Exeter-Italic.ttf"
  700 = "assets/fonts/Exeter-Bold.ttf"

font "Extra" = "assets/fonts/Extra-Regular.ttf"

font "Exchequer Mono" = "assets/fonts/ExchequerMono-Regular.ttf"

component App:
  view:
    column gap=8 padding=16 font-family="Explain Sans, system-ui":
      text "Chapter one" font-family="Extra, system-ui" font-size=24 font-weight=400
      text "Read this first." font-weight=700
      text "Then come back to it." font-style="italic"
      text "The council met for nearly six hours." font-family="Exeter, ui-serif" font-size=18
      text "let village = 3" font-family="Exchequer Mono, ui-monospace"
```

Extra is a strong companion to Explain Sans, with the same letter heights and line spacing. Its one style is weight 400, so set `font-weight=400` where the default is bolder.

Explain Sans and Exeter each have separate files for weights 400, 500, 600 and 700, each with an italic. Each family also has two variable fonts, which hold every weight from 400 to 700. Use them for a weight in between, such as 450, or when the app uses several weights. They replace the separate files:

```contract
font "Explain Sans":
  400 700 = "assets/fonts/ExplainSans-Variable.ttf"
  400 700 italic = "assets/fonts/ExplainSans-VariableItalic.ttf"

font "Exeter":
  400 700 = "assets/fonts/Exeter-Variable.ttf"
  400 700 italic = "assets/fonts/Exeter-VariableItalic.ttf"
```

Extra and Exchequer Mono have no italic. Every character of Exchequer Mono has the same width, in both weights.

## Changing a letter

The drawings of Exchequer Mono and Exeter are in each family's `source/`. The numbers in its folders, such as `regular/` and `bold/`, are the outlines, so changing a letter means changing its numbers and building again. For Exeter:

```sh
pip install -r fonts/exeter/source/requirements.txt
python3 fonts/exeter/source/build.py
```

The build replaces the font files beside `source/`. Unchanged drawings give the same bytes with the versions in `requirements.txt`.

Exeter blends its other weights from Regular and Bold, and from Italic and Bold Italic. The two of a pair must therefore make the same drawing calls with the same points. This tests a pair, then compares the variable font with the fixed weights:

```sh
cd fonts/exeter/source
python3 blend.py regular bold --check
python3 variable.py regular bold /tmp/exeter.ttf --check
```

The build slants the italics once, at the end, so draw them upright.

All four families are under the SIL Open Font License 1.1, which lets an app bundle them. Each folder has the text in `OFL.txt`, and every font file carries the notice.
