#version 460 core

layout (location = 0) in vec3 pos;
layout (location = 1) in vec3 normal;

layout (location = 0) out vec3 frag_pos;
layout (location = 1) out vec3 frag_normal;

layout (binding = 0) uniform Camera {
    mat4 projection;
    mat4 view;
} camera;

layout (binding = 1) uniform Render {
    uint node_ind;
} render;

layout (std430, binding = 4) buffer NodeTransformBuffer {
    mat4 transform[];
} node_transforms;

void main() {
    mat4 model_mat = node_transforms.transform[render.node_ind];

    vec4 world_pos = model_mat * vec4(pos, 1.0);
    mat3 tangent_mat = mat3(model_mat);
    mat3 normal_mat = transpose(inverse(tangent_mat));

    gl_Position = camera.projection * camera.view * world_pos;
    frag_pos = world_pos.xyz;
    frag_normal = normal_mat * normal;
}
