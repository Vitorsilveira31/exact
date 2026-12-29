const root = document.currentScript.parentElement;
const modifiers = {Shift:'shiftKey', Control:'ctrlKey', Alt:'altKey', Meta:'metaKey'};
let pointer = false, pointerFocus = null;
document.addEventListener('pointerdown', event => {
  pointer = true;
  if (document.activeElement?.contains(event.target)) pointerFocus = document.activeElement;
}, true);
document.addEventListener('keydown', () => { pointer = false; }, true);
document.addEventListener('focusin', event => { pointerFocus = pointer ? event.target : null; }, true);

function matches(chord, event) {
  const plus = chord === '+' || chord.endsWith('++');
  const parts = (plus ? chord.slice(0, -1).replace(/\+$/, '') : chord).split('+').filter(Boolean);
  const key = plus ? '+' : parts.pop();
  for (const [name, field] of Object.entries(modifiers)) if (parts.includes(name) !== event[field]) return false;
  if (!key || parts.some(name => !Object.hasOwn(modifiers, name))) return false;
  return (key === 'Space' ? ' ' : key === 'Plus' ? '+' : key.toLowerCase()) === event.key.toLowerCase();
}
function claim(event) {
  if (event.key == null || event.defaultPrevented || event.isComposing || event.keyCode === 229 || event.getModifierState('AltGraph')) return;
  const target = event.target;
  if (!(target instanceof Element) || !root.contains(target) && target !== document.body && target !== document.documentElement) return;
  // A field keeps the keys that type or edit. Another chord with Control or Command is the app's.
  const field = (target.isContentEditable || target.closest('input,textarea,select')) &&
    (!(event.ctrlKey || event.metaKey) || /^([acvxyz]|arrow.*|home|end|page.*|backspace|delete|insert)$/i.test(event.key));
  const match = chord => matches(chord, event);
  if (field && !policy.in_editors.some(match)) return;
  const plain = !(event.ctrlKey || event.altKey || event.metaKey || event.shiftKey);
  if (plain && event.key === 'Escape' && 'popover' in root &&
      [...document.querySelectorAll(':popover-open')].some(panel => panel.popover !== 'manual')) return;
  const native = target.closest('button,summary,a[href],[role=button]')/*press-keys{*/ ??
    (target.matches('[data-exact-press]') ? target : null)/*}else{*//*}press-keys*/;
  if (plain && native && native !== pointerFocus &&
      (event.key === 'Enter' || event.key === ' ' && native.localName !== 'a'/*press-keys{*/ &&
        native.getAttribute('data-exact-press') !== 'link'/*}else{*//*}press-keys*/)) return;
  const modal = target.closest('dialog:modal') ?? document.activeElement?.closest('dialog:modal');
  /*modal-keys{*/if (event._keyModal && event._keyModal !== modal) return;
  /*}else{*//*}modal-keys*/if (!modal && document.querySelector('dialog:modal')) return;
  let hidden;
  function activate(button, chord) {
    event.preventDefault();
    if (!event.repeat || policy.repeat.includes(chord)) button.click();
  }
  for (const button of (modal ?? root).querySelectorAll('button[aria-keyshortcuts]/*links{*/,a[href][aria-keyshortcuts]/*}else{*//*}links*/')) {
    const chord = button.getAttribute('aria-keyshortcuts').split(/\s+/).find(match);
    if (!chord || field && !policy.in_editors.includes(chord) || !root.contains(button) ||
        button.matches(':disabled,[aria-disabled=true]') || button.closest('[inert]')) continue;
    if (button.getClientRects().length && getComputedStyle(button).visibility === 'visible') {
      return activate(button, chord);
    }
    if (!hidden && policy.when_hidden?.includes(button.id) &&
        !button.closest('dialog:not([open]),[popover]:not(:popover-open)')) hidden = [button, chord];
  }
  if (hidden) activate(...hidden);
}
root._claimShortcut = claim;
document.addEventListener('keydown', claim);
/*pads{*/
/*pad-names*/
let padsDown = new Map(), padFrame = 0;
const pressed = pad => pads.filter((_, i) => pad.buttons[i]?.pressed);
function readPads() {
  const down = new Map();
  // As with a key, a frame that has the focus keeps the press.
  const focus = document.activeElement, heard = document.hasFocus() && focus?.localName !== 'iframe';
  // A person with a controller need not focus the dialog on top.
  const target = focus && focus !== document.body ? focus : [...document.querySelectorAll('dialog:modal')].at(-1) ?? document.body;
  for (const pad of navigator.getGamepads()) if (pad?.connected && pad.mapping === 'standard') {
    down.set(pad.index, pressed(pad));
    const previous = padsDown.get(pad.index);
    if (heard && previous) for (const key of down.get(pad.index)) if (!previous.includes(key)) claim({
      key, target, preventDefault() {}, getModifierState:() => false,
      shiftKey:false, ctrlKey:false, altKey:false, metaKey:false,
    });
  }
  padsDown = down;
  padFrame = down.size && requestAnimationFrame(readPads);
}
// A controller can arrive with buttons held. Only a later down edge is a press.
function startPad(pad) {
  if (!pad?.connected || pad.mapping !== 'standard') return;
  padsDown.set(pad.index, pressed(pad));
  padFrame ||= requestAnimationFrame(readPads);
}
addEventListener('gamepadconnected', event => startPad(event.gamepad));
addEventListener('gamepaddisconnected', event => padsDown.delete(event.gamepad?.index));
// A controller can connect before this script runs. A page can also be denied the API.
try { navigator.getGamepads().forEach(startPad); } catch {}
/*}else{*//*}pads*/
