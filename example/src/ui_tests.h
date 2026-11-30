#pragma once

#include <engine/ui/UIRenderer.h>
#include <engine/ui/UIContext.h>
#include <engine/ui/node/Container.h>
#include <engine/ui/node/Label.h>
#include <engine/ui/node/Button.h>
#include <engine/ui/node/Rect.h>
#include <engine/ui/widget/TextButton.h>
#include <engine/ui/widget/Viewport.h>
#include <engine/ui/widget/Window.h>
#include <engine/ui/widget/TextField.h>
#include <engine/ui/widget/ScrollContainer.h>
#include <engine/ui/widget/NumberField.h>
#include <engine/ui/widget/Slider.h>
#include <engine/editor/inspector/Inspector.h>
#include <engine/editor/inspector/Widget.h>
#include <glad/glad.h>
#include <cmath>
#include <random>

#include <engine/asset/Font.h>

#include "utils.h"

inline void test_ui_renderer() {
    engine::graphics::opengl::GLGraphicsDevice device;
    auto window = device.create_window(800, 600, "test window");
    uint32_t window_width = window->get_width();
    uint32_t window_height = window->get_height();
    auto window_render_target = device.create_window_render_target(*window);

    engine::ui::UIRenderer ui_renderer(
        device,
        *window_render_target
    );

    auto font = engine::asset::Font::load("res/fonts/Consolas-Regular.ttf", 48.0f);
    font.get_atlas().export_as_png(fs::current_path() / "atlas.png");

    engine::app::Application application;
    auto& task_loop = application.get_task_loop();
    task_loop.add_periodic_task(
        "render_ui",
        [&]() -> void {
            using namespace engine::graphics;
            window_render_target->clear(ClearFlags::Color);

            auto draw_bordered_rect = [&ui_renderer](
                float xoff, float yoff,
                float width, float height
            ) -> void {
                ui_renderer.draw_rect(
                    {{xoff, yoff}, {width, height}}, {0.1, 0.1, 0.1, 1.0}
                );

                float xmin = xoff, ymin = yoff;
                float xmax = xoff + width - 1, ymax = yoff + height - 1;
                ui_renderer.draw_line(
                    {xmin, ymin}, {xmax, ymin},
                    1, {0.3, 0.3, 0.3, 1.0}
                );
                ui_renderer.draw_line(
                    {xmin, ymin}, {xmin, ymax},
                    1, {0.3, 0.3, 0.3, 1.0}
                );
                ui_renderer.draw_line(
                    {xmin, ymax}, {xmax, ymax},
                    1, {0.3, 0.3, 0.3, 1.0}
                );
                ui_renderer.draw_line(
                    {xmax, ymin}, {xmax, ymax},
                    1, {0.3, 0.3, 0.3, 1.0}
                );

                ui_renderer.draw_line(
                    {xmin, ymax + 2}, {xmax, ymax + 2},
                    1, {1, 1, 1, 1}
                );

                ui_renderer.draw_line(
                    {xmin, ymin}, {xmax, ymax},
                    5, {1, 1, 1, 1}
                );
            };

            ui_renderer.draw_rect({{50, 50}, {50, 50}}, {1, 0, 0, 1});
            ui_renderer.draw_rect({{150, 50}, {50, 50}}, {0, 1, 0, 1});
            ui_renderer.draw_rect({{250, 50}, {50, 50}}, {0, 0, 1, 1});

            for(int i = 1; i <= 10; i++) {
                ui_renderer.draw_line(
                    {50 + i * 30, 200}, {100 + i * 30, 300}, 
                    i, {1, 1, 1, 1}
                );
            }

            draw_bordered_rect(305, 50, 50, 50);
            draw_bordered_rect(500, 50, 100, 200);

            const int N = 20;
            for(int i = 0; i < N; i++) {
                float sx = 200, sy = 400;
                float ex = sx + sin(3.14159265 * 2.0 / N * i) * 100;
                float ey = sy + cos(3.14159265 * 2.0 / N * i) * 100;
                ui_renderer.draw_line({sx, sy}, {ex, ey}, 1, {1, 1, 1, 1});
            }

            ui_renderer.draw_text("holy moly, is this working?", {50, 550}, font, glm::vec4(1));
            
            ui_renderer.render();

            device.present(*window);
            dynamic_cast<engine::graphics::opengl::GLGraphicsDevice&>(device).gl_get_error();
        },
        std::chrono::milliseconds(1000 / 60)
    );

    application.run();
}

inline void test_load_font() {
    auto font = engine::asset::Font::load("res/fonts/china.ttf", 24.0f);
    auto& atlas = font.get_atlas();
    atlas.export_as_png(fs::current_path() / "atlas.png");
}

inline void test_ui_context() {
    engine::graphics::opengl::GLGraphicsDevice gl_device;
    engine::graphics::GraphicsDevice& device = gl_device;
    auto window = device.create_window(800, 600, "test window");
    uint32_t window_width = window->get_width();
    uint32_t window_height = window->get_height();
    auto window_render_target = device.create_window_render_target(*window);

    engine::ui::UIContext ui_context(device, *window_render_target);
    engine::ui::Container& root_node = ui_context.get_root();

    engine::app::Application application;
    auto& input_handler = application.get_input_handler();
    input_handler.add_window(*window);
    ui_context.bind_input_handler(input_handler, *window);
    auto& task_loop = application.get_task_loop();

    task_loop.add_periodic_task(
        "render_ui",
        [&]() -> void {
            using namespace engine::graphics;
            window_render_target->clear(ClearFlags::Color);

            ui_context.update();
            ui_context.render();

            device.present(*window);
            dynamic_cast<engine::graphics::opengl::GLGraphicsDevice&>(device).gl_get_error();
        },
        std::chrono::milliseconds(1000 / 120)
    );

    // sanat dubey
    
        auto texture_image = engine::asset::Image::load("res/textures/sanat.png");
        auto texture = device.create_texture(
            engine::graphics::TextureDimension::D2,
            engine::graphics::TextureFormat::RGBA32F,
            texture_image.get_width(),
            texture_image.get_height(),
            1,  // depth
            1   // mip levels
        );
        texture->upload_image(texture_image);

        // auto font = engine::asset::Font::load("engine://res/fonts/consolas.ttf", 12);
        // auto texture = device.create_texture(
        //     engine::graphics::TextureDimension::D2,
        //     engine::graphics::TextureFormat::RGBA32F,
        //     font.get_atlas().get_width(),
        //     font.get_atlas().get_height(),
        //     1,  // depth
        //     1   // mip levels
        // );
        // texture->upload_image(font.get_atlas());

        glm::vec2 texture_dim = {texture->get_width(), texture->get_height()};
        auto& ui_window = root_node.emplace_child<engine::ui::Window>(
            ui_context,
            "texture",
            glm::vec2 {5, 170}, texture_dim
        );
        auto& viewport = ui_window.emplace_child<engine::ui::Viewport>(
            ui_context,
            *texture
        );
        viewport.set_anchor(glm::vec2(0, 0), glm::vec2(1, 1));
    

    // astolfo cube
    {
        // auto cube_program = create_rendering_program(
        //     device,
        //     fs::current_path() / "res/shaders/testing/texture.vert", 
        //     fs::current_path() / "res/shaders/testing/texture.frag",
        //     engine::graphics::PrimitiveTopology::TriangleList
        // );
        // auto skybox_program = create_rendering_program(
        //     device, 
        //     fs::current_path() / "res/shaders/testing/skybox.vert", 
        //     fs::current_path() / "res/shaders/testing/skybox.frag",
        //     engine::graphics::PrimitiveTopology::TriangleList
        // );

        // auto cube_vertex_buffer = device.create_buffer(
        //     sizeof(cube_vertices),
        //     engine::graphics::BufferUsage::Vertex,
        //     engine::graphics::BufferFrequency::Static,
        //     cube_vertices
        // );
        // auto cube_normal_buffer = device.create_buffer(
        //     sizeof(cube_normals),
        //     engine::graphics::BufferUsage::Vertex,
        //     engine::graphics::BufferFrequency::Static,
        //     cube_normals
        // );
        // auto cube_uv_buffer = device.create_buffer(
        //     sizeof(cube_uvs),
        //     engine::graphics::BufferUsage::Vertex,
        //     engine::graphics::BufferFrequency::Static,
        //     cube_uvs
        // );

        // auto sampler = device.create_sampler();

        // auto texture_image = engine::asset::Image::load(fs::current_path() / "res/textures/astolfo.png");
        // auto texture = device.create_texture(
        //     engine::graphics::TextureDimension::D2,
        //     engine::graphics::TextureFormat::RGBA32F,
        //     texture_image.get_width(),
        //     texture_image.get_height(),
        //     1,  // depth
        //     1   // mip levels
        // );
        // texture->upload(texture_image);

        // auto** skybox_image = (engine::asset::Image**) malloc(sizeof(engine::asset::Image*) * 6);
        // const char* skybox_strs[] = {
        //     "right.jpg",   // +X
        //     "left.jpg",    // -X
        //     "top.jpg",     // +Y
        //     "bottom.jpg",  // -Y
        //     "front.jpg",   // +Z
        //     "back.jpg",    // -Z
        // };
        // for(int i = 0; i < 6; i++) {
        //     auto image = engine::asset::Image::load(fs::current_path() / "res/textures/lake" / skybox_strs[i]);
        //     skybox_image[i] = new engine::asset::Image(std::move(image));
        // }
        // auto skybox = device.create_texture(
        //     engine::graphics::TextureDimension::Cube,
        //     engine::graphics::TextureFormat::RGBA32F,
        //     skybox_image[0]->get_width(),
        //     skybox_image[0]->get_height(),
        //     1,
        //     1
        // );
        // for(int i = 0; i < 6; i++) {
        //     skybox->upload(*skybox_image[i], 0, i);
        // }

        // auto skybox_invocation = skybox_program->create_invocation(); 
        // {
        //     skybox_invocation->bind_render_target(viewport.get_render_target());

        //     skybox_invocation->bind_vertex_attribute(
        //         "pos",
        //         *cube_vertex_buffer,
        //         0,      // offset
        //         12,     // stride
        //         engine::graphics::VertexInputRate::Vertex,
        //         engine::graphics::VertexFormat::Float32x3
        //     );
        //     skybox_invocation->bind_vertex_attribute(
        //         "normal",
        //         *cube_normal_buffer,
        //         0,      // offset
        //         12,     // stride
        //         engine::graphics::VertexInputRate::Vertex,
        //         engine::graphics::VertexFormat::Float32x3
        //     );
        //     skybox_invocation->bind_vertex_attribute(
        //         "uv",
        //         *cube_uv_buffer,
        //         0,      // offset
        //         8,      // stride
        //         engine::graphics::VertexInputRate::Vertex,
        //         engine::graphics::VertexFormat::Float32x2
        //     );

        //     skybox_invocation->bind_sampled_texture(
        //         "cubemap",
        //         *skybox,
        //         *sampler
        //     );

        // }

        // auto cube_invocation = cube_program->create_invocation();
        // {
        //     cube_invocation->bind_render_target(viewport.get_render_target());
            
        //     cube_invocation->bind_vertex_attribute(
        //         "pos",
        //         *cube_vertex_buffer,
        //         0,      // offset
        //         12,     // stride
        //         engine::graphics::VertexInputRate::Vertex,
        //         engine::graphics::VertexFormat::Float32x3
        //     );
        //     cube_invocation->bind_vertex_attribute(
        //         "normal",
        //         *cube_normal_buffer,
        //         0,      // offset
        //         12,     // stride
        //         engine::graphics::VertexInputRate::Vertex,
        //         engine::graphics::VertexFormat::Float32x3
        //     );
        //     cube_invocation->bind_vertex_attribute(
        //         "uv",
        //         *cube_uv_buffer,
        //         0,      // offset
        //         8,      // stride
        //         engine::graphics::VertexInputRate::Vertex,
        //         engine::graphics::VertexFormat::Float32x2
        //     );

        //     cube_invocation->bind_sampled_texture(
        //         "albedo",
        //         *texture,
        //         *sampler
        //     );

        // }

        // auto skybox_projection = skybox_invocation->get_uniform<glm::mat4>("camera.projection");
        // auto skybox_view = skybox_invocation->get_uniform<glm::mat4>("camera.view");
        // auto cube_projection = cube_invocation->get_uniform<glm::mat4>("camera.projection");
        // auto cube_view = cube_invocation->get_uniform<glm::mat4>("camera.view");

        // skybox_invocation->do_clear_color(false);
        // skybox_invocation->do_clear_depth(true);
        // cube_invocation->do_clear_color(false);
        // cube_invocation->do_clear_depth(true);

        // task_loop.add_periodic_task(
        //     "render_viewport",
        //     [&]() -> void {
        //         float time = std::chrono::duration<float>(std::chrono::steady_clock::now().time_since_epoch()).count();
        //         float angle = time * 1.0f; // radians/sec
        //         float radius = 2.0f;
        //         float height = 1.0f;
        //         glm::vec3 camera_position(
        //             radius * std::cos(angle),
        //             height,
        //             radius * std::sin(angle)
        //         );

        //         glm::mat4 projection = glm::perspective(
        //             glm::radians(90.0f),
        //             1.0f,
        //             0.1f,
        //             100.0f
        //         );
        //         glm::mat4 view = glm::lookAt(
        //             camera_position,
        //             glm::vec3(0.0f),
        //             glm::vec3(0.0f, 1.0f, 0.0f)
        //         );

        //         window_render_target->clear(engine::graphics::ClearFlags::Color);

        //         skybox_invocation->set_uniform(skybox_projection, projection);
        //         skybox_invocation->set_uniform(skybox_view, view);
        //         skybox_invocation->draw(12);

        //         cube_invocation->set_uniform(cube_projection, projection);
        //         cube_invocation->set_uniform(cube_view, view);
        //         cube_invocation->draw(12);

        //         dynamic_cast<engine::graphics::opengl::GLGraphicsDevice&>(device).gl_get_error();
        //     },
        //     std::chrono::milliseconds(1000 / 120)
        // );
    }

    // widget test window
    {
        auto& window = root_node.emplace_child<engine::ui::Window>(
            ui_context,
            "widget test window",
            glm::vec2 {55, 220}, glm::vec2 {300, 300}
        );
        window.do_background_blur(true);

        auto& scroll_container = window.emplace_child<engine::ui::ScrollContainer>(ui_context);
        scroll_container.set_anchor(glm::vec2(0), glm::vec2(1));
        scroll_container.set_content_dim(glm::vec2(400));
        scroll_container.do_vertical_scrolling(true);

        auto& label = scroll_container.emplace_child<engine::ui::Label>(
            ui_context,
            "abcdefgh",
            "res/fonts/Consolas-Regular.ttf", 32.0
        );
        label.set_offset({5, 5});
        label.set_fixed_dim({200, 50});
        auto& text_button = scroll_container.emplace_child<engine::ui::TextButton>(
            ui_context,
            "text button",
            "res/fonts/Consolas-Regular.ttf", 24.0
        );
        text_button.set_offset({5, 60});
        text_button.set_fixed_dim({200, 50});
        auto text_button_click_handler = new engine::util::SignalHandler(
            text_button.get_click_signal(),
            [&]() -> void {
                std::cout << "text button clicked" << std::endl;
            }
        );

        auto& text_field = scroll_container.emplace_child<engine::ui::TextField>(ui_context);
        text_field.set_offset({5, 115});
        text_field.set_fixed_dim({200, 20});
        auto text_field_input_changed_handler = new engine::util::SignalHandler(
            text_field.get_input_changed_signal(),
            [](const std::string& input) -> void { 
                std::cout << "text input : " << input << std::endl; 
            }
        );

        auto& float_field = scroll_container.emplace_child<engine::ui::NumberField<float>>(ui_context);
        float_field.set_offset({5, 140});
        float_field.set_fixed_dim({200, 20});
        float_field.set_hint_text("enter a float");
        auto float_field_commit_handler = new engine::util::SignalHandler(
            float_field.get_commit_signal(),
            [&](const std::string& input) -> void {
                if(float_field.get_number().has_value()) {
                    std::cout << "float field : " << float_field.get_number().value() << std::endl;
                }
                else {
                    std::cout << "float field invalid value???" << std::endl;
                }
            }
        );

        auto& int_field = scroll_container.emplace_child<engine::ui::NumberField<int>>(ui_context);
        int_field.set_offset({5, 165});
        int_field.set_fixed_dim({200, 20});
        int_field.set_hint_text("enter a int");
        auto int_field_commit_handler = new engine::util::SignalHandler(
            int_field.get_commit_signal(),
            [&](const std::string& input) -> void {
                if(int_field.get_number().has_value()) {
                    std::cout << "int field : " << int_field.get_number().value() << std::endl;
                }
                else {
                    std::cout << "int field invalid value???" << std::endl;
                }
            }
        );

        auto& slider = scroll_container.emplace_child<engine::ui::Slider<float>>(ui_context);
        slider.set_offset({5, 190});
        slider.set_fixed_dim({200, 20});
        slider.set_bounds(0, 100);

        auto& toggle_button = scroll_container.emplace_child<engine::ui::ToggleButton>(
            ui_context,
            "toggle button"
        );
        toggle_button.set_offset({5, 215});
        toggle_button.set_fixed_dim({200, 20});
    }

    // inspector
    {
        struct Room {
            float exposure = 1.0f;
            float watched = 0.0f;
            std::string hello = "bello";
            float gain = 0.25f;
            bool enabled = true;
            int lamps = 3;
            int offset = 5;
            glm::vec4 color {1.0f, 0.8f, 0.4f, 1.0f};
            glm::vec3 ambient {0.9f, 0.8f, 0.7f};
            glm::vec3 position {1.0f, 2.0f, 3.5f};
            glm::ivec2 grid {4, 8};
            std::string label = "room";
            std::string token;
            std::unique_ptr<engine::graphics::Texture> albedo;
            float nested = 1.0f;
            engine::editor::Inspector::Lifetime lifetime;
        };
        auto room = new Room();
        auto& window = root_node.emplace_child<engine::ui::Window>(
            ui_context,
            "Room",
            glm::vec2 {420, 40},
            glm::vec2 {300, 360}
        );
        window.do_background_blur(true);

        auto& inspector = window.emplace_child<engine::editor::Inspector>(ui_context);
        inspector.set_anchor(glm::vec2(0), glm::vec2(1));

        inspector.slider("Light.exposure", room->lifetime, room->exposure, 0.0f, 4.0f);
        inspector.watch("Light.watched", room->lifetime, room->watched);
        inspector.toggle("Light.enabled", room->lifetime, room->enabled);
        auto reset_exposure = new engine::util::SignalHandler(
            inspector.button("Light.reset", room->lifetime).get_click_signal(),
            [&]() {
                std::cout << "RESET EXPOSURE" << std::endl;
                room->exposure = 1.0f;
            }
        );
        inspector.drag("Light.gain", room->lifetime, room->gain, 0.01f);
        inspector.drag("Light.offset", room->lifetime, room->offset);
        
        inspector.color("Light.colors.color", room->lifetime, room->color);
        inspector.color("Light.colors.color2", room->lifetime, room->color);
        inspector.slider("Light.lamps", room->lifetime, room->lamps, 0, 12);
        inspector.color("Light.colors.ambient", room->lifetime, room->ambient);
        
        inspector.drag("Object.Transform.position", room->lifetime, room->position, 0.05f);
        inspector.slider("Object.Transform.grid", room->lifetime, room->grid, 0, 16);
        inspector.text("label", room->lifetime, room->label);
        inspector.text("token", room->lifetime, room->token);
        inspector.slider<float>("Nested.nest.more.nest.even.more.nest.nested", room->lifetime, room->nested, 0, 100);

        constexpr int tex_w = 48;
        constexpr int tex_h = 32;
        room->albedo = device.create_texture(
            engine::graphics::TextureDimension::D2,
            engine::graphics::TextureFormat::RGBA32F,
            tex_w, tex_h, 1, 1
        );
        float texels[tex_w * tex_h * 4];
        for(int y = 0; y < tex_h; y++) {
            for(int x = 0; x < tex_w; x++) {
                float u = (x + 0.5f) / static_cast<float>(tex_w);
                float v = (y + 0.5f) / static_cast<float>(tex_h);
                float a = u < 0.5f ? 1.0f : (1.0f - u) * 2.0f;
                int i = (y * tex_w + x) * 4;
                texels[i + 0] = u * a;
                texels[i + 1] = v * a;
                texels[i + 2] = 0.4f * a;
                texels[i + 3] = a;
            }
        }
        room->albedo->upload_data(texels);
        inspector.texture("albedo", room->lifetime, *room->albedo);

        task_loop.add_periodic_task(
            "watch_tick",
            [&]() -> void {
                float time = std::chrono::duration<float>(
                    std::chrono::steady_clock::now().time_since_epoch()
                ).count();
                room->watched = std::sin(time);
            },
            std::chrono::milliseconds(1000 / 120)
        );
        task_loop.add_periodic_task(
            "token_tick",
            [&]() -> void {
                static constexpr char hex[] = "0123456789abcdef";
                static std::mt19937 rng{std::random_device{}()};
                std::uniform_int_distribution<int> digit(0, 15);
                std::string next(16, '0');
                for(char& c : next) c = hex[digit(rng)];
                room->token = std::move(next);
            },
            std::chrono::milliseconds(100)
        );
    }

    application.run();
}