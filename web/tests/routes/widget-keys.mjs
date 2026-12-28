// The keys of the ARIA toolbar and grid patterns, in the published pages of widgets.contract.
import assert from 'node:assert/strict';

export const widgetKeys = ({node, focus, key, canceled, settle, walk}) => {
  const reverse = (p, id) => p.evaluate(`${node(id)}.closest('[role=toolbar],[role=grid]').style.direction='rtl'`);
  const moves = async (p, ...steps) => {
    for (const [name, id, modifiers = 0] of steps) await key(p, name, id, modifiers);
  };
  return {
    async 'each group has one Tab stop and a field its own'(p) {
      await walk(p, 'before', 'bold', 'fruit', 'pen', 'day-4', 'name-alpha', 'field-alpha', 'field-beta', 'field-gamma', 'after');
    },
    async 'a toolbar moves along its line, wraps and keeps its stop'(p) {
      await focus(p, 'bold');
      await moves(p, ['ArrowRight', 'italic'], ['ArrowRight', 'wrap'], ['ArrowRight', 'color'],
        ['ArrowRight', 'help'], ['ArrowRight', 'bold'], ['ArrowLeft', 'help'], ['Home', 'bold'],
        ['End', 'help'], ['ArrowLeft', 'color']);
      assert.equal(await canceled(p, 'ArrowDown', 'color'), false, 'Down belongs to the page');
      assert.equal(await canceled(p, 'End', 'color', 2), false, 'Control and End belongs to the page');
      await moves(p, ['Tab', 'fruit'], ['Tab', 'color', 8]);
      await key(p, 'Enter', 'color');
      await settle(p);
      assert.equal(await p.evaluate(`${node('color')}.textContent`), 'Color 1');
      await reverse(p, 'color');
      await moves(p, ['ArrowLeft', 'help'], ['ArrowRight', 'color']);
    },
    async 'a button that comes later does not take the Tab stop'(p) {
      await focus(p, 'wrap');
      await focus(p, 'before');
      await p.evaluate(`${node('bold')}.before(Object.assign(document.createElement('button'),{textContent:'New'}))`);
      await key(p, 'Tab', 'wrap');
    },
    async 'a vertical toolbar takes Up and Down'(p) {
      await focus(p, 'pen');
      await moves(p, ['ArrowDown', 'brush'], ['ArrowDown', 'pen'], ['ArrowUp', 'brush'], ['Home', 'pen']);
      assert.equal(await canceled(p, 'ArrowRight', 'pen'), false);
    },
    async 'a toolbar button that disappears or is disabled gives its focus to the next'(p) {
      await focus(p, 'italic');
      await key(p, 'Enter', 'wrap');
      assert.equal(await p.evaluate(node('italic')), null);
      await key(p, 'ArrowLeft', 'bold');
      await key(p, 'Enter', 'wrap');
      await walk(p, 'before', 'wrap', 'fruit');
    },
    async 'a grid moves by cell and stops at its edges'(p) {
      await focus(p, 'before');
      await focus(p, 'day-4');
      await moves(p, ['ArrowLeft', 'day-3'], ['ArrowRight', 'day-4'], ['ArrowUp', 'day-1'], ['ArrowUp', 'Tu'],
        ['ArrowRight', 'We'], ['ArrowDown', 'day-2']);
      await key(p, 'ArrowDown', 'day-8');
      for (const name of ['ArrowRight', 'ArrowDown']) assert.equal(await canceled(p, name, 'day-8'), false, name);
      await moves(p, ['Home', 'day-6'], ['End', 'day-8'], ['Home', 'Mo', 2], ['End', 'day-8', 2]);
      assert.equal(await canceled(p, 'End', 'day-8'), true, 'End at the last cell does not scroll the page');
      await focus(p, 'day-3');
      await key(p, 'ArrowUp', 'Mo');
    },
    async 'Up and Down pass a row that ends before the column'(p) {
      await p.evaluate(`${node('day-5')}.remove()`);
      await focus(p, 'day-8');
      await moves(p, ['ArrowUp', 'day-2'], ['ArrowDown', 'day-8']);
      await p.evaluate(`${node('day-8')}.remove()`);
      await focus(p, 'day-2');
      assert.equal(await canceled(p, 'ArrowDown', 'day-2'), false, 'no row below has the column');
    },
    async 'a grid mirrors Left and Right from right to left'(p) {
      await reverse(p, 'day-4');
      await focus(p, 'day-4');
      await moves(p, ['ArrowRight', 'day-3'], ['ArrowLeft', 'day-4'], ['ArrowDown', 'day-7'], ['Home', 'day-6']);
    },
    async 'Tab enters a grid at the selected cell'(p) {
      await focus(p, 'day-7');
      await key(p, 'Tab', 'name-alpha');
      await key(p, 'Tab', 'day-4', 8);
      await focus(p, 'day-7');
      await key(p, 'Enter', 'day-7');
      await settle(p);
      await focus(p, 'before');
      await focus(p, 'name-alpha');
      await key(p, 'Tab', 'day-7', 8);
      await p.evaluate(`document.querySelector('main').ariaSelected='true'`);
      await focus(p, 'before');
      await focus(p, 'name-alpha');
      await key(p, 'Tab', 'day-7', 8);
    },
    async 'arrows reach the controls of a cell and leave a field alone'(p) {
      await focus(p, 'name-alpha');
      await key(p, 'ArrowRight');
      assert.equal(await p.evaluate('document.activeElement.role'), 'gridcell', 'the cell around a field');
      await moves(p, ['ArrowRight', 'open-alpha'], ['ArrowRight', 'delete-alpha'], ['ArrowDown', 'delete-beta'],
        ['ArrowLeft', 'open-beta'], ['Home', 'name-beta']);
      await focus(p, 'field-beta');
      for (const name of ['ArrowLeft', 'ArrowDown', 'Home']) assert.equal(await canceled(p, name, 'field-beta'), false, name);
    },
    async 'an action around a grid hears its keys and leaves it the arrows'(p) {
      await focus(p, 'open-alpha');
      assert.equal(await canceled(p, 'PageDown', 'open-alpha'), false);
      assert.equal(await p.evaluate(`${node('heard')}.textContent`), 'PageDown');
      await key(p, 'ArrowDown', 'open-beta');
      assert.equal(await p.evaluate(`${node('heard')}.textContent`), 'ArrowDown', 'the arrow bubbles as in any page');
    },
    async 'a removed row gives the focus to the same column of the next'(p) {
      await focus(p, 'delete-beta');
      await key(p, 'Enter', 'delete-gamma');
      await key(p, 'Enter', 'delete-alpha');
      await key(p, 'Home', 'name-alpha');
    },
    async 'an arrow and a new text leave the other cells unread'(p) {
      await focus(p, 'day-3');
      await p.evaluate(`(()=>{
        const read=Element.prototype.getClientRects;
        self.reads=0;
        Element.prototype.getClientRects=function(){reads++;return read.call(this)};
      })()`);
      await key(p, 'ArrowRight', 'day-4');
      await p.evaluate(`${node('Mo')}.textContent='Monday'`);
      await settle(p);
      assert.equal(await p.evaluate('reads'), 1, 'only the destination');
      await p.evaluate(`${node('day-4')}.disabled=true`);
      await settle(p);
      await key(p, 'ArrowLeft', 'day-3');
      await p.evaluate(`${node('day-1')}.setAttribute('aria-colindex','1')`);
      await key(p, 'ArrowUp', 'day-1');
    },
    async 'a wide cell stands in each of its columns'(p) {
      await p.evaluate(`(()=>{
        const table=document.createElement('table');
        table.role='grid';
        table.dataset.exactArrows='';
        table.innerHTML='<tr><th data-testid="wide" colspan="2">Wide</th><th data-testid="last">Last</th></tr>'+
          '<tr><td data-testid="a">A</td><td data-testid="b">B</td><td data-testid="c">C</td></tr>';
        document.body.append(table);
      })()`);
      await focus(p, 'b');
      await moves(p, ['ArrowUp', 'wide'], ['ArrowRight', 'last'], ['ArrowDown', 'c']);
    },
  };
};

/** Each arrow moves the focus once in the group that has it, and an action around the group hears it once. */
export const wrappedGroups = ({node, focus, key, canceled, settle}, groups) => async p => {
  const text = id => p.evaluate(`${node(id)}.textContent`);
  await p.evaluate(`document.addEventListener('focusin',()=>self.moved++)`);
  const moves = async (counter, ...steps) => {
    for (const [name, id] of steps) {
      const before = +await text(counter);
      await p.evaluate('self.moved=0');
      await key(p, name, id);
      await settle(p);
      assert.deepEqual([await p.evaluate('moved'), await text(counter)], [1, String(before + 1)], `${name} to ${id}`);
    }
  };
  await focus(p, 'tab-one');
  await moves('heard', ['ArrowRight', 'tab-two'], ['ArrowRight', 'tab-three'], ['ArrowRight', 'tab-one'], ['ArrowLeft', 'tab-three']);
  if (!groups) return;
  await focus(p, 'first');
  await p.evaluate(`self.attempts=0;
    ${node('next')}.addEventListener('focus',()=>{attempts++;${node('first')}.focus()})`);
  assert.equal(await canceled(p, 'ArrowRight', 'first'), false);
  assert.equal(await p.evaluate('attempts'), 1, 'the document must not retry a rejected focus move');
  await focus(p, 'small');
  await moves('heard', ['ArrowRight', 'medium'], ['ArrowDown', 'large'], ['ArrowLeft', 'medium']);
  await focus(p, 'open');
  await moves('heard', ['ArrowDown', 'save'], ['End', 'close'], ['ArrowDown', 'open'], ['ArrowUp', 'close']);
  const toolbar = async () => {
    await focus(p, 'insert');
    for (const [name, id] of [['ArrowRight', 'align'], ['End', 'delete'], ['ArrowRight', 'insert']]) await key(p, name, id);
  };
  await toolbar();
  await p.evaluate(`${node('insert')}.click()`);
  await focus(p, 'cell-a');
  await moves('moves', ['ArrowRight', 'cell-b']);
  assert.deepEqual(await p.evaluate(`['cell-a','cell-b'].map(id=>document.getElementById(id).tabIndex)`), [0, -1],
    'the grid keeps its own Tab stop');
  await p.evaluate(`document.getElementById('sizes').hidePopover()`);
  await settle(p);
  await toolbar();
  assert.equal(await text('moves'), '1', 'the closed grid hears no key of the toolbar');
};

/** Groups whose keys the app writes keep them, on a page where Exact supplies another's. */
export const keyedWidgets = ({node, focus, key, canceled, walk}) => async p => {
  await walk(p, 'own-one', 'own-two', 'own-a', 'own-b', 'three');
  for (const [name, id] of [['ArrowRight', 'own-one'], ['ArrowRight', 'own-a'], ['Home', 'own-b']]) {
    await focus(p, id);
    assert.equal(await canceled(p, name, id), false, `${id} ${name}`);
  }
  assert.equal(await p.evaluate(`${node('heard')}.textContent`), 'ArrowRight');
  await focus(p, 'three');
  await key(p, 'ArrowRight', 'four');
};
