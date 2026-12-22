# Recipe: a voice note's waveform and a bubble's tail

Draw a waveform from stored levels with a single SVG path. This example uses sample levels and needs no microphone input.

**Targets** iOS

```contract
type Note = {
  id: string,
  wave: string,
  duration: string,
}

component Voice
  resource notes = loadNotes() as shape Note[] else empty()
  view
    list virtualized=true listStyle="none" flex=1 min-height=0
      for n in notes key=n.id
        row align-items="flex-end" padding="3px 12px"
          row align-items="center" gap=8 padding="8px 12px" border-radius="18px 18px 4px 18px"
            background-color="light-dark(#e0e0e0, #333333)" testId=`note-${n.id}`
            image "symbol:play" aria-label="Play" font="-exact-headline"
            svg viewBox="0 0 160 28" width=160 height=28 aria-hidden="true" testId=`wave-${n.id}`
              path d=n.wave fill="currentColor"
            text n.duration font="-exact-caption1" color="-exact-secondary-label"
          svg viewBox="0 0 8 13" width=8 height=13 color="light-dark(#e0e0e0, #333333)" aria-hidden="true" testId=`tail-${n.id}`
            path d="M0 0 C0 6 2 11 8 13 H0 Z" fill="currentColor"
```

```ts
import type { Note } from './app.contract.d.ts';

/** One bar per level (0 to 1), 2 wide every 4, centred on 28: a single path. */
const wave = (levels: number[]) => levels.map((v, i) => {
  const h = 4 + 24 * v, y = (28 - h) / 2;
  return `M${i * 4} ${y}h2v${h}h-2z`;
}).join('');
export function loadNotes(): Note[] {
  const levels = Array.from({ length: 40 }, (_, i) => Math.abs(Math.sin(i / 3)));
  return [{ id: '1', wave: wave(levels), duration: '0:23' }];
}
```

```contract-test
test "a note shows its waveform, its duration and its tail"
  clock data
  expect tree has "wave-1"
  expect tree has "tail-1"
  expect text "note-1" == "0:23"
```

- One `path` per waveform is one node to lay out and paint, where 40 boxes are 40; the
  row's height stays its own, so a virtualized list measures it before it draws.
- Shape the path once, in app.ts, when the note loads; the view does no arithmetic.
- The tail is a second `svg` beside the bubble, whose corner on that side is nearly square
  (`4px`), so the two meet without overlapping. For an incoming message, put the
  `svg` before the bubble with the small corner at bottom left,
  and `transform="translate(8, 0) scale(-1, 1)"` on the `path`, which keeps it in the viewBox.
- Use `currentColor` for the path. Give the tail the same light and dark colors as the bubble.
