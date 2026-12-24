#version 460 core

layout (location = 0) in vec3 frag_pos;
layout (location = 1) in vec3 frag_normal;
layout (location = 2) in float frag_depth;

layout (location = 0) out vec4 color;

struct DirLight {
    vec3 direction;
    float intensity;
};
layout (binding = 3) buffer LightBuffer {
    DirLight dir_light;
} lights;

const uint NR_CASCADES = 4;
struct Cascade {
    // camera used to capture shadow depth texture
    mat4 projection;
    mat4 view;

    // resolution of shadow depth texture
    uint tex_size;

    // size of shadow depth texture in world space
    float world_size;

    // world space near/far of cascade
    float near;
    float far;
};
layout (binding = 4) uniform ShadowCascades {
    Cascade cascades[NR_CASCADES];
} shadow_cascades;
layout (binding = 5) uniform sampler2DArray shadow_depth;

const int SHADOW_SAMPLES = 16;
const float SHADOW_FILTER_RADIUS_TEXELS = 1.0;

// interleaved gradient noise
float ign(vec2 p) {
    return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715))));
}

// places approximately evenly spaced points on a unit circle
vec2 vogel_disk(int i, float phi) {
    float r = sqrt((float(i) + 0.5) / float(SHADOW_SAMPLES));
    float a = float(i) * 2.39996323 + phi;      // golden angle
    return r * vec2(cos(a), sin(a));
}

// returns a value in range [0, 1] with 0 being completely in shadow and
//   1 being completely not in shadow
float in_shadow(vec3 pos, vec3 N, vec3 L, uint ind) {
    float shadow = 1.0;
    Cascade c = shadow_cascades.cascades[ind];

    // if the normal is facing away from the light, then we are in shadow
    if(dot(N, L) <= 0) {
        shadow = 0.0;
    }
    else {
        // offset sample pos in direction of normal
        const float K = 2.0;    // maximum world texel error
        float texel_world = c.world_size / float(c.tex_size);
        float normal_offset = texel_world * K * (1.0 - clamp(dot(N, L), 0.0, 0.5));   // more offset at grazing angles
        vec3 offset_pos = frag_pos + frag_normal * normal_offset;

        // project frag into light NDC
        vec4 light_clip = c.projection * c.view * vec4(offset_pos, 1.0);
        vec3 light_ndc = light_clip.xyz / light_clip.w;

        // transform NDC into range [0, 1]
        light_ndc = light_ndc * 0.5 + 0.5;
        vec2 light_uv = light_ndc.xy * vec2(1.0, -1.0);     // flip y
        float light_depth = light_ndc.z;

        // if the depth is greater than the shadow map depth, we're in shadow
        bool inside = all(greaterThanEqual(light_ndc, vec3(0.0))) && all(lessThanEqual(light_ndc, vec3(1.0)));
        if(inside) {
            // TODO when sampling with delta UV, we also need to offset the depth at the positions we sample at
            //   for now, we can assume that the surface we're moving on is a plane and take the derivative 
            //   of depth wrt UV to compute the depth offset
            float radius_uv = SHADOW_FILTER_RADIUS_TEXELS / float(c.tex_size);
            float phi = ign(gl_FragCoord.xy) * 6.2831853;
            shadow = SHADOW_SAMPLES;
            for(int i = 0; i < SHADOW_SAMPLES; i++) {
                vec2 uv_off = vogel_disk(i, phi) * radius_uv;
                float shadow_map_depth = texture(shadow_depth, vec3(light_uv + uv_off, float(ind))).x;
                if(light_depth > shadow_map_depth) shadow -= 1.0;
            }
            shadow /= float(SHADOW_SAMPLES);
        }
    }
    return shadow;
}

void main() {
    vec3 base_color = vec3(1.0);
    vec3 accum_color = vec3(0.0);

    vec3 N = normalize(frag_normal);

    // directional light
    {
        vec3 L = normalize(lights.dir_light.direction);
        float shadow = 1.0;
        for(uint i = 0; i < NR_CASCADES; i++) {
            Cascade c = shadow_cascades.cascades[i];
            if(c.near <= frag_depth && frag_depth <= c.far) {
                shadow = in_shadow(frag_pos, N, L, i);
                break;
            }
        }
        
        float direct = clamp(dot(N, L), 0.0, 1.0) * shadow;
        float diffuse = dot(N, L) * 0.5 + 0.5;
        accum_color += base_color * (direct * 0.4 + diffuse * 0.3 + 0.3);
    }

    color = vec4(accum_color, 1.0);
}