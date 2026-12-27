#pragma once
#include "pipeline3D/Pipeline3DDemo.h"
#include "radar/RadarDemo.h"

inline void run_demos() {
    engine::graphics::opengl::GLGraphicsDevice gl_device;
    engine::graphics::GraphicsDevice& device = gl_device;
    auto window = device.create_window(1280, 720, "demo window");
    uint32_t window_width = window->get_width();
    uint32_t window_height = window->get_height();

    engine::ui::UIContext ui_context(device, window->get_color_surface());
    engine::app::Application application;
    auto& input_handler = application.get_input_handler();
    input_handler.add_window(*window);
    ui_context.bind_input_handler(input_handler, *window);
    auto& task_loop = application.get_task_loop();

    task_loop.add_periodic_task(
        "render_ui",
        [&]() -> void {
            ui_context.update();
            ui_context.render();

            device.present(*window);
            device.poll_errors();
        },
        std::chrono::milliseconds(1000 / 120)
    );

    // create demo window
    engine::ui::Container& root_node = ui_context.get_root();
    engine::ui::Window& ui_window = root_node.emplace_child<engine::ui::Window>(
        ui_context,
        "Demo",
        glm::vec2(10, 10), glm::vec2(800, 600)
    );
    auto& demo = ui_window.emplace_child<RadarDemo>(
        ui_context, device
    );
    demo.set_anchor(glm::vec2(0), glm::vec2(1));

    application.run();
}