// CSS Color 4 named colours, the opaque sRGB set in color/src/named.rs.
// Keep the same check at publication and in browsers, excluding currentColor,
// system colours and inherited keywords.
const named=
  ' aliceblue antiquewhite aqua aquamarine azure beige bisque black blanchedalmond blue '+
  'blueviolet brown burlywood cadetblue chartreuse chocolate coral cornflowerblue cornsilk '+
  'crimson cyan darkblue darkcyan darkgoldenrod darkgray darkgreen darkgrey darkkhaki '+
  'darkmagenta darkolivegreen darkorange darkorchid darkred darksalmon darkseagreen '+
  'darkslateblue darkslategray darkslategrey darkturquoise darkviolet deeppink deepskyblue '+
  'dimgray dimgrey dodgerblue firebrick floralwhite forestgreen fuchsia gainsboro '+
  'ghostwhite gold goldenrod gray green greenyellow grey honeydew hotpink indianred indigo '+
  'ivory khaki lavender lavenderblush lawngreen lemonchiffon lightblue lightcoral lightcyan '+
  'lightgoldenrodyellow lightgray lightgreen lightgrey lightpink lightsalmon lightseagreen '+
  'lightskyblue lightslategray lightslategrey lightsteelblue lightyellow lime limegreen '+
  'linen magenta maroon mediumaquamarine mediumblue mediumorchid mediumpurple '+
  'mediumseagreen mediumslateblue mediumspringgreen mediumturquoise mediumvioletred '+
  'midnightblue mintcream mistyrose moccasin navajowhite navy oldlace olive olivedrab '+
  'orange orangered orchid palegoldenrod palegreen paleturquoise palevioletred papayawhip '+
  'peachpuff peru pink plum powderblue purple rebeccapurple red rosybrown royalblue '+
  'saddlebrown salmon sandybrown seagreen seashell sienna silver skyblue slateblue '+
  'slategray slategrey snow springgreen steelblue tan teal thistle tomato turquoise violet '+
  'wheat white whitesmoke yellow yellowgreen ';

function opaque(value) {
  const s=value.trim();
  return /^#(?:[\da-f]{3}f?|[\da-f]{6}(?:ff)?)$/i.test(s) ||
    (/^[a-z]+$/i.test(s) && named.includes(' '+s.toLowerCase()+' '));
}

// A block that covers the width of the document can paint the area
// below its last child. See web/src/ground.rs. Keep gutters and rounded,
// translucent or transformed roots on the browser's own canvas.
export function ground({name,attrs,style}) {
  if (!/^(div|main|section|article|aside|nav|header|footer|form|li|h[1-6])$/.test(name) ||
      'popover' in attrs) return '';
  const color=style['background-color'];
  if (!color) return '';
  if (!opaque(color)) {
    const pair=/^light-dark\(([^,()]+),([^,()]+)\)$/i.exec(color);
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
