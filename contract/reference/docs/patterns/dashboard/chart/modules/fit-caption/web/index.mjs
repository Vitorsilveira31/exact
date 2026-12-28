class FitCaption {
  constructor({element, props}) {
    this.box = document.createElement('div');
    this.box.style.cssText = 'display:grid;grid-template-columns:minmax(0,1fr);overflow:hidden;white-space:pre';
    element.append(this.box);
    this.resize = new ResizeObserver(() => this.choose());
    this.setProps(props);
  }

  setProps({choices}) {
    this.resize.disconnect();
    this.resize.observe(this.box);
    // Overlap intrinsic boxes in one row so even the hidden choices reserve height.
    this.labels = choices.map(text => {
      const label = document.createElement('span');
      label.style.cssText = 'grid-area:1/1;width:max-content;visibility:hidden';
      label.textContent = text;
      this.resize.observe(label);
      return label;
    });
    this.box.replaceChildren(...this.labels);
    this.choose();
  }

  choose() {
    const width = this.box.getBoundingClientRect().width;
    const shown = this.labels.find(label => label.getBoundingClientRect().width <= width)
      ?? this.labels.at(-1);
    for (const label of this.labels) {
      label.style.visibility = label === shown ? 'visible' : 'hidden';
    }
  }

  destroy() {
    this.resize.disconnect();
    this.box.remove();
  }
}

export const roster = {'fit-caption': {view: FitCaption}};
