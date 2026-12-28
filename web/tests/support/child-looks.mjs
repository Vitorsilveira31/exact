import {expect, test} from 'bun:test';

const source = `component App:
  state chosen = "one"
  action choose(name: string):
    chosen = name
  view:
    column gap=10 testId="group":
      :has(:active):
        background-color="#b9ddff"
      for name in ["one", "two"] key=name:
        view press=choose(name) role="radio" aria-checked=(chosen == name) aria-label=name testId=name tabindex=0 padding=10:
          :active:
            #dot:
              background-color="#ff0000"
          :hover:
            #dot:
              opacity=0.5
            #held:
              opacity=0.6
          :focus-visible:
            #dot:
              outline="2px solid #0000ff"
            #own:
              opacity=0.7
          if chosen == name:
            view#dot testId=(name + " dot") width=10 height=10 background-color="#111111"
          else:
            view:
              view#dot testId=(name + " dot") width=10 height=10 background-color="#eeeeee"
          Box():
            view#held testId=(name + " held") width=10 height=10
          view#own testId=(name + " own") width=10 height=10:
            :hover:
              opacity=0.2
      Card(name="outer"):
        Card(name="inner"):
          text "Inside"
component Box():
  slot
  view:
    view padding=1:
      children
component Card(name: string):
  slot
  view:
    column testId=name padding=20:
      :hover:
        #mark:
          opacity=0.3
      view#mark testId=(name + " mark") height=10
      children
`;

/// A state of an element restyles the child that it names, and no other element of that name.
export function registerChildLooks(publish, visit) {
  for (const dev of [false, true]) test(`a state restyles the child it names (dev=${dev})`, () =>
    visit(publish(`child-looks-${dev}`, source, dev), async (page, url) => {
      await page.goto(url.href);
      await page.emulateMedia({reducedMotion: 'reduce'});
      // A headless browser's pointer can start at the corner, over the first row.
      await page.mouse.move(600, 600);
      const at = name => page.getByTestId(name);
      const style = (name, row) => at(name).evaluate((node, row) => getComputedStyle(node)[row], row);
      const opacity = () => Promise.all(['one dot', 'two dot', 'one held', 'two held', 'outer mark', 'inner mark']
        .map(name => style(name, 'opacity')));
      const colours = async () => [await style('one dot', 'backgroundColor'), await style('two dot', 'backgroundColor')];
      expect(await opacity()).toEqual(['1', '1', '1', '1', '1', '1']);

      await at('two').hover({position: {x: 2, y: 2}});
      expect(await opacity()).toEqual(['1', '0.5', '1', '0.6', '1', '1']);
      const fill = () => style('group', 'backgroundColor');
      const rest = await fill();
      await page.mouse.down();
      expect(await fill()).toBe('rgb(185, 221, 255)');
      expect(await colours()).toEqual(['rgb(17, 17, 17)', 'rgb(255, 0, 0)']);
      await page.mouse.up();
      expect(await fill()).toBe(rest);
      // The press chose the second row, whose other arm shows another dot of the name.
      expect(await colours()).toEqual(['rgb(238, 238, 238)', 'rgb(17, 17, 17)']);
      expect(await opacity()).toEqual(['1', '0.5', '1', '0.6', '1', '1']);

      // A card in a card: each names its own mark, also where the card around it holds the other.
      await at('outer').hover({position: {x: 2, y: 2}});
      expect(await opacity()).toEqual(['1', '1', '1', '1', '0.3', '1']);
      await at('inner').hover({position: {x: 2, y: 2}});
      expect(await opacity()).toEqual(['1', '1', '1', '1', '0.3', '0.3']);

      // The keyboard's focus is on the second row, and the pointer nowhere.
      await page.mouse.move(0, 0);
      await page.keyboard.press('Tab');
      await page.keyboard.press('Shift+Tab');
      const outlines = async () => [await style('one dot', 'outlineStyle'), await style('two dot', 'outlineStyle')];
      expect(await outlines()).toEqual(['none', 'solid']);
      await page.keyboard.press('Shift+Tab');
      expect(await outlines()).toEqual(['solid', 'none']);
      // The child's own state wins over the one of the row.
      expect(await style('one own', 'opacity')).toBe('0.7');
      await at('one own').hover();
      expect(await style('one own', 'opacity')).toBe('0.2');

      const phone = await page.context().browser().newPage({hasTouch: true, isMobile: true});
      try {
        await phone.goto(url.href);
        await phone.getByTestId('two').tap();
        expect(await phone.getByTestId('two').evaluate(node => node.matches(':hover'))).toBe(true);
        expect(await phone.getByTestId('two dot').evaluate(node => getComputedStyle(node).opacity)).toBe('1');
      } finally {
        await phone.context().close();
      }
    }), 30000);
}
