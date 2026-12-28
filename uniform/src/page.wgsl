// Every value a fragment reads is flat or the pixel's own centre. Nothing is interpolated,
// because devices interpolate with different precision (LLP 1172.023.007 D3).
struct Frame {
    viewport: vec4f,
    // A group has two: what is added to each position in it (x and y) with the index here of the
    // rounded box that cuts it, or 0; and its clip (left, top, right, bottom, on the screen).
    // Such a box has four: its edges, the radii of its corners in x and in y, and the index of
    // the next one that cuts the group, or 0.
    places: array<vec4f, 1023>,
}
@group(0) @binding(0) var<uniform> frame: Frame;
// The part of a pixel that each kept glyph covers, or the pixels of one picture, premultiplied.
@group(0) @binding(1) var texels: texture_2d<f32>;
const NO_MASK = 0xffffffffu;
const PICTURE = 0xfffffffeu;
// What was drawn before into a texture as large as the target, at the same pixels.
const DRAWN = 0xfffffffdu;

struct Quad {
    // Edges are left, top, right, bottom; corners start at the top-left, clockwise.
    @location(0) outer: vec4f,
    @location(1) outer_x: vec4f,
    @location(2) outer_y: vec4f,
    @location(3) hole: vec4f,
    @location(4) hole_x: vec4f,
    @location(5) hole_y: vec4f,
    @location(6) colour: vec4f,
    // A glyph's texel for the first pixel, x in the low half and y in the high; or NO_MASK,
    // PICTURE or DRAWN. A gradient has that of its ramp's first entry, the line of its entries
    // in hole_x and their number in hole_y.x. A shadow has that of its first cell, the column and
    // the row that repeat and how often in outer_x, and in outer_y.x the pixels to a cell's side.
    // Of what has a mask, only a shadow has a hole. One inside its box has none, and has in hole_x
    // what the other has in outer_x, and in hole_y the pixels to a cell's side, where its first
    // cell is from the first pixel, and its mask's width with 4096 times the height.
    @location(7) mask: u32,
    @location(8) group: u32,
}

struct Fragment {
    @builtin(position) position: vec4f,
    @location(0) @interpolate(flat) outer: vec4f,
    @location(1) @interpolate(flat) outer_x: vec4f,
    @location(2) @interpolate(flat) outer_y: vec4f,
    @location(3) @interpolate(flat) hole: vec4f,
    @location(4) @interpolate(flat) hole_x: vec4f,
    @location(5) @interpolate(flat) hole_y: vec4f,
    @location(6) @interpolate(flat) clip: vec4f,
    @location(7) @interpolate(flat) colour: vec4f,
    @location(8) @interpolate(flat) mask: u32,
    // A pixel inside this box is all inside the quad and what cuts it, and beside no corner.
    @location(9) @interpolate(flat) inner: vec4f,
    @location(10) @interpolate(flat) round: u32,
}

// `edges` without the rows that rounded corners are in.
fn between_corners(edges: vec4f, ry: vec4f) -> vec4f {
    return edges + vec4f(0.0, max(ry.x, ry.y), 0.0, -max(ry.z, ry.w));
}

@vertex
fn vs_main(@builtin(vertex_index) vertex: u32, quad: Quad) -> Fragment {
    let place = frame.places[quad.group * 2u];
    let offset = place.xyxy;
    let clip = frame.places[quad.group * 2u + 1u];
    let outer = quad.outer + offset;
    // Whole pixels, so that no pixel's centre is near an edge of the triangles.
    let start = floor(max(max(outer.xy, clip.xy), vec2f(0.0)));
    let end = max(ceil(min(min(outer.zw, clip.zw), frame.viewport.xy)), start);
    let pixel = select(start, end, vec2<bool>((vertex & 1u) == 1u, vertex >= 2u));
    var out: Fragment;
    out.position = vec4f(pixel / frame.viewport.xy * vec2f(2.0, -2.0) + vec2f(-1.0, 1.0), 0.0, 1.0);
    out.outer = outer;
    out.outer_x = quad.outer_x;
    out.outer_y = quad.outer_y;
    out.hole = quad.hole + offset;
    out.hole_x = quad.hole_x;
    out.hole_y = quad.hole_y;
    out.clip = clip;
    out.colour = quad.colour;
    out.mask = quad.mask;
    out.round = u32(place.z);
    var inner = between_corners(outer, quad.outer_y);
    inner = vec4f(max(inner.xy, clip.xy), min(inner.zw, clip.zw));
    for (var at = out.round; at != 0u; at = u32(frame.places[at + 3u].x)) {
        let round = between_corners(frame.places[at], frame.places[at + 2u]);
        inner = vec4f(max(inner.xy, round.xy), min(inner.zw, round.zw));
    }
    out.inner = inner;
    // A border has no inside.
    if any(quad.hole.zw > quad.hole.xy) { out.inner = vec4f(0.0, 0.0, -1.0, -1.0); }
    return out;
}

// The part of the pixel around `centre` inside the box: exact, as its sides are axis-aligned.
fn box_coverage(centre: vec2f, box: vec4f) -> f32 {
    let inside = min(centre + 0.5, box.zw) - max(centre - 0.5, box.xy);
    let part = clamp(inside, vec2f(0.0), vec2f(1.0));
    return part.x * part.y;
}

// How far a side stands in, `reach` past the centre of a corner's curve toward its end.
fn inset(reach: f32, across: f32, along: f32) -> f32 {
    if reach <= 0.0 || along <= 0.0 { return 0.0; }
    let part = min(reach / along, 1.0);
    return across * (1.0 - sqrt(1.0 - part * part));
}

// The covered part of the pixel by Gauss's four-point rule over y. Each sample's extent in x
// is exact. It is accurate where a side's inset changes slowly with y: a side nearer upright
// than level.
fn strips(centre: vec2f, box: vec4f, rx: vec4f, ry: vec4f) -> f32 {
    let top = max(centre.y - 0.5, box.y);
    let height = min(centre.y + 0.5, box.w) - top;
    if height <= 0.0 { return 0.0; }
    var at = array<f32, 4>(0.069431844, 0.330009478, 0.669990522, 0.930568156);
    var weight = array<f32, 4>(0.173927423, 0.326072577, 0.326072577, 0.173927423);
    var area = 0.0;
    for (var i = 0u; i < 4u; i++) {
        let y = top + height * at[i];
        let left = box.x + max(inset(box.y + ry.x - y, rx.x, ry.x), inset(y - box.w + ry.w, rx.w, ry.w));
        let right = box.z - max(inset(box.y + ry.y - y, rx.y, ry.y), inset(y - box.w + ry.z, rx.z, ry.z));
        area += weight[i] * clamp(min(centre.x + 0.5, right) - max(centre.x - 0.5, left), 0.0, 1.0);
    }
    return area * height;
}

// The cell of a mask for one at `cell` when some are repeated: the column and the row that are, and
// how often, are in `stretch`.
fn stretched(cell: vec2<u32>, stretch: vec4<u32>) -> vec2<u32> {
    // The cells after those that repeat, and those are the last of them.
    let after = max(cell, stretch.zw) - stretch.zw;
    return min(cell, max(stretch.xy, after));
}

fn coverage(centre: vec2f, box: vec4f, rx: vec4f, ry: vec4f) -> f32 {
    // From each corner's centre of curvature toward the corner, to the pixel's far side.
    let x = vec4f(box.x + rx.x - centre.x, centre.x - box.z + rx.y,
                  centre.x - box.z + rx.z, box.x + rx.w - centre.x) + 0.5;
    let y = vec4f(box.y + ry.x - centre.y, box.y + ry.y - centre.y,
                  centre.y - box.w + ry.z, centre.y - box.w + ry.w) + 0.5;
    let near = (x > vec4f(0.0)) & (y > vec4f(0.0)) & (rx > vec4f(0.0)) & (ry > vec4f(0.0));
    if !any(near) { return box_coverage(centre, box); }
    // The curve's normal, from the gradient of its ellipse: strips cross the side it faces.
    let across = select(vec4f(1.0), rx, near);
    let along = select(vec4f(1.0), ry, near);
    let slope_x = dot(select(vec4f(0.0), x / (across * across), near), vec4f(1.0));
    let slope_y = dot(select(vec4f(0.0), y / (along * along), near), vec4f(1.0));
    if slope_x >= slope_y { return strips(centre, box, rx, ry); }
    return strips(centre.yx, box.yxwz, ry.xwzy, rx.xwzy);
}

@fragment
fn fs_main(in: Fragment) -> @location(0) vec4f {
    let centre = in.position.xy;
    let first = vec2<u32>(centre - floor(in.outer.xy));
    let inside = all(centre - 0.5 >= in.inner.xy) && all(centre + 0.5 <= in.inner.zw);
    // Most pixels of most screens. What follows gives them the same.
    if inside && in.mask == PICTURE { return textureLoad(texels, first, 0); }
    if in.mask == DRAWN {
        // Its clips have cut it already.
        let drawn = vec4<u32>(textureLoad(texels, vec2<u32>(centre), 0) * 255.0 + 0.5);
        let opacity = u32(in.colour.a * 255.0 + 0.5);
        return vec4f((drawn * opacity + 127u) / 255u) / 255.0;
    }
    // Premultiplied, in steps of 1/255.
    var ink = vec4<u32>(vec3<u32>(in.colour.rgb * 255.0 + 0.5), 255u);
    var part: f32;
    if in.mask == PICTURE {
        ink = vec4<u32>(textureLoad(texels, first, 0) * 255.0 + 0.5);
        part = coverage(centre, in.outer, in.outer_x, in.outer_y);
    } else if in.mask != NO_MASK && in.hole.z > in.hole.x {
        let texel = stretched(first / u32(in.outer_y.x), vec4<u32>(in.outer_x))
            + vec2<u32>(in.mask & 0xffffu, in.mask >> 16u);
        let covered = u32(textureLoad(texels, texel, 0).r * 255.0 + 0.5);
        part = f32((covered * u32(in.colour.a * 255.0 + 0.5) + 127u) / 255u) / 255.0;
        part *= max(1.0 - coverage(centre, in.hole, in.hole_x, in.hole_y), 0.0);
    } else if in.mask != NO_MASK && in.hole_y.w > 0.0 {
        let stretch = vec4<u32>(in.hole_x);
        let packed = u32(in.hole_y.w);
        let last = vec2<u32>(packed % 4096u, packed / 4096u) + stretch.zw - 1u;
        let at = max(vec2<i32>(first) - vec2<i32>(in.hole_y.yz), vec2<i32>(0));
        let cell = min(vec2<u32>(at) / u32(in.hole_y.x), last);
        let texel = stretched(cell, stretch) + vec2<u32>(in.mask & 0xffffu, in.mask >> 16u);
        let covered = 255u - u32(textureLoad(texels, texel, 0).r * 255.0 + 0.5);
        part = f32((covered * u32(in.colour.a * 255.0 + 0.5) + 127u) / 255u) / 255.0;
        if !inside { part *= coverage(centre, in.outer, in.outer_x, in.outer_y); }
    } else if in.mask != NO_MASK && in.hole_y.x > 0.0 {
        let line = vec4<i32>(in.hole_x);
        let at = vec2<i32>(first);
        let entry = ((line.x * at.x + line.y * at.y + line.w) >> 16u) + line.z;
        let texel = vec2<u32>(in.mask & 0xffffu, in.mask >> 16u)
            + vec2<u32>(u32(clamp(entry, 0, i32(in.hole_y.x) - 1)), 0u);
        let colour = vec4f(
            textureLoad(texels, texel, 0).r,
            textureLoad(texels, texel + vec2<u32>(0u, 1u), 0).r,
            textureLoad(texels, texel + vec2<u32>(0u, 2u), 0).r,
            textureLoad(texels, texel + vec2<u32>(0u, 3u), 0).r,
        );
        ink = vec4<u32>(colour * 255.0 + 0.5);
        part = 1.0;
        if !inside { part = coverage(centre, in.outer, in.outer_x, in.outer_y); }
    } else if in.mask != NO_MASK {
        let texel = first + vec2<u32>(in.mask & 0xffffu, in.mask >> 16u);
        let covered = u32(textureLoad(texels, texel, 0).r * 255.0 + 0.5);
        part = f32((covered * u32(in.colour.a * 255.0 + 0.5) + 127u) / 255u) / 255.0;
    } else if inside {
        part = in.colour.a;
    } else {
        let hole = coverage(centre, in.hole, in.hole_x, in.hole_y);
        part = in.colour.a * max(coverage(centre, in.outer, in.outer_x, in.outer_y) - hole, 0.0);
    }
    if !inside {
        part *= box_coverage(centre, in.clip);
        for (var at = in.round; at != 0u; at = u32(frame.places[at + 3u].x)) {
            part *= coverage(centre, frame.places[at], frame.places[at + 1u], frame.places[at + 2u]);
        }
    }
    // Whole steps of 1/255, multiplied in integers. A blend of whole steps is a multiple of
    // 1/255 of a step, and 255 is odd, so no device has a tie to round its own way. The bias
    // keeps the common coverages, such as a half, off a tie here.
    let alpha = u32(part * 255.0 + 0.501953125);
    return vec4f((ink * alpha + 127u) / 255u) / 255.0;
}
