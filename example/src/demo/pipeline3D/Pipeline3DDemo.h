#pragma once
#include <engine/ui/widget/Window.h>
#include <engine/ui/widget/Viewport.h>
#include <engine/editor/inspector/Inspector.h>
#include <engine/asset/Model.h>

#include <util/Camera.h>
#include <util/RenderPass.h>
#include <util/RenderSurface.h>

#include "utils.h"
using namespace engine;

class Pipeline3DDemo : public ui::UINode {
    struct DirLight {
        // direction to the light
        glm::vec3 direction;

        // how bright is the light
        float intensity;
    };

    struct PointLight {
        // position of the light
        glm::vec3 pos;

        // how bright is the light
        float intensity;
    };

    struct LightBuffer {
        DirLight dir_light;
    };

public:
    Pipeline3DDemo(
        ui::UIContext& context,
        graphics::GraphicsDevice& device
    ) : ui::UINode(context),
        device(device),
        viewport(emplace_child<ui::Viewport>(context)),
        // model(asset::Model::load("res/demo/pipeline3D/xilonen.fbx"))
        model(asset::Model::load("res/demo/pipeline3D/shadow_test.fbx"))
    {
        auto create_program = [&](
            const std::string& name,
            graphics::PrimitiveTopology topology = graphics::PrimitiveTopology::TriangleList
        ) -> std::unique_ptr<graphics::RenderingProgram> {
            auto vertex_source = engine::asset::Asset::load("res/demo/pipeline3D/" + name + ".vert");
            auto fragment_source = engine::asset::Asset::load("res/demo/pipeline3D/" + name + ".frag");
            auto vertex_shader = device.create_shader(
                std::string_view((char*) vertex_source.data(), vertex_source.size()),
                graphics::ShaderStage::Vertex
            );
            auto fragment_shader = device.create_shader(
                std::string_view((char*) fragment_source.data(), fragment_source.size()),
                graphics::ShaderStage::Fragment
            );
            return device.create_rendering_program(
                *vertex_shader, *fragment_shader,
                topology
            );
        };

        default_sampler = device.create_sampler();
        default_texture = device.create_texture({
            .dim = graphics::TextureDimension::D2,
            .format = graphics::TextureFormat::RGBA32F,
            .width = 1,
            .height = 1,
        });
        default_texture->upload_data((float[4]) {1.0f, 1.0f, 1.0f, 1.0f});

        // model
        {
            const auto& mesh_data = model.get_mesh_data();
            model_position_buffer = device.create_buffer({
                .size = mesh_data.positions.size() * sizeof(glm::vec3),
                .usage = graphics::BufferUsage::Vertex,
                .frequency = graphics::BufferFrequency::Static,
            }, mesh_data.positions.data());
            model_normal_buffer = device.create_buffer({
                .size = mesh_data.normals.size() * sizeof(glm::vec3),
                .usage = graphics::BufferUsage::Vertex,
                .frequency = graphics::BufferFrequency::Static,
            }, mesh_data.normals.data());
            model_index_buffer = device.create_buffer({
                .size = mesh_data.indices.size() * sizeof(uint32_t),
                .usage = graphics::BufferUsage::Index,
                .frequency = graphics::BufferFrequency::Static,
            }, mesh_data.indices.data());

            const auto& nodes = model.get_nodes();
            std::vector<glm::mat4> node_transforms(nodes.size());
            for(int i = 0; i < nodes.size(); i++) {
                node_transforms[i] = nodes[i].transform;
                if(i != 0) {
                    const auto& node = model.get_node(i);
                    assert(node.parent >= 0);
                    node_transforms[i] = node_transforms[node.parent] * node_transforms[i];
                }
            }
            model_node_transform_buffer = device.create_buffer({
                .size = node_transforms.size() * sizeof(glm::mat4),
                .usage = graphics::BufferUsage::Storage,
                .frequency = graphics::BufferFrequency::Static,
            }, node_transforms.data());

            auto add_texture = [&](const asset::Image& image) {
                if(model_textures.contains(image.get_asset_id())) {
                    return;
                }
                auto texture = device.create_texture({
                    .dim = graphics::TextureDimension::D2,
                    .format = graphics::TextureFormat::RGBA32F,
                    .width = image.get_width(),
                    .height = image.get_height(),
                });
                texture->upload_image(image);
                model_textures.emplace(
                    image.get_asset_id(),
                    std::move(texture)
                );
            };
            for(const auto& material : model.get_materials()) {
                if(material.albedo_img.has_value()) add_texture(*material.albedo_img);
            }
        }

        // lights
        {
            lights.dir_light.direction = glm::normalize(glm::vec3(0.5, 1.0, 0.2));
            lights.dir_light.intensity = 10.0;

            light_buffer = device.create_buffer({
                .size = sizeof(LightBuffer),
                .usage = graphics::BufferUsage::Storage,
                .frequency = graphics::BufferFrequency::Dynamic,
            });
        }

        // camera
        {
            camera.set_near(CAMERA_NEAR);
            camera.set_far(CAMERA_FAR);
        }

        // shadow pipeline
        {
            shadow_cascade_texture = device.create_texture({
                .dim = graphics::TextureDimension::D2,
                .format = graphics::TextureFormat::Depth32F,
                .width = SHADOW_CASCADE_RESOLUTION,
                .height = SHADOW_CASCADE_RESOLUTION,
                .array_size = SHADOW_NR_CASCADES,
            });

            shadow_program = create_program("shadow");
            shadow_invocation = shadow_program->create_invocation();
            shadow_invocation->bind_vertex_attribute(
                "pos",
                *model_position_buffer,
                0, sizeof(glm::vec3),
                graphics::VertexInputRate::Vertex,
                graphics::VertexFormat::Float32x3
            );
            shadow_invocation->bind_vertex_attribute(
                "normal",
                *model_normal_buffer,
                0, sizeof(glm::vec3),
                graphics::VertexInputRate::Vertex,
                graphics::VertexFormat::Float32x3
            );
            shadow_invocation->bind_index_buffer(
                *model_index_buffer,
                graphics::IndexFormat::UInt32
            );

            shadow_invocation->bind_storage_buffer(
                "node_transforms",
                *model_node_transform_buffer
            );
            shadow_invocation->set_cull_mode(graphics::CullMode::Front);
        }

        // geometry pipeline
        {
            glm::vec2 dim = get_dim();
            geometry_albedo = device.create_texture({
                .dim = graphics::TextureDimension::D2,
                .format = graphics::TextureFormat::RGBA32F,
                .width = static_cast<uint32_t>(dim.x),
                .height = static_cast<uint32_t>(dim.y),
            });
            geometry_depth = device.create_texture({
                .dim = graphics::TextureDimension::D2,
                .format = graphics::TextureFormat::Depth32F,
                .width = static_cast<uint32_t>(dim.x),
                .height = static_cast<uint32_t>(dim.y),
            });

            geometry_program = create_program("geometry");
            geometry_invocation = geometry_program->create_invocation();
            geometry_invocation->bind_render_target("color", geometry_albedo->surface());
            geometry_invocation->bind_depth_target(geometry_depth->surface());
            geometry_invocation->bind_vertex_attribute(
                "pos",
                *model_position_buffer,
                0, sizeof(glm::vec3),
                graphics::VertexInputRate::Vertex,
                graphics::VertexFormat::Float32x3
            );
            geometry_invocation->bind_vertex_attribute(
                "normal",
                *model_normal_buffer,
                0, sizeof(glm::vec3),
                graphics::VertexInputRate::Vertex,
                graphics::VertexFormat::Float32x3
            );
            geometry_invocation->bind_index_buffer(
                *model_index_buffer,
                graphics::IndexFormat::UInt32
            );

            geometry_invocation->bind_storage_buffer(
                "node_transforms",
                *model_node_transform_buffer
            );
            geometry_invocation->bind_storage_buffer(
                "lights",
                *light_buffer
            );

            geometry_invocation->bind_sampled_texture(
                "shadow_depth",
                *shadow_cascade_texture,
                *default_sampler
            );
        }

        // debug pipeline
        {
            debug_line_buffer = device.create_buffer({
                .size = sizeof(DebugLine) * DEBUG_MAX_LINES,
                .usage = graphics::BufferUsage::Vertex,
                .frequency = graphics::BufferFrequency::Dynamic,
            });

            debug_program = create_program("debug", graphics::PrimitiveTopology::LineList);
            debug_invocation = debug_program->create_invocation();
            debug_invocation->bind_render_target("color", geometry_albedo->surface());
            debug_invocation->bind_depth_target(geometry_depth->surface());
            debug_invocation->bind_vertex_attribute(
                "pos",
                *debug_line_buffer,
                0, sizeof(glm::vec4) * 2,
                graphics::VertexInputRate::Vertex,
                graphics::VertexFormat::Float32x3
            );
            debug_invocation->bind_vertex_attribute(
                "color",
                *debug_line_buffer,
                sizeof(glm::vec4), sizeof(glm::vec4) * 2,
                graphics::VertexInputRate::Vertex,
                graphics::VertexFormat::Float32x3
            );
        }

        // viewport
        viewport.set_texture(*geometry_albedo);
        viewport.set_anchor(glm::vec2(0), glm::vec2(1));

        // inspector
        {
            auto& inspector_window = get_context().get_root().emplace_child<ui::Window>(
                get_context(),
                "Inspector",
                glm::vec2(820, 10),
                glm::vec2(300, 600)
            );
            auto& inspector = inspector_window.emplace_child<editor::Inspector>(get_context());
            inspector.set_anchor(glm::vec2(0), glm::vec2(1));
            inspector.slider("speed", lifetime, camera.get_movement_speed(), 0.0f, 100.0f);
            inspector.drag("dir_light.direction", lifetime, lights.dir_light.direction);
            inspector.drag("dir_light.intensity", lifetime, lights.dir_light.intensity);
            inspector.toggle("debug.freeze_camera", lifetime, debug_freeze_camera);
            inspector.slider<int>("debug.cascade", lifetime, debug_cascade, -1, SHADOW_NR_CASCADES);
        }
    }

private:
    void on_resize() override {
        // geometry
        {
            glm::vec2 dim = get_dim();
            geometry_albedo = device.create_texture({
                .dim = graphics::TextureDimension::D2,
                .format = graphics::TextureFormat::RGBA32F,
                .width = static_cast<uint32_t>(dim.x),
                .height = static_cast<uint32_t>(dim.y),
            });
            geometry_depth = device.create_texture({
                .dim = graphics::TextureDimension::D2,
                .format = graphics::TextureFormat::Depth32F,
                .width = static_cast<uint32_t>(dim.x),
                .height = static_cast<uint32_t>(dim.y),
            });

            geometry_invocation->bind_render_target("color", geometry_albedo->surface());
            geometry_invocation->bind_depth_target(geometry_depth->surface());
        }

        // shadow
        // TODO

        // debug
        debug_invocation->bind_render_target("color", geometry_albedo->surface());
        debug_invocation->bind_depth_target(geometry_depth->surface());

        // viewport
        viewport.set_texture(*geometry_albedo);
    }

    bool focusable() const override { return true; }

    void on_cursor_position(const CursorPositionEvent& ev) override {
        camera.on_cursor_position(ev);
    }

    bool on_mouse_button(const MouseButtonEvent& ev) override {
        return camera.on_mouse_button(ev);
    }

    bool on_key(const KeyEvent& ev) override {
        return camera.on_key(ev);
    }

    void on_focus_lost_impl() override {
        camera.on_focus_lost();
    }

    void update_impl(float dt) override {
        camera.update(dt);
    }

    void render_content(ui::UIRenderer& renderer) override {
        debug_lines.clear();
        const glm::vec3 debug_color(1.0f, 1.0f, 0.0f);
        auto add_debug_line = [&](glm::vec3 p0, glm::vec3 p1, glm::vec3 color) {
            if(debug_lines.size() == DEBUG_MAX_LINES) {
                engine::util::throw_error("exceeded maximum amount of debug lines");
            }
            debug_lines.push_back(DebugLine{
                .p0 = glm::vec4(p0, 0.0),
                .color0 = glm::vec4(color, 0.0),
                .p1 = glm::vec4(p1, 0.0),
                .color1 = glm::vec4(color, 0.0)
            });
        };
        auto add_debug_sphere = [&](Sphere sphere) {
            if(sphere.radius <= 0.0f) return;
            constexpr int stacks = 8;
            constexpr int slices = 16;
            constexpr float pi = 3.14159265f;
            auto point = [&](int stack, int slice) {
                float phi = pi * (float(stack) / float(stacks));
                float theta = 2.0f * pi * (float(slice) / float(slices));
                float sin_phi = std::sin(phi);
                return sphere.center + sphere.radius * glm::vec3(
                    sin_phi * std::cos(theta),
                    std::cos(phi),
                    sin_phi * std::sin(theta)
                );
            };
            for(int stack = 1; stack < stacks; stack++) {
                for(int slice = 0; slice < slices; slice++) {
                    add_debug_line(point(stack, slice), point(stack, slice + 1), debug_color);
                }
            }
            for(int slice = 0; slice < slices; slice++) {
                for(int stack = 0; stack < stacks; stack++) {
                    add_debug_line(point(stack, slice), point(stack + 1, slice), debug_color);
                }
            }
        };
        if(!debug_freeze_camera) {
            debug_camera = camera;
        }

        // update light buffer
        light_buffer->upload_data(&lights, sizeof(LightBuffer));

        // update camera
        glm::vec2 dim = get_dim();
        if(dim.x > 0.0f && dim.y > 0.0f) {
            camera.set_dim(dim);
        }

        // TODO group meshes by material and render all meshes with the same material in one draw
        auto render_mesh = [&](
            graphics::RenderingProgramInvocation& invocation,
            const asset::Model::Mesh& mesh,
            uint32_t node_ind
        ) {
            const auto& material = model.get_material(mesh.material_index);

            // // for rendering xilonen
            // const std::string& material_name = material.name;
            // if(material_name.starts_with("mmd_tools_rigid") || material_name.starts_with("mmd_edge")) {
            //     return;
            // }

            auto& albedo = material.albedo_img.has_value() ? model_textures[material.albedo_img->get_asset_id()] : default_texture;
            // invocation.bind_sampled_texture("albedo", *albedo, *default_sampler);
            invocation.set_uniform<uint32_t>("render.node_ind", node_ind);
            invocation.draw(
                mesh.nr_tris, 1,
                mesh.first_tri, 0
            );
        };
        std::function<void(graphics::RenderingProgramInvocation&, uint32_t)> render_node = [&](
            graphics::RenderingProgramInvocation& invocation,
            uint32_t node_ind
        ) {
            const auto& node = model.get_node(node_ind);
            for(uint32_t mesh : node.meshes) {
                render_mesh(invocation, model.get_mesh(mesh), node_ind);
            }
            for(const uint32_t child : node.children) {
                render_node(invocation, child);
            }
        };

        // shadow
        {
            // cascades
            auto ndc_depth = [&](
                glm::mat4 proj,
                float d
            ) {
                glm::vec4 c = proj * glm::vec4(0.0f, 0.0f, -d, 1.0f);
                return c.z / c.w;
            };
            auto get_frustum_corners = [&](
                glm::mat4 proj,
                glm::mat4 view,
                float near,
                float far
            ) -> std::array<glm::vec3, 8> {
                glm::mat4 inv_view_projection = glm::inverse(proj * view);
                std::array<glm::vec3, 8> frustum_corners;
                float znear = ndc_depth(proj, near);
                float zfar = ndc_depth(proj, far);
                for(int z = 0; z < 2; z++) {
                    for(int y = 0; y < 2; y++) {
                        for(int x = 0; x < 2; x++) {
                            glm::vec4 clip(
                                x * 2.0f - 1.0f,
                                y * 2.0f - 1.0f,
                                z == 0 ? znear : zfar,
                                1.0f
                            );
                            glm::vec4 world = inv_view_projection * clip;
                            frustum_corners[x + y * 2 + z * 4] = glm::vec3(world) / world.w;
                        }
                    }
                }
                return frustum_corners;
            };
            auto frustum_corner = [](auto& corners, int x, int y, int z) {
                return corners[x + y * 2 + z * 4];
            };
            auto add_debug_frustum = [&](
                glm::mat4 proj,
                glm::mat4 view,
                float near,
                float far
            ) {
                auto corners = get_frustum_corners(proj, view, near, far);
                for(int z = 0; z < 2; z++) {
                    add_debug_line(frustum_corner(corners, 0, 0, z), frustum_corner(corners, 1, 0, z), debug_color);
                    add_debug_line(frustum_corner(corners, 1, 0, z), frustum_corner(corners, 1, 1, z), debug_color);
                    add_debug_line(frustum_corner(corners, 1, 1, z), frustum_corner(corners, 0, 1, z), debug_color);
                    add_debug_line(frustum_corner(corners, 0, 1, z), frustum_corner(corners, 0, 0, z), debug_color);
                }
                for(int y = 0; y < 2; y++) {
                    for(int x = 0; x < 2; x++) {
                        add_debug_line(frustum_corner(corners, x, y, 0), frustum_corner(corners, x, y, 1), debug_color);
                    }
                }
            };

            glm::vec3 light_dir = glm::normalize(lights.dir_light.direction);
            for(int i = 0; i < SHADOW_NR_CASCADES; i++) {
                float near = SHADOW_CASCADES[i];
                float far = SHADOW_CASCADES[i + 1];
                
                // frustum enclosing sphere
                auto corners = get_frustum_corners(debug_camera.get_projection(), debug_camera.get_view(), near, far);
                Sphere enclosing_sphere = minimal_enclosing_sphere(corners);
                enclosing_sphere.radius = glm::round(enclosing_sphere.radius * 128.0f) / 128.0f;    // quantize to reduce shimmering

                // rotate sphere center into light space
                glm::vec3 up = (std::abs(light_dir.y) > 0.99f) ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
                glm::mat4 rot_mat = glm::lookAt(glm::vec3(0.0f), -light_dir, up);

                // snap the center to nearest texel in light space to reduce shimmering
                float texel_world = enclosing_sphere.radius * 2.0f / SHADOW_CASCADE_RESOLUTION;
                glm::vec3 center = glm::vec3(rot_mat * glm::vec4(enclosing_sphere.center, 1.0f));
                center.x = std::round(center.x / texel_world) * texel_world;
                center.y = std::round(center.y / texel_world) * texel_world;

                // orthographic projection from light dir around enclosing sphere
                // want to tightly bound every side except for znear
                // want to be able to capture objects that are outside of the bounding sphere that can still cast shadows inside
                float ortho_znear = -enclosing_sphere.radius * 10;
                float ortho_zfar = enclosing_sphere.radius;
                glm::mat4 ortho_proj = glm::ortho(
                    -enclosing_sphere.radius, enclosing_sphere.radius,
                    -enclosing_sphere.radius, enclosing_sphere.radius,
                    ortho_znear, ortho_zfar
                );

                // transform view so that sphere center is at the origin and light dir is +Z axis
                glm::mat4 ortho_view = glm::translate(glm::mat4(1.0f), -center) * rot_mat;

                // render cascade depth
                shadow_invocation->bind_depth_target(shadow_cascade_texture->surface(0, i));
                shadow_invocation->clear(graphics::ClearFlags::Depth);
                shadow_invocation->set_uniform<glm::mat4>("camera.projection", ortho_proj);
                shadow_invocation->set_uniform<glm::mat4>("camera.view", ortho_view);
                render_node(*shadow_invocation, 0);

                // set geometry shader uniforms for this cascade
                std::string cascade_pfx = "shadow_cascades.cascades[" + std::to_string(i) + "]";
                geometry_invocation->set_uniform<glm::mat4>(
                    cascade_pfx + ".projection",
                    ortho_proj
                );
                geometry_invocation->set_uniform<glm::mat4>(
                    cascade_pfx + ".view",
                    ortho_view
                );
                geometry_invocation->set_uniform<uint32_t>(
                    cascade_pfx + ".tex_size",
                    SHADOW_CASCADE_RESOLUTION
                );
                geometry_invocation->set_uniform<float>(
                    cascade_pfx + ".world_size",
                    enclosing_sphere.radius * 2.0f
                );
                geometry_invocation->set_uniform<float>(
                    cascade_pfx + ".near",
                    near
                );
                geometry_invocation->set_uniform<float>(
                    cascade_pfx + ".far",
                    far
                );

                if(debug_cascade < 0 || debug_cascade == i) {
                    add_debug_frustum(debug_camera.get_projection(), debug_camera.get_view(), near, far);
                    add_debug_sphere(enclosing_sphere);
                    add_debug_frustum(ortho_proj, ortho_view, ortho_znear, ortho_zfar);
                }
            }
        }

        // geometry
        geometry_invocation->clear(graphics::ClearFlags::Color | graphics::ClearFlags::Depth);
        geometry_invocation->set_uniform<glm::mat4>("camera.projection", camera.get_projection());
        geometry_invocation->set_uniform<glm::mat4>("camera.view", camera.get_view());
        render_node(*geometry_invocation, 0);

        // debug
        debug_line_buffer->upload_data(
            debug_lines.data(),
            debug_lines.size() * sizeof(DebugLine)
        );
        debug_invocation->set_uniform<glm::mat4>("camera.projection", camera.get_projection());
        debug_invocation->set_uniform<glm::mat4>("camera.view", camera.get_view());
        debug_invocation->draw(debug_lines.size());
    }

    graphics::GraphicsDevice& device;
    ui::Viewport& viewport;

    std::unique_ptr<graphics::Sampler> default_sampler;
    std::unique_ptr<graphics::Texture> default_texture;

    // model
    asset::Model model;
    std::unique_ptr<graphics::Buffer> model_position_buffer;
    std::unique_ptr<graphics::Buffer> model_normal_buffer;
    std::unique_ptr<graphics::Buffer> model_index_buffer;
    std::unique_ptr<graphics::Buffer> model_node_transform_buffer;
    std::map<asset::AssetID, std::unique_ptr<graphics::Texture>> model_textures;

    // lights
    std::unique_ptr<graphics::Buffer> light_buffer;
    LightBuffer lights;

    // camera
    static constexpr float CAMERA_NEAR = 0.1f;
    static constexpr float CAMERA_FAR = 100.0f;
    FreeCamera camera;

    // shadow pipeline
    std::unique_ptr<graphics::RenderingProgram> shadow_program;
    std::unique_ptr<graphics::RenderingProgramInvocation> shadow_invocation;
    static constexpr uint32_t SHADOW_NR_CASCADES = 4;
    static constexpr float SHADOW_CASCADES[SHADOW_NR_CASCADES + 1] = {
        CAMERA_NEAR, 3.0f, 10.0f, 30.0f, CAMERA_FAR
    };
    static constexpr uint32_t SHADOW_CASCADE_RESOLUTION = 4096;
    std::unique_ptr<graphics::Texture> shadow_cascade_texture;

    // geometry pipeline
    std::unique_ptr<graphics::RenderingProgram> geometry_program;
    std::unique_ptr<graphics::RenderingProgramInvocation> geometry_invocation;
    std::unique_ptr<graphics::Texture> geometry_albedo;
    std::unique_ptr<graphics::Texture> geometry_depth;

    // debug pipeline
    std::unique_ptr<graphics::RenderingProgram> debug_program;
    std::unique_ptr<graphics::RenderingProgramInvocation> debug_invocation;

    static constexpr uint32_t DEBUG_MAX_LINES = 2048;
    struct DebugLine {
        glm::vec4 p0;
        glm::vec4 color0;
        glm::vec4 p1;
        glm::vec4 color1;
    };
    std::unique_ptr<graphics::Buffer> debug_line_buffer;
    std::vector<DebugLine> debug_lines;
    bool debug_freeze_camera = false;
    FreeCamera debug_camera;

    // negative number indicates to render debug for all cascades
    int debug_cascade = -1;

    editor::Inspector::Lifetime lifetime;
};