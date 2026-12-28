const graphemes = new Intl.Segmenter(undefined, { granularity: 'grapheme' });

/** The spans of a run in order. An error names the run and the span, not the text. */
function ordered({ id, base, spans }) {
  const edges = new Set([base.length]);
  for (const { index } of graphemes.segment(base)) edges.add(index);
  let last = 0;
  return [...spans].sort((a, b) => a.start - b.start).map(span => {
    const { start, end } = span;
    if (start < last || end <= start || !edges.has(start) || !edges.has(end)) {
      throw Error(`Span "${span.id}" of run "${id}" covers ${start} to ${end}. Give each span whole characters of the base, in UTF-16 offsets, without overlap`);
    }
    last = end;
    return span;
  });
}

class ReadingText {
  constructor({ element, props, events }) {
    this.document = element.ownerDocument;
    this.events = events;
    this.root = this.document.createElement('p');
    this.root.style.cssText = 'margin:0;-webkit-user-select:text;user-select:text';
    this.setProps(props);
    element.append(this.root);
  }

  setProps({ runs, revealed, highlighted, highlightColor, scale = 0.5 }) {
    if (!(scale > 0 && scale <= 1)) throw Error('Give scale a number above 0 and up to 1');
    const color = highlightColor ?? 'color-mix(in srgb, var(--exact-accent, AccentColor) 25%, transparent)';
    const fill = `linear-gradient(${color} 0 0)`;
    // `inherit` passes the first check alone, and `red, blue` the second.
    if (!CSS.supports('color', color) || !CSS.supports('background', fill)) throw Error('Give highlightColor a CSS color');
    // Replacing the text would drop the selection, so a reveal or a highlight only changes how it looks.
    const text = JSON.stringify(runs);
    if (this.text !== text) {
      const readings = [], bases = [];
      this.root.replaceChildren(...runs.map(run => this.run(run, readings, bases)));
      this.readings = readings;
      this.bases = bases;
      this.text = text;
    }
    for (const [id, rt] of this.readings) {
      rt.style.fontSize = scale + 'em';
      // A hidden box keeps its place in the line and leaves the accessibility tree.
      rt.style.visibility = revealed.includes(id) ? 'visible' : 'hidden';
    }
    for (const [id, base] of this.bases) {
      // An inline box is taller than its characters and reaches into the reading.
      base.style.background = highlighted?.includes(id) ? fill + ' center / 100% 1em no-repeat' : '';
    }
  }

  run(run, readings, bases) {
    const { id, base, reading } = run;
    const text = this.document.createElement('span');
    bases.push([id, text]);
    let at = 0;
    for (const span of ordered(run)) {
      const part = this.part(span.id, base.slice(span.start, span.end));
      bases.push([span.id, part]);
      text.append(base.slice(at, span.start), part);
      at = span.end;
    }
    text.append(base.slice(at));
    if (!reading) return text;
    const node = this.document.createElement('ruby');
    const rt = this.document.createElement('rt');
    rt.textContent = reading;
    // A selection and its copy hold the base text alone.
    rt.style.cssText = '-webkit-user-select:none;user-select:none';
    node.append(text, rt);
    readings.push([id, rt]);
    return node;
  }

  /** A `button` element would cut the selection, so this is text with the role of one. */
  part(id, text) {
    const part = this.document.createElement('span');
    part.textContent = text;
    part.setAttribute('role', 'button');
    part.tabIndex = 0;
    part.style.cursor = 'pointer';
    const selected = () => {
      const selection = this.document.getSelection();
      if (selection.isCollapsed || !selection.containsNode(part, true)) return [];
      return [selection.anchorNode, selection.anchorOffset, selection.focusNode, selection.focusOffset];
    };
    let before = [];
    part.onmousedown = () => {
      before = selected();
      // Chrome starts no selection when the press moves the focus here from the text that holds the caret.
      part.removeAttribute('tabindex');
      setTimeout(() => { part.tabIndex = 0; });
    };
    part.onclick = () => {
      // The click that ends a drag or a double click has selected text. A click in an older selection has not.
      const now = selected();
      if (now.every((end, i) => end === before[i])) this.events.emit('activated', id);
      before = now;
    };
    part.onkeydown = event => {
      if (event.key !== 'Enter' && event.key !== ' ') return;
      event.preventDefault();
      if (!event.repeat) this.events.emit('activated', id);
    };
    return part;
  }

  destroy() {
    this.root.remove();
  }
}

export const roster = { 'reading-text': { view: ReadingText } };
