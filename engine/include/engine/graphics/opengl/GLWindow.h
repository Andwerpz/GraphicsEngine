#pragma once
#include <cassert>
#include <cstdint>
#include <memory>

#include "../Window.h"
#include "GLContext.h"

namespace engine::graphics::opengl {

// represents an GLFW OS window 

class GLGraphicsDevice;

class GLWindow : public engine::graphics::Window {
    friend class GLGraphicsDevice;

public:
    ~GLWindow() = default;
    NON_COPYABLE_NON_MOVABLE(GLWindow);

    GLWindow() = delete;

    uint32_t get_width() const override;
    uint32_t get_height() const override;

    GLContext& get_context() {
        return *context;
    }

    void swap_buffers();

private:
    GLWindow(
        GLGraphicsDevice& device,
        GLFWwindow* glfw_window
    );

    // the graphics device that created this window
    GLGraphicsDevice& device;

    // this window owns the OpenGL context 
    std::unique_ptr<GLContext> context;
};

}
