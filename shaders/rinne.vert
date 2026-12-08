#version 440

layout(location = 0) in vec4 vertex;
layout(location = 0) out vec2 pos;

// the same block as rinne.frag (and CellUniforms in Material.h)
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

void main()
{
    pos = vertex.xy;
    gl_Position = qt_Matrix * vertex;
}
