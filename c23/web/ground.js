// A block that covers the width of the document can paint the area
// below its last child. See web/src/ground.rs. Keep gutters and rounded,
// translucent or transformed roots on the browser's own canvas.
export function ground({name,attrs,style}) {
  if (!/^(div|main|section|article|aside|nav|header|footer|form|li|h[1-6])$/.test(name) ||
      'popover' in attrs) return '';
  const color=style['background-color'];
  if (!color) return '';
  const opaque=s=>/^#(?:[\da-f]{3}f?|[\da-f]{6}(?:ff)?)$/i.test(s.trim());
  if (!opaque(color)) {
    const pair=/^light-dark\((#[\da-f]+),\s*(#[\da-f]+)\)$/i.exec(color);
    if (!pair || !opaque(pair[1]) || !opaque(pair[2])) return '';
  }
  for (const [key,value] of Object.entries(style)) {
    if (/^(width|max-width|inline-size|max-inline-size)$/.test(key) && value!=='100%') return '';
    if (key==='position' && !['relative','static'].includes(value)) return '';
    if (key==='display' && !['block','flex','grid'].includes(value)) return '';
    if (key==='visibility' && value!=='visible') return '';
    if (key==='background-clip' && value!=='border-box') return '';
    if (key==='resize' && !['none','vertical','block'].includes(value)) return '';
    if (/^(inset|margin|border.*radius|left|right|top|bottom)/.test(key) &&
        !String(value).split(' ').every(v=>/^0(px)?$/.test(v))) return '';
    if (/^(opacity|clip-path|mask|transform|translate|scale|rotate|filter|animation|aspect-ratio|transition)/.test(key))
      return '';
  }
  return color;
}
