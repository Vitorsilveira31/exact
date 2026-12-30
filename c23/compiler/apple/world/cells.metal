// gpu/cells/src/cells.wgsl
#include <metal_stdlib>
using namespace metal;

struct Grid {
    float2 view, cell, slot;
    float margin, offset;
    uint columns, rows, top;
    float line, underline, strike;
    uint cursor, shape;
    uint2 selected;
    float4 paper, cursor_color, selection_color;
};
static_assert(sizeof(Grid) == 128, "Grid uniform size");

struct Cell {
    uint glyph;
    uchar4 ink, ground;
    uint flags;
};
static_assert(sizeof(Cell) == 16, "Grid instance stride");

enum : uint { Faint = 8, Underline = 32, Reverse = 64, Strike = 128, Right = 0x80000000u };

struct Place {
    float2 at;
    uint index;
    bool cursor;
    float4 ink, ground;
};

inline Place place(Cell cell, uint instance, constant Grid &grid) {
    uint columns = max(grid.columns, 1u);
    uint column = instance % columns;
    uint row = (instance / columns + grid.rows - grid.top) % max(grid.rows, 1u);
    Place out;
    out.at = float2(column, row) * grid.cell - float2(0.0f, grid.offset);
    out.index = row * grid.columns + column;
    out.cursor = out.index == grid.cursor || ((cell.flags & Right) && out.index == grid.cursor + 1u);
    out.ink = float4(cell.ink) / 255.0f;
    out.ground = float4(cell.ground) / 255.0f;
    if (cell.flags & Reverse) {
        float4 ink = out.ink;
        out.ink = out.ground.a == 0.0f ? grid.paper : out.ground;
        out.ground = ink;
    }
    if (cell.flags & Faint)
        out.ink.a *= 0.6f;
    if (out.cursor && grid.shape == 0u) {
        out.ink = out.ground.a == 0.0f ? grid.paper : out.ground;
        out.ground = grid.cursor_color;
    }
    return out;
}

inline float4 clip(float2 pixels, constant Grid &grid) {
    float2 at = pixels / grid.view * 2.0f - 1.0f;
    return float4(at.x, -at.y, 0.0f, 1.0f);
}

inline float2 corner(uint index) {
    return float2(index & 1u, index >> 1u);
}

inline float4 premultiplied(float4 color) {
    return float4(color.rgb * color.a, color.a);
}

inline float4 over(float4 top, float4 below) {
    return top + below * (1.0f - top.a);
}

struct Ground {
    float4 position [[position]];
    float4 color [[user(locn0), flat]];
    float2 at [[user(locn1), flat]];
    uint cursor [[user(locn2), flat]];
};

struct Glyph {
    float4 position [[position]];
    float4 ink [[user(locn0), flat]];
    float2 at [[user(locn1), flat]];
    float2 source [[user(locn2), flat]];
    uint atlas [[user(locn3), flat]];
    uint flags [[user(locn4), flat]];
};

#if EXACT_ENTRY == 0
vertex Ground ground(uint index [[vertex_id]], uint instance [[instance_id]],
                     device const Cell *cells [[buffer(29)]], constant uint &length [[buffer(30)]],
                     constant Grid &grid [[buffer(0)]]) {
    if (instance >= length / sizeof(Cell))
        return {};
    Place p = place(cells[instance], instance, grid);
    Ground out;
    out.position = clip(p.at + corner(index) * grid.cell, grid);
    out.color = premultiplied(p.ground);
    if (p.index >= grid.selected.x && p.index < grid.selected.y)
        out.color = over(premultiplied(grid.selection_color), out.color);
    out.at = p.at;
    bool whole = grid.shape == 2u || p.index == grid.cursor;
    out.cursor = p.cursor && whole ? grid.shape : 0u;
    return out;
}
#elif EXACT_ENTRY == 1
fragment float4 fill(Ground in [[stage_in]], constant Grid &grid [[buffer(0)]]) {
    float2 inner = in.position.xy - in.at;
    bool bar = in.cursor == 1u && inner.x < grid.line * 2.0f;
    bool under = in.cursor == 2u && inner.y > grid.cell.y - grid.line * 2.0f;
    return bar || under ? premultiplied(grid.cursor_color) : in.color;
}
#elif EXACT_ENTRY == 2
vertex Glyph glyph(uint index [[vertex_id]], uint instance [[instance_id]],
                   device const Cell *cells [[buffer(29)]], constant uint &length [[buffer(30)]],
                   constant Grid &grid [[buffer(0)]]) {
    if (instance >= length / sizeof(Cell))
        return {};
    Cell cell = cells[instance];
    Place p = place(cell, instance, grid);
    Glyph out;
    out.ink = premultiplied(p.ink);
    out.at = p.at - float2(grid.margin, 0.0f);
    out.source = float2(cell.glyph & 0xfffu, (cell.glyph >> 12u) & 0xfffu) * grid.slot;
    out.atlas = cell.glyph >> 24u;
    out.flags = cell.flags;
    bool drawn = out.atlas != 0u || (cell.flags & (Underline | Strike));
    out.position = clip(out.at + corner(index) * (drawn ? grid.slot : float2(0.0f)), grid);
    return out;
}
#elif EXACT_ENTRY == 3
inline float4 load(texture2d<float, access::read> image, uint2 texel) {
    return image.read(min(texel, uint2(image.get_width(), image.get_height()) - 1u));
}

fragment float4 print(Glyph in [[stage_in]], constant Grid &grid [[buffer(0)]],
                      texture2d<float, access::read> alpha [[texture(0)]],
                      texture2d<float, access::read> color [[texture(1)]]) {
    float2 inner = floor(in.position.xy - in.at);
    uint2 texel = uint2(int2(in.source + inner));
    float4 out = float4(0.0f);
    if (in.atlas == 1u)
        out = in.ink * load(alpha, texel).r;
    else if (in.atlas == 2u)
        out = load(color, texel) * in.ink.a;
    bool under = (in.flags & Underline) && inner.y >= grid.underline && inner.y < grid.underline + grid.line;
    bool strike = (in.flags & Strike) && inner.y >= grid.strike && inner.y < grid.strike + grid.line;
    bool within = inner.x >= grid.margin && inner.x < grid.margin + grid.cell.x;
    if (within && (under || strike))
        out = over(in.ink, out);
    return out;
}
#else
#error Unexpected grid entry
#endif
