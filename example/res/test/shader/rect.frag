#version 460 core

layout (location = 0) in vec2 frag_pos;
layout (location = 1) in vec2 frag_uv;
layout (location = 2) in vec4 frag_color;

layout (location = 0) out vec4 color;

void main() {
    // color = rect.color;
    // color = vec4(frag_uv, 0.0, 1.0);
    // color = vec4(1.0);
    color = frag_color;
}
