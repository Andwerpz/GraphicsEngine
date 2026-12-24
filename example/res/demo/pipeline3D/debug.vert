#version 460 core

layout (location = 0) in vec3 pos;
layout (location = 1) in vec3 color;

layout (location = 0) out vec3 frag_pos;
layout (location = 1) out vec3 frag_color;

layout (binding = 0) uniform Camera {
    mat4 projection;
    mat4 view;
} camera;

void main() {
    vec4 world_pos = vec4(pos, 1.0);
    gl_Position = camera.projection * camera.view * world_pos;
    frag_pos = world_pos.xyz;
    frag_color = color;
}
