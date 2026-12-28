class StudyChart {
  constructor({element, props}) {
    this.table = document.createElement('table');
    this.table.style.width = '100%';
    this.setProps(props);
    element.append(this.table);
  }

  setProps({heading, xTitle, yTitle, weeks}) {
    const table = this.table;
    table.replaceChildren();
    table.createCaption().textContent = heading;
    const header = table.createTHead().insertRow();
    const body = table.createTBody().insertRow();
    function title(row, text, scope) {
      const th = document.createElement('th');
      th.scope = scope;
      th.textContent = text;
      row.append(th);
    }
    title(header, xTitle, 'col');
    title(body, yTitle, 'row');
    for (const {label, days} of weeks) {
      title(header, label, 'col');
      const value = body.insertCell();
      value.style.textAlign = 'center';
      const cells = document.createElement('div');
      cells.setAttribute('aria-hidden', 'true');
      for (let day = 6; day >= 0; day--) {
        const cell = document.createElement('div');
        cell.style.cssText = 'height:9px;margin:3px;background:Highlight';
        if (day >= days) cell.style.opacity = '0.12';
        cells.append(cell);
      }
      value.append(cells, String(days));
    }
  }

  destroy() {
    this.table.remove();
  }
}

export const roster = {'study-chart': {view: StudyChart}};
