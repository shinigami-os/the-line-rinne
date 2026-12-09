#version 440

// One texel per cell, its display byte: 0 empty, 1 .. trail dead for that many generations, 128 born, 129 alive.
// A cell that just died has the trail colour, and each generation after it fades by 1 / trail towards the background.
// Each cell is a square with a gap on its top and left sides, so a cell cut by a screen's edge stays the same size on
// both screens. The gaps are the grid's colour (the background's when the grid is off).
// The mask, one byte per cell, says which cells show (the idle corruption shows blocks of the world): 0 nothing (fully
// transparent), 1 the cell, 2 .. 9 the cell some cells away (a tear). A 1 x 1 mask of 1 shows every cell.

layout(location = 0) in vec2 pos;   // item-local, logical px
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float trail;
    vec2 cell;
    vec2 gap;
    vec2 offset;
    vec2 cells;
    vec4 background;
    vec4 grid;
    vec4 alive;
    vec4 born;
    vec4 fading;
};

layout(binding = 1) uniform sampler2D states;
layout(binding = 2) uniform sampler2D mask;

const vec2 tears[8] = vec2[](vec2(3.0, 0.0), vec2(-5.0, 0.0), vec2(8.0, 1.0), vec2(-12.0, 0.0),
                             vec2(0.0, 2.0), vec2(17.0, 0.0), vec2(-2.0, -1.0), vec2(6.0, 0.0));

void main()
{
    vec2 c = (pos - offset) / cell;
    vec2 texel = clamp(floor(c), vec2(0.0), cells - 1.0);
    vec2 inside = (c - floor(c)) * cell;
    float m = texture(mask, (texel + 0.5) / cells).r * 255.0;
    if (m < 0.5) {
        fragColor = vec4(0.0);
        return;
    }
    if (m > 1.5)
        texel = clamp(texel + tears[int(clamp(m - 1.5, 0.0, 7.0))], vec2(0.0), cells - 1.0);
    float v = texture(states, (texel + 0.5) / cells).r * 255.0;
    vec4 color = grid;
    if (any(lessThan(c, vec2(0.0))) || any(greaterThanEqual(c, cells))) {
        color = background;   // past the cells (a pattern smaller than its item): nothing
    } else if (inside.x >= gap.x && inside.y >= gap.y) {
        color = background;
        if (v > 128.5)
            color = alive;
        else if (v > 127.5)
            color = born;
        else if (v > 0.5)
            color = mix(background, fading, clamp((trail + 1.0 - v) / max(trail, 1.0), 0.0, 1.0));
    }
    fragColor = color * qt_Opacity;
}
