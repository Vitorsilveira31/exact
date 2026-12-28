struct Grid {
    view: vec2f,
    cell: vec2f,
    slot: vec2f,
    margin: f32,
    offset: f32,
    columns: u32,
    rows: u32,
    top: u32,
    line: f32,
    underline: f32,
    strike: f32,
    cursor: u32,
    shape: u32,
    selected: vec2u,
    paper: vec4f,
    cursor_color: vec4f,
    selection_color: vec4f,
}
@group(0) @binding(0) var<uniform> grid: Grid;
@group(0) @binding(1) var alpha: texture_2d<f32>;
@group(0) @binding(2) var color: texture_2d<f32>;

const FAINT = 8u;
const UNDERLINE = 32u;
const REVERSE = 64u;
const STRIKE = 128u;
const RIGHT = 0x80000000u;

struct Cell {
    @builtin(vertex_index) corner: u32,
    @builtin(instance_index) index: u32,
    @location(0) glyph: u32,
    @location(1) ink: vec4f,
    @location(2) ground: vec4f,
    @location(3) flags: u32,
}

struct Place {
    // The cell's top left corner in pixels.
    at: vec2f,
    // Its number from the top left of the screen.
    index: u32,
    cursor: bool,
    ink: vec4f,
    ground: vec4f,
}

fn place(cell: Cell) -> Place {
    let column = cell.index % grid.columns;
    // The rows are a ring that starts at `top`.
    let row = (cell.index / grid.columns + grid.rows - grid.top) % grid.rows;
    var out: Place;
    out.at = vec2f(f32(column), f32(row)) * grid.cell - vec2f(0.0, grid.offset);
    out.index = row * grid.columns + column;
    out.cursor = out.index == grid.cursor
        || ((cell.flags & RIGHT) != 0u && out.index == grid.cursor + 1u);
    out.ink = cell.ink;
    out.ground = cell.ground;
    if (cell.flags & REVERSE) != 0u {
        out.ink = select(cell.ground, grid.paper, cell.ground.a == 0.0);
        out.ground = cell.ink;
    }
    if (cell.flags & FAINT) != 0u {
        out.ink.a *= 0.6;
    }
    if out.cursor && grid.shape == 0u {
        out.ink = select(out.ground, grid.paper, out.ground.a == 0.0);
        out.ground = grid.cursor_color;
    }
    return out;
}

fn clip(pixels: vec2f) -> vec4f {
    let at = pixels / grid.view * 2.0 - 1.0;
    return vec4f(at.x, -at.y, 0.0, 1.0);
}

fn corner(index: u32) -> vec2f {
    return vec2f(f32(index & 1u), f32(index >> 1u));
}

fn premultiplied(color: vec4f) -> vec4f {
    return vec4f(color.rgb * color.a, color.a);
}

fn over(top: vec4f, below: vec4f) -> vec4f {
    return top + below * (1.0 - top.a);
}

struct Ground {
    @builtin(position) position: vec4f,
    @location(0) @interpolate(flat) color: vec4f,
    @location(1) @interpolate(flat) at: vec2f,
    // 1 for a bar and 2 for an underline.
    @location(2) @interpolate(flat) cursor: u32,
}

@vertex
fn ground(cell: Cell) -> Ground {
    let place = place(cell);
    var out: Ground;
    out.position = clip(place.at + corner(cell.corner) * grid.cell);
    out.color = premultiplied(place.ground);
    if place.index >= grid.selected.x && place.index < grid.selected.y {
        out.color = over(premultiplied(grid.selection_color), out.color);
    }
    out.at = place.at;
    // A bar stands at the left edge of a wide character, and an underline is under all of it.
    let whole = grid.shape == 2u || place.index == grid.cursor;
    out.cursor = select(0u, grid.shape, place.cursor && whole);
    return out;
}

@fragment
fn fill(in: Ground) -> @location(0) vec4f {
    let inner = in.position.xy - in.at;
    let bar = in.cursor == 1u && inner.x < grid.line * 2.0;
    let under = in.cursor == 2u && inner.y > grid.cell.y - grid.line * 2.0;
    if bar || under {
        return premultiplied(grid.cursor_color);
    }
    return in.color;
}

struct Glyph {
    @builtin(position) position: vec4f,
    @location(0) @interpolate(flat) ink: vec4f,
    // The slot's top left corner on the screen and in its atlas.
    @location(1) @interpolate(flat) at: vec2f,
    @location(2) @interpolate(flat) source: vec2f,
    // 0 for no glyph, 1 for one in `alpha` and 2 for one in `color`.
    @location(3) @interpolate(flat) atlas: u32,
    @location(4) @interpolate(flat) flags: u32,
}

@vertex
fn glyph(cell: Cell) -> Glyph {
    let place = place(cell);
    var out: Glyph;
    out.ink = premultiplied(place.ink);
    out.at = place.at - vec2f(grid.margin, 0.0);
    out.source = vec2f(f32(cell.glyph & 0xfffu), f32((cell.glyph >> 12u) & 0xfffu)) * grid.slot;
    out.atlas = cell.glyph >> 24u;
    out.flags = cell.flags;
    // A blank cell covers no pixel.
    let drawn = out.atlas != 0u || (cell.flags & (UNDERLINE | STRIKE)) != 0u;
    out.position = clip(out.at + corner(cell.corner) * select(vec2f(), grid.slot, drawn));
    return out;
}

@fragment
fn print(in: Glyph) -> @location(0) vec4f {
    let inner = floor(in.position.xy - in.at);
    let texel = vec2i(in.source + inner);
    var out = vec4f();
    if in.atlas == 1u {
        out = in.ink * textureLoad(alpha, texel, 0).r;
    } else if in.atlas == 2u {
        out = textureLoad(color, texel, 0) * in.ink.a;
    }
    let under = (in.flags & UNDERLINE) != 0u
        && inner.y >= grid.underline && inner.y < grid.underline + grid.line;
    let strike = (in.flags & STRIKE) != 0u
        && inner.y >= grid.strike && inner.y < grid.strike + grid.line;
    let within = inner.x >= grid.margin && inner.x < grid.margin + grid.cell.x;
    if within && (under || strike) {
        out = over(in.ink, out);
    }
    return out;
}
